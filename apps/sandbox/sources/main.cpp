#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

import aru;

namespace {
    using GetCurrentProcessIdFn            = uint32_t (*)();
    inline constexpr uint32_t maxFramesInFlight = 2u;

    enum class FrameOutcome : uint32_t {
        Presented     = 0,
        NeedsRecreate = 1,
        Failed        = 2
    };

    struct FrameSyncState {
        std::vector<aru::graphics::CommandPoolHandle>     commandPools{};
        std::vector<aru::graphics::CommandBufferHandle>   commandBuffers{};
        std::vector<aru::graphics::BinarySemaphoreHandle> acquireSemaphores{};
        std::array<uint64_t, maxFramesInFlight>           slotTimelineValues{0u, 0u};
        uint64_t                                          nextTimelineValue{1u};
        uint32_t                                          slot{0u};
    };

    [[nodiscard]] aru::graphics::ClearColor computeClearColor(std::chrono::steady_clock::time_point startTime) noexcept {
        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
        return aru::graphics::ClearColor{
            .r = 0.08f + 0.07f * std::sin(elapsed * 1.1f),
            .g = 0.14f + 0.10f * std::sin(elapsed * 1.1f + 2.0943951f),
            .b = 0.24f + 0.14f * std::sin(elapsed * 1.1f + 4.1887902f),
            .a = 1.0f
        };
    }

    [[nodiscard]] bool initFrameSyncState(aru::graphics::Device& device, FrameSyncState& frameState) {
        frameState.commandPools.reserve(maxFramesInFlight);
        frameState.commandBuffers.reserve(maxFramesInFlight);
        frameState.acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            if (!poolResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to create command pool {}: {}", i, poolResult.error().format());
                return false;
            }
            frameState.commandPools.push_back(std::move(poolResult.value()));

            auto cmdResult = frameState.commandPools.back()->allocateCommandBuffer();
            if (!cmdResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to allocate command buffer {}: {}", i, cmdResult.error().format());
                return false;
            }
            frameState.commandBuffers.push_back(std::move(cmdResult.value()));

            auto semResult = device.createBinarySemaphore();
            if (!semResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to create acquire semaphore {}: {}", i, semResult.error().format());
                return false;
            }
            frameState.acquireSemaphores.push_back(std::move(semResult.value()));
        }

        return true;
    }

    struct alignas(16) TriangleVertex {
        float position[4];
        float color[4];
    };
    static_assert(sizeof(TriangleVertex) == 32u);

    struct TrianglePushConstants {
        uint64_t vertexBufferAddress{0u};
        float    time{0.0f};
        float    aspectRatio{1.0f};
    };
    static_assert(sizeof(TrianglePushConstants) == 16u);

    struct TriangleResources {
        aru::graphics::BufferHandle   vertexBuffer{};
        uint64_t                      vertexBufferAddress{0u};
        aru::graphics::PipelineHandle pipeline{};
        aru::graphics::Format         pipelineFormat{aru::graphics::Format::Unknown};
    };

    [[nodiscard]] std::vector<uint32_t> readSpirvFile(std::string_view path) {
        std::ifstream file{std::string{path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return {};
        }

        const std::streampos endPos = file.tellg();
        if (endPos <= 0) {
            return {};
        }

        const auto fileSize = static_cast<size_t>(endPos);
        if ((fileSize % sizeof(uint32_t)) != 0u) {
            return {};
        }

        std::vector<uint32_t> words(fileSize / sizeof(uint32_t));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(fileSize))) {
            return {};
        }

        return words;
    }

    [[nodiscard]] std::vector<uint32_t> loadShaderSpirv(std::string_view fileName) {
#if defined(ARU_SHADERS_DIR)
        const std::string configuredPath = std::string{ARU_SHADERS_DIR} + "/" + std::string{fileName};
        std::vector<uint32_t> words = readSpirvFile(configuredPath);
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile(std::string{"shaders/"} + std::string{fileName});
    }

    [[nodiscard]] std::vector<uint32_t> loadTriangleSpirv() {
        return loadShaderSpirv("triangle.spv");
    }

    [[nodiscard]] bool runSpriteBatchSmokeTest(
        aru::graphics::Device&                  device,
        const aru::graphics::Queue&             graphicsQueue,
        const aru::graphics::TimelineSemaphore& frameTimeline,
        FrameSyncState&                         frameState
    ) {
        namespace base     = aru::base;
        namespace gfx      = aru::graphics;
        namespace render2d = aru::render2d;

        const std::vector<uint32_t> spriteSpirv = loadShaderSpirv("sprite2d.spv");
        if (spriteSpirv.empty()) {
            base::logError("Sandbox", "Failed to load compiled sprite2d.spv shader");
            return false;
        }

        const auto samplerResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        if (!samplerResult.has_value()) {
            base::logError("Sandbox", "Failed to create SpriteBatch smoke sampler: {}", samplerResult.error().format());
            return false;
        }
        gfx::SamplerHandle spriteSampler = samplerResult.value();

        render2d::Texture2D            texture{};
        render2d::SpriteBatchOwner     batchOwner{};
        gfx::ImageHandle               offscreenImage{};
        bool                           ok = false;

        const auto cleanup = [&]() noexcept {
            static_cast<void>(device.waitIdle());
            if (batchOwner) {
                render2d::handle::SpriteBatch{*batchOwner}.destroy(device);
                batchOwner.reset();
            }
            if (offscreenImage.isValid()) {
                static_cast<void>(device.destroyImage(offscreenImage));
                offscreenImage = {};
            }
            render2d::destroyTexture2D(device, texture);
            if (spriteSampler.isValid()) {
                static_cast<void>(device.destroySampler(spriteSampler));
                spriteSampler = {};
            }
        };

        auto texResult = render2d::createTexture2D(device, spriteSampler, render2d::makeCheckerboardImage(64u, 64u));
        if (!texResult.has_value()) {
            base::logError("Sandbox", "Failed to create checkerboard Texture2D: {}", texResult.error().format());
            cleanup();
            return false;
        }
        texture = texResult.value();

        auto batchResult = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
            .colorFormat           = gfx::Format::R8G8B8A8Unorm,
            .shaderSpirvWords      = std::span{spriteSpirv},
            .maxFramesInFlight     = 1u,
            .initialSpriteCapacity = 128u
        });
        if (!batchResult.has_value()) {
            base::logError("Sandbox", "Failed to create SpriteBatch: {}", batchResult.error().format());
            cleanup();
            return false;
        }
        batchOwner = std::move(batchResult.value());

        constexpr gfx::Extent2D                offscreenExtent{.width = 128u, .height = 128u};
        const base::Flags<gfx::ImageUsageFlag> offscreenUsage = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto                             imgResult      = device.createImage(gfx::ImageDesc{
            .extent = offscreenExtent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = offscreenUsage
        });
        if (!imgResult.has_value()) {
            base::logError("Sandbox", "Failed to create offscreen SpriteBatch image: {}", imgResult.error().format());
            cleanup();
            return false;
        }
        offscreenImage = imgResult.value();

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            base::logError("Sandbox", "device.waitIdle failed before SpriteBatch smoke render: {}", waitResult.error().format());
            cleanup();
            return false;
        }

        if (const auto resetResult = frameState.commandPools[0]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "CommandPool reset failed for SpriteBatch smoke render: {}", resetResult.error().format());
            cleanup();
            return false;
        }

        const gfx::CommandBuffer& cmd = *frameState.commandBuffers[0];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer begin failed for SpriteBatch smoke render: {}", beginResult.error().format());
            cleanup();
            return false;
        }

        if (const auto b1 = cmd.transitionImage(offscreenImage, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b1.has_value()) {
            base::logError("Sandbox", "Offscreen transition Undefined -> ColorAttachment failed: {}", b1.error().format());
            cleanup();
            return false;
        }

        if (const auto r1 = cmd.beginRendering(offscreenImage, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.06f, 0.08f, 0.12f, 1.0f}}); !r1.has_value()) {
            base::logError("Sandbox", "Offscreen beginRendering failed: {}", r1.error().format());
            cleanup();
            return false;
        }

        render2d::Camera2D cam{};
        cam.viewportSize = {static_cast<float>(offscreenExtent.width), static_cast<float>(offscreenExtent.height)};

        render2d::handle::SpriteBatch spriteBatch{*batchOwner};
        spriteBatch.begin(cam);
        for (uint32_t i = 0u; i < 128u; ++i) {
            const float x = -56.0f + static_cast<float>(i % 16u) * 7.5f;
            const float y = -56.0f + static_cast<float>(i / 16u) * 14.0f;
            spriteBatch.drawSprite(render2d::SpriteDesc{
                .position             = {x, y},
                .size                 = {12.0f, 12.0f},
                .origin               = {0.5f, 0.5f},
                .rotationRadians      = static_cast<float>(i) * 0.05f,
                .uvMin                = {0.0f, 0.0f},
                .uvMax                = {1.0f, 1.0f},
                .color                = {1.0f, 1.0f, 1.0f, 1.0f},
                .bindlessTextureIndex = texture.bindlessIndex,
                .sortLayer            = static_cast<float>(i % 4u)
            });
        }
        spriteBatch.end();

        const auto flushResult = spriteBatch.flush(device, cmd, 0u, offscreenExtent);
        cmd.endRendering();
        if (!flushResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch::flush failed in smoke mode: {}", flushResult.error().format());
            cleanup();
            return false;
        }

        const uint32_t draws = flushResult.value();
        if (draws != 1u) {
            base::logError("Sandbox", "Expected SpriteBatch::flush to emit 1 draw call for 128 sprites, got {}", draws);
            cleanup();
            return false;
        }

        if (const auto b2 = cmd.transitionImage(offscreenImage, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly); !b2.has_value()) {
            base::logError("Sandbox", "Offscreen transition ColorAttachment -> ShaderReadOnly failed: {}", b2.error().format());
            cleanup();
            return false;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer end failed for SpriteBatch smoke render: {}", endResult.error().format());
            cleanup();
            return false;
        }

        const uint64_t                               signalValue = frameState.nextTimelineValue;
        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>  signalTimeline{
            gfx::TimelineSemaphoreOp{.semaphore = &frameTimeline, .value = signalValue, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        if (const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                .command_buffers            = std::span{cmdBuffers},
                .signal_timeline_semaphores = std::span{signalTimeline}
            }); !submitResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch smoke submit failed: {}", submitResult.error().format());
            cleanup();
            return false;
        }
        frameState.slotTimelineValues[0] = signalValue;
        ++frameState.nextTimelineValue;

        if (const auto waitResult = frameTimeline.wait(signalValue); !waitResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch smoke timeline wait failed: {}", waitResult.error().format());
            cleanup();
            return false;
        }

        base::logInfo("Sandbox", "SpriteBatch facade smoke ok (sprites={}, draws={}, tex={}x{}, bindless={})", spriteBatch.spriteCount(), draws, texture.extent.width, texture.extent.height, texture.bindlessIndex);
        ok = true;
        cleanup();
        return ok;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createTrianglePipeline(
        aru::graphics::Device& device,
        aru::graphics::Format  colorFormat
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const std::vector<uint32_t> spirvWords = loadTriangleSpirv();
        if (spirvWords.empty()) {
            return base::makeUnexpected(base::ErrorCode::IoFailure, "Failed to load compiled triangle.spv shader");
        }

        const auto shaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{spirvWords}});
        if (!shaderResult.has_value()) {
            return std::unexpected(shaderResult.error());
        }
        const gfx::ShaderHandle shader = shaderResult.value();

        const std::array<gfx::Format, 1>            colorFormats{colorFormat};
        const std::array<gfx::PushConstantRange, 1> pushConstants{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
            }
        };

        const gfx::GraphicsPipelineDesc pipelineDesc{
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{pushConstants},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::None,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::Opaque
        };

        const auto pipelineResult = device.createGraphicsPipeline(pipelineDesc);
        // Shader module is no longer needed once the graphics pipeline has been compiled.
        static_cast<void>(device.destroyShader(shader));
        return pipelineResult;
    }

    [[nodiscard]] bool initTriangleResources(
        aru::graphics::Device& device,
        aru::graphics::Format  colorFormat,
        TriangleResources&     outResources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        // Vulkan NDC is Y-down: top (red), bottom-right (green), bottom-left (blue).
        constexpr std::array<TriangleVertex, 3> vertices{
            TriangleVertex{.position = {0.0f, -0.58f, 0.0f, 1.0f}, .color = {1.0f, 0.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {0.58f, 0.48f, 0.0f, 1.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}},
            TriangleVertex{.position = {-0.58f, 0.48f, 0.0f, 1.0f}, .color = {0.0f, 0.0f, 1.0f, 1.0f}}
        };

        const base::Flags<gfx::BufferUsageFlag> usage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::TransferDst | gfx::BufferUsageFlag::DeviceAddress;
        const gfx::BufferDesc                   vbDesc{
            .size         = sizeof(vertices),
            .usage        = usage,
            .memory_usage = gfx::MemoryUsage::GpuOnly
        };

        const auto vbResult = device.createBuffer(vbDesc);
        if (!vbResult.has_value()) {
            base::logError("Sandbox", "Failed to create triangle vertex buffer: {}", vbResult.error().format());
            return false;
        }
        outResources.vertexBuffer = vbResult.value();

        const auto uploadResult = device.uploadBufferData(outResources.vertexBuffer, 0u, std::as_bytes(std::span{vertices}));
        if (!uploadResult.has_value()) {
            base::logError("Sandbox", "Failed to upload triangle vertex buffer: {}", uploadResult.error().format());
            static_cast<void>(device.destroyBuffer(outResources.vertexBuffer));
            outResources.vertexBuffer = {};
            return false;
        }

        const auto infoResult = device.bufferInfo(outResources.vertexBuffer);
        if (!infoResult.has_value() || infoResult.value().device_address == 0u) {
            base::logError("Sandbox", "Failed to query valid device address for triangle vertex buffer");
            static_cast<void>(device.destroyBuffer(outResources.vertexBuffer));
            outResources.vertexBuffer = {};
            return false;
        }
        outResources.vertexBufferAddress = infoResult.value().device_address;

        const auto pipelineResult = createTrianglePipeline(device, colorFormat);
        if (!pipelineResult.has_value()) {
            base::logError("Sandbox", "Failed to create triangle graphics pipeline: {}", pipelineResult.error().format());
            static_cast<void>(device.destroyBuffer(outResources.vertexBuffer));
            outResources.vertexBuffer        = {};
            outResources.vertexBufferAddress = 0u;
            return false;
        }

        outResources.pipeline       = pipelineResult.value();
        outResources.pipelineFormat = colorFormat;
        return true;
    }

    [[nodiscard]] bool ensureTrianglePipelineFormat(
        aru::graphics::Device& device,
        aru::graphics::Format  newFormat,
        TriangleResources&     resources
    ) {
        if (resources.pipelineFormat == newFormat) {
            return true;
        }

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            aru::base::logError("Sandbox", "device.waitIdle failed before pipeline recreation: {}", waitResult.error().format());
            return false;
        }

        static_cast<void>(device.destroyPipeline(resources.pipeline));
        resources.pipeline = {};

        const auto pipelineResult = createTrianglePipeline(device, newFormat);
        if (!pipelineResult.has_value()) {
            aru::base::logError("Sandbox", "Failed to recreate triangle pipeline for new swapchain format: {}", pipelineResult.error().format());
            return false;
        }

        resources.pipeline       = pipelineResult.value();
        resources.pipelineFormat = newFormat;
        return true;
    }

    void destroyTriangleResources(aru::graphics::Device& device, TriangleResources& resources) noexcept {
        if (resources.pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.pipeline));
            resources.pipeline = {};
        }
        if (resources.vertexBuffer.isValid()) {
            static_cast<void>(device.destroyBuffer(resources.vertexBuffer));
            resources.vertexBuffer        = {};
            resources.vertexBufferAddress = 0u;
        }
        resources.pipelineFormat = aru::graphics::Format::Unknown;
    }

    [[nodiscard]] FrameOutcome renderFrame(
        aru::graphics::Swapchain&               swapchain,
        const aru::graphics::Queue&             graphicsQueue,
        const aru::graphics::Queue&             presentQueue,
        const aru::graphics::TimelineSemaphore& frameTimeline,
        FrameSyncState&                         frameState,
        const TriangleResources&                triangle,
        float                                   elapsedSeconds,
        const aru::graphics::ClearColor&        clearColor,
        bool&                                   needsRecreate
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const uint32_t slot = frameState.slot;

        if (frameState.slotTimelineValues[slot] > 0u) {
            const auto waitResult = frameTimeline.wait(frameState.slotTimelineValues[slot]);
            if (!waitResult.has_value()) {
                base::logError("Sandbox", "Timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(*frameState.acquireSemaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Sandbox", "acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::AcquiredImage acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        bool suboptimalAcquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
        if (!renderFinishedResult.has_value()) {
            base::logError("Sandbox", "renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

        if (const auto resetResult = frameState.commandPools[slot]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::CommandBuffer& cmd = *frameState.commandBuffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !barrierResult.has_value()) {
            base::logError("Sandbox", "Transition Undefined -> ColorAttachment failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::ColorAttachmentDesc colorAttachment{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::Store,
            .clear_color = clearColor
        };
        if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, colorAttachment); !renderResult.has_value()) {
            base::logError("Sandbox", "beginSwapchainRendering failed: {}", renderResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::Extent2D extent      = swapchain.extent();
        const float         aspectRatio = (extent.height > 0u) ? (static_cast<float>(extent.width) / static_cast<float>(extent.height)) : 1.0f;

        cmd.setViewport(gfx::Viewport{
            .x         = 0.0f,
            .y         = 0.0f,
            .width     = static_cast<float>(extent.width),
            .height    = static_cast<float>(extent.height),
            .min_depth = 0.0f,
            .max_depth = 1.0f
        });
        cmd.setScissor(gfx::Rect2D{
            .x      = 0,
            .y      = 0,
            .width  = extent.width,
            .height = extent.height
        });

        if (const auto bindResult = cmd.bindGraphicsPipeline(triangle.pipeline); !bindResult.has_value()) {
            base::logError("Sandbox", "bindGraphicsPipeline failed: {}", bindResult.error().format());
            cmd.endRendering();
            return FrameOutcome::Failed;
        }

        const TrianglePushConstants pc{
            .vertexBufferAddress = triangle.vertexBufferAddress,
            .time                = elapsedSeconds,
            .aspectRatio         = aspectRatio
        };
        if (const auto pushResult = cmd.pushConstants(triangle.pipeline, gfx::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&pc, 1u})); !pushResult.has_value()) {
            base::logError("Sandbox", "pushConstants failed: {}", pushResult.error().format());
            cmd.endRendering();
            return FrameOutcome::Failed;
        }

        cmd.draw(3u);
        cmd.endRendering();

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !barrierResult.has_value()) {
            base::logError("Sandbox", "Transition ColorAttachment -> PresentSrc failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const uint64_t signalValue = frameState.nextTimelineValue;

        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = frameState.acquireSemaphores[slot].get(),
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = &renderFinished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = &frameTimeline,
                .value     = signalValue,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const gfx::QueueSubmitDesc submitDesc{
            .command_buffers            = std::span{cmdBuffers},
            .wait_binary_semaphores     = std::span{waitBinary},
            .signal_binary_semaphores   = std::span{signalBinary},
            .signal_timeline_semaphores = std::span{signalTimeline}
        };

        if (const auto submitResult = graphicsQueue.submit(submitDesc); !submitResult.has_value()) {
            base::logError("Sandbox", "graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
        const gfx::QueuePresentDesc                      presentDesc{
            .swapchain       = &swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{presentWaits}
        };

        const auto presentResult = presentQueue.present(presentDesc);
        if (!presentResult.has_value()) {
            base::logError("Sandbox", "presentQueue.present failed: {}", presentResult.error().format());
            return FrameOutcome::Failed;
        }

        frameState.slotTimelineValues[slot] = signalValue;
        ++frameState.nextTimelineValue;
        frameState.slot = (slot + 1u) % maxFramesInFlight;

        const gfx::SwapchainStatus presentStatus = presentResult.value();
        if (suboptimalAcquire || presentStatus == gfx::SwapchainStatus::OutOfDate || presentStatus == gfx::SwapchainStatus::Suboptimal) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        return FrameOutcome::Presented;
    }

    [[nodiscard]] int runSmokeMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        auto  context_owner = std::move(contextResult.value());
        auto& context       = *context_owner;

        const win::WindowDesc desc{
            .title  = "Arunimesta Smoke",
            .extent = win::WindowExtent{.width = 640u, .height = 360u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create hidden smoke window: {}", windowResult.error().format());
            return 1;
        }

        auto  window_owner = std::move(windowResult.value());
        auto& window       = *window_owner;
        if (window.isVisible()) {
            base::logError("Sandbox", "Smoke window should start hidden");
            return 1;
        }

        for (uint32_t i = 0u; i < 3u; ++i) {
            context.pollEvents();
        }

        const auto titleResult = window.setTitle("Arunimesta Smoke Updated");
        if (!titleResult.has_value()) {
            base::logError("Sandbox", "Failed to set window title: {}", titleResult.error().format());
            return 1;
        }
        if (window.title() != "Arunimesta Smoke Updated") {
            base::logError("Sandbox", "Unexpected window title after setTitle: '{}'", window.title());
            return 1;
        }

        const win::NativeSurfaceHandle surfaceHandle = window.nativeSurfaceHandle();
        if (!surfaceHandle.isValid()) {
            base::logError("Sandbox", "Native surface handle is invalid");
            return 1;
        }

        auto dynLibResult = win::loadDynLib("kernel32.dll");
        if (!dynLibResult.has_value()) {
            base::logError("Sandbox", "Failed to load kernel32.dll: {}", dynLibResult.error().format());
            return 1;
        }

        auto  kernel32_owner = std::move(dynLibResult.value());
        auto& kernel32       = *kernel32_owner;
        const auto          getPidResult = kernel32.symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
        if (!getPidResult.has_value()) {
            base::logError("Sandbox", "Failed to resolve GetCurrentProcessId: {}", getPidResult.error().format());
            return 1;
        }

        const uint32_t processId = getPidResult.value()();
        if (processId == 0u) {
            base::logError("Sandbox", "GetCurrentProcessId returned 0");
            return 1;
        }

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .application_name = "Arunimesta Sandbox Smoke"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            auto  instance_owner = std::move(instanceResult.value());
            auto& instance       = *instance_owner;

            auto surfaceResult = instance.createSurface(surfaceHandle);
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surfaceResult.value());
            auto& surface       = *surface_owner;

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::Adapter&     adapter = adapterResult.value().get();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicated_video_memory_bytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.api_version.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapter_index = info.adapter_index}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            auto  device_owner = std::move(deviceResult.value());
            auto& device       = *device_owner;

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            const gfx::Queue& graphicsQueue = graphicsQueueResult.value().get();
            const gfx::Queue& presentQueue  = presentQueueResult.value().get();

            gfx::SwapchainDesc swapchainDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
            if (!swapchainResult.has_value()) {
                base::logError("Sandbox", "Failed to create swapchain: {}", swapchainResult.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapchainResult.value());
            auto& swapchain       = *swapchain_owner;

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Sandbox", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timelineResult.value());
            auto& frameTimeline  = *timeline_owner;

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            TriangleResources triangle{};
            if (!initTriangleResources(device, swapchain.format(), triangle)) {
                return 1;
            }

            const auto startTime       = std::chrono::steady_clock::now();
            bool       needsRecreate   = false;
            uint32_t   framesCompleted = 0u;
            uint32_t   recreateCount   = 0u;

            const auto runFrameBatch = [&](uint32_t targetCount) -> bool {
                uint32_t done    = 0u;
                uint32_t retries = 0u;
                while (done < targetCount) {
                    context.pollEvents();
                    if (needsRecreate) {
                        if (++retries > 4u) {
                            base::logError("Sandbox", "Exceeded swapchain recreate retries in smoke mode");
                            return false;
                        }
                        swapchainDesc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto recResult = swapchain.recreate(swapchainDesc); !recResult.has_value()) {
                            base::logError("Sandbox", "Swapchain recreate failed in smoke mode: {}", recResult.error().format());
                            return false;
                        }
                        if (!ensureTrianglePipelineFormat(device, swapchain.format(), triangle)) {
                            return false;
                        }
                        ++recreateCount;
                        needsRecreate = false;
                    }

                    const float        elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
                    const FrameOutcome outcome = renderFrame(swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, triangle, elapsed, computeClearColor(startTime), needsRecreate);
                    if (outcome == FrameOutcome::Failed) {
                        return false;
                    }
                    if (outcome == FrameOutcome::Presented || (outcome == FrameOutcome::NeedsRecreate && needsRecreate)) {
                        // Count a frame once submit+present ran; only retry without incrementing when acquire returned OutOfDate.
                        if (frameState.nextTimelineValue > framesCompleted + 1u) {
                            ++done;
                            ++framesCompleted;
                            retries = 0u;
                        }
                    }
                }
                return true;
            };

            if (!runFrameBatch(5u)) {
                destroyTriangleResources(device, triangle);
                return 1;
            }

            swapchainDesc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
            if (const auto recResult = swapchain.recreate(swapchainDesc); !recResult.has_value()) {
                base::logError("Sandbox", "Explicit smoke swapchain recreate failed: {}", recResult.error().format());
                destroyTriangleResources(device, triangle);
                return 1;
            }
            if (!ensureTrianglePipelineFormat(device, swapchain.format(), triangle)) {
                destroyTriangleResources(device, triangle);
                return 1;
            }
            ++recreateCount;
            needsRecreate = false;

            if (!runFrameBatch(2u)) {
                destroyTriangleResources(device, triangle);
                return 1;
            }

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed: {}", waitResult.error().format());
                destroyTriangleResources(device, triangle);
                return 1;
            }

            if (!runSpriteBatchSmokeTest(device, graphicsQueue, frameTimeline, frameState)) {
                destroyTriangleResources(device, triangle);
                return 1;
            }

            const uint64_t vertexBufferAddress = triangle.vertexBufferAddress;
            destroyTriangleResources(device, triangle);

            if (device.imageCount() != 0u) {
                base::logError("Sandbox", "Smoke image leak detected: imageCount={}", device.imageCount());
                return 1;
            }
            if (device.samplerCount() != 0u) {
                base::logError("Sandbox", "Smoke sampler leak detected: samplerCount={}", device.samplerCount());
                return 1;
            }
            if (device.bindlessTextureCount() != 0u) {
                base::logError("Sandbox", "Smoke bindless texture leak detected: bindlessTextureCount={}", device.bindlessTextureCount());
                return 1;
            }
            if (device.pipelineCount() != 0u) {
                base::logError("Sandbox", "Smoke pipeline leak detected: pipelineCount={}", device.pipelineCount());
                return 1;
            }
            if (device.shaderCount() != 0u) {
                base::logError("Sandbox", "Smoke shader leak detected: shaderCount={}", device.shaderCount());
                return 1;
            }
            if (device.bufferCount() != 0u) {
                base::logError("Sandbox", "Smoke buffer leak detected: bufferCount={}", device.bufferCount());
                return 1;
            }

            const gfx::MemoryStats stats = device.memoryStats();
            if (stats.allocation_count != 0u) {
                base::logError("Sandbox", "Smoke buffer leak detected: allocationCount={}", stats.allocation_count);
                return 1;
            }

            const uint64_t valErrors   = instance.validationErrorCount();
            const uint64_t valWarnings = instance.validationWarningCount();
            if (valErrors > 0u || valWarnings > 0u) {
                base::logError("Sandbox", "Smoke failed with {} Vulkan validation error(s) and {} warning(s)", valErrors, valWarnings);
                return 1;
            }

            base::logInfo(
                "Sandbox",
                "Phase 4B Triangle + Phase 6A SpriteBatch smoke ok (vertexBufferAddress=0x{:X}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={}, frames={}, recreates={}, validationErrors={}, validationWarnings={})",
                vertexBufferAddress,
                device.imageCount(),
                device.samplerCount(),
                device.bindlessTextureCount(),
                device.pipelineCount(),
                device.shaderCount(),
                device.bufferCount(),
                stats.allocation_count,
                framesCompleted,
                recreateCount,
                valErrors,
                valWarnings
            );
        }

        window.requestClose();
        if (!window.shouldClose()) {
            base::logError("Sandbox", "Window should report shouldClose() == true after requestClose()");
            return 1;
        }

        const win::WindowExtent windowExtent = window.extent();
        window_owner.reset();
        if (context.windowCount() != 0u) {
            base::logError("Sandbox", "Failed to destroy smoke window cleanly");
            return 1;
        }

        base::logInfo("Sandbox", "Smoke passed (platform={}, extent={}x{}, pid={}, dynlib={})", base::platformName(surfaceHandle.platform), windowExtent.width, windowExtent.height, processId, kernel32.path());
        return 0;
    }

    [[nodiscard]] int runInteractiveMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        auto  context_owner = std::move(contextResult.value());
        auto& context       = *context_owner;

        const base::Flags<win::WindowFlag> windowFlags = win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi}));
        const win::WindowDesc              desc{
            .title  = "Arunimesta Sandbox — Phase 4B",
            .extent = win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create window: {}", windowResult.error().format());
            return 1;
        }

        auto  window_owner = std::move(windowResult.value());
        auto& window       = *window_owner;
        base::logInfo("Sandbox", "Window opened (id={}, extent={}x{})", window.id(), window.extent().width, window.extent().height);

        int exitCode = 0;

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .application_name = "Arunimesta Sandbox"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            auto  instance_owner = std::move(instanceResult.value());
            auto& instance       = *instance_owner;

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surfaceResult.value());
            auto& surface       = *surface_owner;

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::Adapter&     adapter = adapterResult.value().get();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicated_video_memory_bytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.api_version.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapter_index = info.adapter_index}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            auto  device_owner = std::move(deviceResult.value());
            auto& device       = *device_owner;

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            const gfx::Queue& graphicsQueue = graphicsQueueResult.value().get();
            const gfx::Queue& presentQueue  = presentQueueResult.value().get();

            gfx::SwapchainDesc swapchainDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
            if (!swapchainResult.has_value()) {
                base::logError("Sandbox", "Failed to create swapchain: {}", swapchainResult.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapchainResult.value());
            auto& swapchain       = *swapchain_owner;

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Sandbox", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timelineResult.value());
            auto& frameTimeline  = *timeline_owner;

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            TriangleResources triangle{};
            if (!initTriangleResources(device, swapchain.format(), triangle)) {
                return 1;
            }

            const auto startTime     = std::chrono::steady_clock::now();
            bool       needsRecreate = false;

            while (!window.shouldClose()) {
                context.pollEvents();
                device.collectDeferredDestructions();

                for (const win::Event& event : context.events()) {
                    switch (event.type) {
                        case win::EventType::WindowResized:
                            base::logInfo("Sandbox", "Event WindowResized: {}x{}", event.width, event.height);
                            needsRecreate = true;
                            break;
                        case win::EventType::WindowMinimized:
                            base::logInfo("Sandbox", "Event WindowMinimized");
                            break;
                        case win::EventType::WindowRestored:
                            base::logInfo("Sandbox", "Event WindowRestored: {}x{}", event.width, event.height);
                            needsRecreate = true;
                            break;
                        case win::EventType::WindowFocused:
                            base::logInfo("Sandbox", "Event WindowFocused");
                            break;
                        case win::EventType::WindowUnfocused:
                            base::logInfo("Sandbox", "Event WindowUnfocused");
                            break;
                        case win::EventType::WindowCloseRequested:
                            base::logInfo("Sandbox", "Event WindowCloseRequested");
                            break;
                        case win::EventType::KeyDown:
                            if (!event.repeated) {
                                base::logInfo("Sandbox", "Event KeyDown: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            }
                            break;
                        case win::EventType::KeyUp:
                            base::logInfo("Sandbox", "Event KeyUp: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            break;
                        case win::EventType::MouseButtonDown:
                            base::logInfo("Sandbox", "Event MouseButtonDown: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouse_button), event.mouse_x, event.mouse_y);
                            break;
                        case win::EventType::MouseButtonUp:
                            base::logInfo("Sandbox", "Event MouseButtonUp: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouse_button), event.mouse_x, event.mouse_y);
                            break;
                        case win::EventType::MouseScrolled:
                            base::logInfo("Sandbox", "Event MouseScrolled: delta=({}, {})", event.scroll_delta_x, event.scroll_delta_y);
                            break;
                        case win::EventType::None:
                        case win::EventType::MouseMoved:
                        default:
                            break;
                    }
                }

                if (window.input().isKeyPressed(win::KeyCode::Escape)) {
                    base::logInfo("Sandbox", "Escape pressed, closing window");
                    window.requestClose();
                    continue;
                }

                if (window.shouldClose()) {
                    continue;
                }

                const win::WindowExtent currentWinExtent = window.extent();
                if (window.isMinimized() || currentWinExtent.width == 0u || currentWinExtent.height == 0u) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                    continue;
                }

                const gfx::Extent2D currentSwapExtent = swapchain.extent();
                if (needsRecreate || currentWinExtent.width != currentSwapExtent.width || currentWinExtent.height != currentSwapExtent.height) {
                    swapchainDesc.desired_extent = gfx::Extent2D{.width = currentWinExtent.width, .height = currentWinExtent.height};
                    const auto recreateResult    = swapchain.recreate(swapchainDesc);
                    if (!recreateResult.has_value()) {
                        if (recreateResult.error().code == base::ErrorCode::InvalidArgument) {
                            needsRecreate = true;
                            std::this_thread::sleep_for(std::chrono::milliseconds(16));
                            continue;
                        }
                        base::logError("Sandbox", "Swapchain recreate failed: {}", recreateResult.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (!ensureTrianglePipelineFormat(device, swapchain.format(), triangle)) {
                        exitCode = 1;
                        break;
                    }
                    needsRecreate = false;
                }

                const float        elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
                const FrameOutcome outcome = renderFrame(swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, triangle, elapsed, computeClearColor(startTime), needsRecreate);
                if (outcome == FrameOutcome::Failed) {
                    exitCode = 1;
                    break;
                }
            }

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed on exit: {}", waitResult.error().format());
                exitCode = 1;
            }

            destroyTriangleResources(device, triangle);

            if (instance.validationErrorCount() > 0u) {
                base::logError("Sandbox", "Exiting with {} Vulkan validation error(s)", instance.validationErrorCount());
                exitCode = 1;
            }
        }

        window_owner.reset();
        const auto destroyed = (context.windowCount() == 0u);
        base::logInfo("Sandbox", "Sandbox exiting cleanly (destroyed={}, remainingWindows={})", destroyed, context.windowCount());
        return exitCode;
    }
    struct SceneRuntimeResources {
        aru::graphics::ImageHandle     depthImage{};
        aru::graphics::Extent2D        depthExtent{};
        aru::render3d::Renderer3DOwner renderer3dOwner{};
        aru::graphics::Format          rendererColorFormat{aru::graphics::Format::Unknown};
        aru::render3d::GpuMesh         pyramidMesh{};
        aru::render3d::GpuMesh         cubeMesh{};
        aru::render3d::GpuMesh         sphereMesh{};
        aru::render3d::GpuMesh         planeMesh{};
        std::vector<uint32_t>          meshSpirv{};
        std::vector<uint32_t>          gridSpirv{};
        std::vector<uint32_t>          gizmoSpirv{};
    };

    void destroySceneDepthImage(aru::graphics::Device& device, SceneRuntimeResources& resources) noexcept {
        if (resources.depthImage.isValid()) {
            static_cast<void>(device.destroyImage(resources.depthImage));
            resources.depthImage = {};
        }
        resources.depthExtent = {};
    }

    [[nodiscard]] bool ensureSceneDepthImage(
        aru::graphics::Device&  device,
        aru::graphics::Extent2D extent,
        SceneRuntimeResources&  resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        if (resources.depthImage.isValid() && resources.depthExtent == extent) {
            return true;
        }
        if (extent.width == 0u || extent.height == 0u) {
            return false;
        }

        if (resources.depthImage.isValid()) {
            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "device.waitIdle failed before depth image recreate: {}", waitResult.error().format());
                return false;
            }
            destroySceneDepthImage(device, resources);
        }

        const auto depthResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        if (!depthResult.has_value()) {
            base::logError("Sandbox", "Failed to create runtime depth image ({}x{}): {}", extent.width, extent.height, depthResult.error().format());
            return false;
        }

        resources.depthImage  = depthResult.value();
        resources.depthExtent = extent;
        return true;
    }

    [[nodiscard]] bool ensureSceneRendererFormat(
        aru::graphics::Device& device,
        aru::graphics::Format  colorFormat,
        SceneRuntimeResources& resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        if (resources.renderer3dOwner && resources.rendererColorFormat == colorFormat) {
            return true;
        }

        if (resources.renderer3dOwner) {
            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "device.waitIdle failed before Renderer3D recreate: {}", waitResult.error().format());
                return false;
            }
            aru::render3d::handle::Renderer3D{*resources.renderer3dOwner}.destroy(device);
            resources.renderer3dOwner.reset();
            resources.rendererColorFormat = gfx::Format::Unknown;
        }

        auto rendererResult = aru::render3d::createRenderer3D(device, aru::render3d::Renderer3DDesc{
            .colorFormat         = colorFormat,
            .depthFormat         = gfx::Format::D32Sfloat,
            .meshSpirvWords      = std::span{resources.meshSpirv},
            .gridSpirvWords      = std::span{resources.gridSpirv},
            .gizmoSpirvWords     = std::span{resources.gizmoSpirv},
            .maxFramesInFlight   = maxFramesInFlight,
            .initialDrawCapacity = 256u
        });
        if (!rendererResult.has_value()) {
            base::logError("Sandbox", "Failed to create runtime Renderer3D: {}", rendererResult.error().format());
            return false;
        }

        resources.renderer3dOwner     = std::move(rendererResult.value());
        resources.rendererColorFormat = colorFormat;
        return true;
    }

    [[nodiscard]] bool initSceneRuntimeResources(
        aru::graphics::Device&  device,
        aru::graphics::Format   colorFormat,
        aru::graphics::Extent2D extent,
        SceneRuntimeResources&  resources
    ) {
        resources.meshSpirv  = loadShaderSpirv("mesh3d.spv");
        resources.gridSpirv  = loadShaderSpirv("grid3d.spv");
        resources.gizmoSpirv = loadShaderSpirv("gizmo3d.spv");
        if (resources.meshSpirv.empty() || resources.gridSpirv.empty() || resources.gizmoSpirv.empty()) {
            aru::base::logError("Sandbox", "Failed to load mesh3d/grid3d/gizmo3d SPIR-V shaders for runtime mode");
            return false;
        }

        if (!ensureSceneDepthImage(device, extent, resources)) {
            return false;
        }
        if (!ensureSceneRendererFormat(device, colorFormat, resources)) {
            return false;
        }

        const auto uploadOne = [&](const aru::render3d::MeshData& data, aru::render3d::GpuMesh& outMesh, std::string_view label) -> bool {
            auto result = aru::render3d::uploadMesh(device, data);
            if (!result.has_value()) {
                aru::base::logError("Sandbox", "Failed to upload {} mesh: {}", label, result.error().format());
                return false;
            }
            outMesh = result.value();
            return true;
        };

        return uploadOne(aru::render3d::makePyramidMesh(), resources.pyramidMesh, "pyramid") &&
               uploadOne(aru::render3d::makeCubeMesh(), resources.cubeMesh, "cube") &&
               uploadOne(aru::render3d::makeUvSphereMesh(), resources.sphereMesh, "sphere") &&
               uploadOne(aru::render3d::makePlaneMesh(), resources.planeMesh, "plane");
    }

    void destroySceneRuntimeResources(aru::graphics::Device& device, SceneRuntimeResources& resources) noexcept {
        aru::render3d::destroyMesh(device, resources.planeMesh);
        aru::render3d::destroyMesh(device, resources.sphereMesh);
        aru::render3d::destroyMesh(device, resources.cubeMesh);
        aru::render3d::destroyMesh(device, resources.pyramidMesh);
        if (resources.renderer3dOwner) {
            aru::render3d::handle::Renderer3D{*resources.renderer3dOwner}.destroy(device);
            resources.renderer3dOwner.reset();
        }
        resources.rendererColorFormat = aru::graphics::Format::Unknown;
        destroySceneDepthImage(device, resources);
    }

    [[nodiscard]] const aru::render3d::GpuMesh* resolveRuntimePrimitiveMesh(
        const SceneRuntimeResources&   resources,
        aru::engine::PrimitiveMeshKind kind
    ) noexcept {
        switch (kind) {
            case aru::engine::PrimitiveMeshKind::Pyramid:
                return &resources.pyramidMesh;
            case aru::engine::PrimitiveMeshKind::Cube:
                return &resources.cubeMesh;
            case aru::engine::PrimitiveMeshKind::Sphere:
                return &resources.sphereMesh;
            case aru::engine::PrimitiveMeshKind::Plane:
                return &resources.planeMesh;
            case aru::engine::PrimitiveMeshKind::None:
            default:
                return nullptr;
        }
    }

    [[nodiscard]] FrameOutcome renderSceneRuntimeFrame(
        aru::graphics::Device&                  device,
        aru::graphics::Swapchain&               swapchain,
        const aru::graphics::Queue&             graphicsQueue,
        const aru::graphics::Queue&             presentQueue,
        const aru::graphics::TimelineSemaphore& frameTimeline,
        FrameSyncState&                         frameState,
        SceneRuntimeResources&                  resources,
        const aru::engine::Scene&               scene,
        const aru::render3d::Camera3D&          baseCamera,
        bool&                                   needsRecreate
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const uint32_t slot = frameState.slot;

        if (frameState.slotTimelineValues[slot] > 0u) {
            const auto waitResult = frameTimeline.wait(frameState.slotTimelineValues[slot]);
            if (!waitResult.has_value()) {
                base::logError("Sandbox", "Runtime timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(*frameState.acquireSemaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Sandbox", "Runtime acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::AcquiredImage acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        const bool suboptimalAcquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
        if (!renderFinishedResult.has_value()) {
            base::logError("Sandbox", "Runtime renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

        if (const auto resetResult = frameState.commandPools[slot]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::CommandBuffer& cmd = *frameState.commandBuffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !barrierResult.has_value()) {
            base::logError("Sandbox", "Runtime color transition Undefined -> ColorAttachment failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }
        if (const auto depthBarrier = cmd.transitionImage(resources.depthImage, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment); !depthBarrier.has_value()) {
            base::logError("Sandbox", "Runtime depth transition Undefined -> DepthStencilAttachment failed: {}", depthBarrier.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::ColorAttachmentDesc colorAttachment{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::Store,
            .clear_color = {0.06f, 0.08f, 0.12f, 1.0f}
        };
        const gfx::DepthAttachmentDesc depthAttachment{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::DontCare,
            .clear_value = gfx::ClearDepthStencil{.depth = 1.0f, .stencil = 0u}
        };
        if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, colorAttachment, resources.depthImage, depthAttachment); !renderResult.has_value()) {
            base::logError("Sandbox", "Runtime beginSwapchainRendering failed: {}", renderResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::Extent2D     extent = swapchain.extent();
        aru::render3d::Camera3D camera = baseCamera;
        if (extent.width > 0u && extent.height > 0u) {
            camera.viewportSize = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
        }

        aru::render3d::SceneLighting3D lighting{};
        for (const aru::engine::LightComponent& light : scene.lights().data()) {
            if (light.enabled) {
                lighting.lightDirection = light.direction;
                lighting.lightIntensity = light.intensity;
                lighting.skyColor       = light.skyColor;
                lighting.groundColor    = light.groundColor;
                break;
            }
        }

        aru::render3d::handle::Renderer3D renderer3d{*resources.renderer3dOwner};
        renderer3d.begin(camera, lighting);

        for (const aru::engine::EntityId entity : scene.entities()) {
            const aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity);
            if (mesh == nullptr || !mesh->visible || mesh->meshKind == aru::engine::PrimitiveMeshKind::None) {
                continue;
            }
            const aru::render3d::GpuMesh* gpuMesh = resolveRuntimePrimitiveMesh(resources, mesh->meshKind);
            if (gpuMesh == nullptr || !gpuMesh->isValid()) {
                continue;
            }
            renderer3d.drawMesh(*gpuMesh, aru::render3d::MeshDrawDesc{
                .modelMatrix = scene.worldMatrix(entity),
                .baseColor   = mesh->color,
                .rimColor    = mesh->rimColor,
                .rimPower    = mesh->rimPower
            });
        }

        renderer3d.end();
        if (const auto uploadRes = renderer3d.uploadFrameData(device, slot); !uploadRes.has_value()) {
            base::logError("Sandbox", "Runtime Renderer3D::uploadFrameData failed: {}", uploadRes.error().format());
            cmd.endRendering();
            return FrameOutcome::Failed;
        }
        if (const auto flushRes = renderer3d.flushMeshes(device, cmd, slot, extent, false); !flushRes.has_value()) {
            base::logError("Sandbox", "Runtime Renderer3D::flushMeshes failed: {}", flushRes.error().format());
            cmd.endRendering();
            return FrameOutcome::Failed;
        }

        cmd.endRendering();

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !barrierResult.has_value()) {
            base::logError("Sandbox", "Runtime color transition ColorAttachment -> PresentSrc failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const uint64_t signalValue = frameState.nextTimelineValue;

        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = frameState.acquireSemaphores[slot].get(),
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = &renderFinished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = &frameTimeline,
                .value     = signalValue,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const gfx::QueueSubmitDesc submitDesc{
            .command_buffers            = std::span{cmdBuffers},
            .wait_binary_semaphores     = std::span{waitBinary},
            .signal_binary_semaphores   = std::span{signalBinary},
            .signal_timeline_semaphores = std::span{signalTimeline}
        };

        if (const auto submitResult = graphicsQueue.submit(submitDesc); !submitResult.has_value()) {
            base::logError("Sandbox", "Runtime graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
        const gfx::QueuePresentDesc                      presentDesc{
            .swapchain       = &swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{presentWaits}
        };

        const auto presentResult = presentQueue.present(presentDesc);
        if (!presentResult.has_value()) {
            base::logError("Sandbox", "Runtime presentQueue.present failed: {}", presentResult.error().format());
            return FrameOutcome::Failed;
        }

        frameState.slotTimelineValues[slot] = signalValue;
        ++frameState.nextTimelineValue;
        frameState.slot = (slot + 1u) % maxFramesInFlight;

        const gfx::SwapchainStatus presentStatus = presentResult.value();
        if (suboptimalAcquire || presentStatus == gfx::SwapchainStatus::OutOfDate || presentStatus == gfx::SwapchainStatus::Suboptimal) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        return FrameOutcome::Presented;
    }

    struct SceneRuntimeAppState {
        aru::engine::Scene*                     scene{};
        aru::windowing::Context*                context{};
        aru::windowing::Window*                 window{};
        aru::graphics::Device*                  device{};
        aru::graphics::Swapchain*               swapchain{};
        const aru::graphics::Queue*             graphicsQueue{};
        const aru::graphics::Queue*             presentQueue{};
        const aru::graphics::TimelineSemaphore* frameTimeline{};
        FrameSyncState*                         frameState{};
        SceneRuntimeResources*                  resources{};
        aru::graphics::SwapchainDesc*           swapchainDesc{};
        aru::render3d::Camera3D                 camera{};
        aru::engine::BehaviorInputState         latchedInput{};
        double                                  simElapsed{0.0};
        uint64_t                                totalActionsExecuted{0u};
        uint32_t                                framesCompleted{0u};
        uint32_t                                recreateCount{0u};
        bool                                    justEnteredPlay{true};
        bool                                    needsRecreate{false};
        bool                                    smokeMode{false};
    };

    [[nodiscard]] aru::engine::StepStatus onSceneRuntimeFixedTick(void* userState, float fixedDeltaSeconds) {
        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr || state->scene == nullptr || state->window == nullptr) {
            return aru::engine::StepStatus::Exit;
        }
        state->simElapsed += static_cast<double>(fixedDeltaSeconds);
        const uint32_t executed = aru::engine::evaluateBehaviorStep(
            *state->scene,
            state->latchedInput,
            fixedDeltaSeconds,
            static_cast<float>(state->simElapsed),
            state->justEnteredPlay
        );
        state->latchedInput.clearPressed();
        state->totalActionsExecuted += static_cast<uint64_t>(executed);
        state->justEnteredPlay       = false;
        return aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::engine::StepStatus onSceneRuntimeUpdate(void* userState, const aru::engine::FrameContext&) {
        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr || state->window == nullptr) {
            return aru::engine::StepStatus::Exit;
        }
        if (state->smokeMode) {
            return aru::engine::StepStatus::Continue;
        }

        const aru::windowing::InputState& input = state->window->input();
        if (input.isKeyPressed(aru::windowing::KeyCode::Escape)) {
            state->window->requestClose();
            return aru::engine::StepStatus::Exit;
        }
        if (input.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
            const float dx = static_cast<float>(input.mouseDeltaX());
            const float dy = static_cast<float>(input.mouseDeltaY());
            state->camera.orbit(-dx * 0.006f, dy * 0.006f);
        }
        if (input.scrollDeltaY() != 0.0f) {
            state->camera.zoom(std::pow(0.90f, input.scrollDeltaY()));
        }
        return state->window->shouldClose() ? aru::engine::StepStatus::Exit : aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::base::Result<void> onSceneRuntimeRender(void* userState, const aru::engine::FrameContext&) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;
        namespace win  = aru::windowing;

        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr) {
            return base::makeUnexpected(base::ErrorCode::InvalidState, "Runtime app state is null.");
        }

        if (!state->smokeMode) {
            if (state->window->shouldClose()) {
                return {};
            }
            const win::WindowExtent currentWinExtent = state->window->extent();
            if (state->window->isMinimized() || currentWinExtent.width == 0u || currentWinExtent.height == 0u) {
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
                return {};
            }
            const gfx::Extent2D currentSwapExtent = state->swapchain->extent();
            if (state->needsRecreate || currentWinExtent.width != currentSwapExtent.width || currentWinExtent.height != currentSwapExtent.height) {
                state->swapchainDesc->desired_extent = gfx::Extent2D{.width = currentWinExtent.width, .height = currentWinExtent.height};
                const auto recreateResult = state->swapchain->recreate(*state->swapchainDesc);
                if (!recreateResult.has_value()) {
                    if (recreateResult.error().code == base::ErrorCode::InvalidArgument) {
                        state->needsRecreate = true;
                        std::this_thread::sleep_for(std::chrono::milliseconds(16));
                        return {};
                    }
                    return std::unexpected(recreateResult.error());
                }
                if (!ensureSceneDepthImage(*state->device, state->swapchain->extent(), *state->resources) ||
                    !ensureSceneRendererFormat(*state->device, state->swapchain->format(), *state->resources)) {
                    return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Failed to rebuild runtime depth/renderer resources after swapchain recreate.");
                }
                ++state->recreateCount;
                state->needsRecreate = false;
            }
        }
        else if (state->needsRecreate) {
            state->swapchainDesc->desired_extent = gfx::Extent2D{.width = state->window->extent().width, .height = state->window->extent().height};
            const auto recreateResult = state->swapchain->recreate(*state->swapchainDesc);
            if (!recreateResult.has_value()) {
                return std::unexpected(recreateResult.error());
            }
            if (!ensureSceneDepthImage(*state->device, state->swapchain->extent(), *state->resources) ||
                !ensureSceneRendererFormat(*state->device, state->swapchain->format(), *state->resources)) {
                return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Failed to rebuild runtime depth/renderer resources in smoke mode.");
            }
            ++state->recreateCount;
            state->needsRecreate = false;
        }

        const uint64_t prevNextTimeline = state->frameState->nextTimelineValue;
        const FrameOutcome outcome = renderSceneRuntimeFrame(
            *state->device,
            *state->swapchain,
            *state->graphicsQueue,
            *state->presentQueue,
            *state->frameTimeline,
            *state->frameState,
            *state->resources,
            *state->scene,
            state->camera,
            state->needsRecreate
        );
        if (outcome == FrameOutcome::Failed) {
            return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Runtime frame rendering failed.");
        }
        if (state->frameState->nextTimelineValue > prevNextTimeline) {
            ++state->framesCompleted;
        }
        return {};
    }

    [[nodiscard]] bool sceneHasActiveTickBehavior(const aru::engine::Scene& scene) noexcept {
        const aru::engine::BehaviorGraph& graph = scene.behaviorGraph();
        for (const aru::engine::BehaviorNode& node : graph.nodes()) {
            if (!node.enabled || node.kind != aru::engine::BehaviorNodeKind::OnTick) {
                continue;
            }
            for (const aru::engine::BehaviorEdge& edge : graph.edges()) {
                if (edge.fromNodeId == node.id) {
                    return true;
                }
            }
        }
        return false;
    }

    [[nodiscard]] int runSceneRuntimeMode(std::string_view scenePath, bool smokeMode) {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        aru::engine::Scene scene{};
        std::string        sceneName{"Untitled"};
        const auto         loadResult = aru::engine::loadSceneFile(scenePath, scene, &sceneName);
        if (!loadResult.has_value()) {
            base::logError("Sandbox", "Failed to load scene '{}': {}", scenePath, loadResult.error().format());
            return 1;
        }
        if (smokeMode && scene.entityCount() == 0u) {
            base::logError("Sandbox", "Runtime smoke failed: loaded scene '{}' contains 0 entities", scenePath);
            return 1;
        }

        const bool expectTickActions = sceneHasActiveTickBehavior(scene);

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }
        auto  context_owner = std::move(contextResult.value());
        auto& context       = *context_owner;

        const base::Flags<win::WindowFlag> windowFlags = smokeMode
            ? base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
            : (win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi})));
        const win::WindowDesc desc{
            .title  = std::string{"Arunimesta Runtime — "} + sceneName,
            .extent = smokeMode ? win::WindowExtent{.width = 640u, .height = 360u} : win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create runtime window: {}", windowResult.error().format());
            return 1;
        }
        auto  window_owner = std::move(windowResult.value());
        auto& window       = *window_owner;

        int exitCode = 0;

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .application_name = smokeMode ? "Arunimesta Runtime Smoke" : "Arunimesta Runtime"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }
            auto  instance_owner = std::move(instanceResult.value());
            auto& instance       = *instance_owner;

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surfaceResult.value());
            auto& surface       = *surface_owner;

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::AdapterInfo& info = adapterResult.value().get().info();

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapter_index = info.adapter_index}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            auto  device_owner = std::move(deviceResult.value());
            auto& device       = *device_owner;

            auto graphicsQueueResult = device.graphicsQueue();
            auto presentQueueResult  = device.presentQueue();
            if (!graphicsQueueResult.has_value() || !presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics/present queues for runtime mode");
                return 1;
            }
            const gfx::Queue& graphicsQueue = graphicsQueueResult.value().get();
            const gfx::Queue& presentQueue  = presentQueueResult.value().get();

            gfx::SwapchainDesc swapchainDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
            if (!swapchainResult.has_value()) {
                base::logError("Sandbox", "Failed to create runtime swapchain: {}", swapchainResult.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapchainResult.value());
            auto& swapchain       = *swapchain_owner;

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Sandbox", "Failed to create runtime timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timelineResult.value());
            auto& frameTimeline  = *timeline_owner;

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            SceneRuntimeResources resources{};
            if (!initSceneRuntimeResources(device, swapchain.format(), swapchain.extent(), resources)) {
                destroySceneRuntimeResources(device, resources);
                return 1;
            }

            SceneRuntimeAppState appState{
                .scene         = &scene,
                .context       = &context,
                .window        = &window,
                .device        = &device,
                .swapchain     = &swapchain,
                .graphicsQueue = &graphicsQueue,
                .presentQueue  = &presentQueue,
                .frameTimeline = &frameTimeline,
                .frameState    = &frameState,
                .resources     = &resources,
                .swapchainDesc = &swapchainDesc,
                .smokeMode     = smokeMode
            };

            for (const aru::engine::EntityId entity : scene.entities()) {
                const aru::engine::CameraComponent* cam = scene.cameras().get(entity);
                if (cam != nullptr && cam->primary) {
                    appState.camera.fovYRadians = cam->fovYRadians;
                    appState.camera.nearPlane   = cam->nearPlane;
                    appState.camera.farPlane    = cam->farPlane;
                    break;
                }
            }

            aru::engine::StepApp stepApp{
                aru::engine::AppCallbacks{
                    .onFixedTick = onSceneRuntimeFixedTick,
                    .onUpdate    = onSceneRuntimeUpdate,
                    .onRender    = onSceneRuntimeRender,
                    .userState   = &appState
                },
                1.0f / 60.0f
            };
            if (const auto initRes = stepApp.init(); !initRes.has_value()) {
                base::logError("Sandbox", "Runtime StepApp::init failed: {}", initRes.error().format());
                static_cast<void>(device.waitIdle());
                destroySceneRuntimeResources(device, resources);
                return 1;
            }

            if (smokeMode) {
                uint32_t retries = 0u;
                while (appState.framesCompleted < 8u) {
                    context.pollEvents();
                    appState.latchedInput.latchFromInputState(window.input());
                    device.collectDeferredDestructions();

                    if (appState.framesCompleted == 5u && appState.recreateCount == 0u) {
                        swapchainDesc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto recRes = swapchain.recreate(swapchainDesc); !recRes.has_value()) {
                            base::logError("Sandbox", "Explicit runtime smoke swapchain recreate failed: {}", recRes.error().format());
                            exitCode = 1;
                            break;
                        }
                        if (!ensureSceneDepthImage(device, swapchain.extent(), resources) ||
                            !ensureSceneRendererFormat(device, swapchain.format(), resources)) {
                            exitCode = 1;
                            break;
                        }
                        ++appState.recreateCount;
                        appState.needsRecreate = false;
                    }

                    const uint32_t beforeFrames = appState.framesCompleted;
                    const auto     stepRes      = stepApp.step(1.0f / 60.0f);
                    if (!stepRes.has_value()) {
                        base::logError("Sandbox", "Runtime smoke StepApp::step failed: {}", stepRes.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (appState.framesCompleted == beforeFrames) {
                        if (++retries > 8u) {
                            base::logError("Sandbox", "Runtime smoke exceeded frame retry limit");
                            exitCode = 1;
                            break;
                        }
                    }
                    else {
                        retries = 0u;
                    }
                }
            }
            else {
                auto prevTime = std::chrono::steady_clock::now();
                while (!window.shouldClose()) {
                    context.pollEvents();
                    appState.latchedInput.latchFromInputState(window.input());
                    device.collectDeferredDestructions();

                    const auto  now = std::chrono::steady_clock::now();
                    const float dt  = std::chrono::duration<float>(now - prevTime).count();
                    prevTime        = now;

                    const auto stepRes = stepApp.step(dt);
                    if (!stepRes.has_value()) {
                        base::logError("Sandbox", "Runtime StepApp::step failed: {}", stepRes.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (stepRes.value() == aru::engine::StepStatus::Exit) {
                        break;
                    }
                }
            }

            stepApp.shutdown();

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Runtime device.waitIdle failed on exit: {}", waitResult.error().format());
                exitCode = 1;
            }

            destroySceneRuntimeResources(device, resources);

            const gfx::MemoryStats stats       = device.memoryStats();
            const uint64_t         valErrors   = instance.validationErrorCount();
            const uint64_t         valWarnings = instance.validationWarningCount();

            if (smokeMode) {
                if (expectTickActions && appState.totalActionsExecuted == 0u) {
                    base::logError("Sandbox", "Runtime smoke expected tick behavior actions to run, got 0");
                    exitCode = 1;
                }
                if (device.imageCount() != 0u || device.samplerCount() != 0u || device.bindlessTextureCount() != 0u ||
                    device.pipelineCount() != 0u || device.shaderCount() != 0u || device.bufferCount() != 0u ||
                    stats.allocation_count != 0u) {
                    base::logError(
                        "Sandbox",
                        "Runtime smoke resource leak detected (images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={})",
                        device.imageCount(),
                        device.samplerCount(),
                        device.bindlessTextureCount(),
                        device.pipelineCount(),
                        device.shaderCount(),
                        device.bufferCount(),
                        stats.allocation_count
                    );
                    exitCode = 1;
                }
                if (valErrors > 0u || valWarnings > 0u) {
                    base::logError("Sandbox", "Runtime smoke failed with {} validation error(s) and {} warning(s)", valErrors, valWarnings);
                    exitCode = 1;
                }
                if (exitCode == 0) {
                    base::logInfo(
                        "Sandbox",
                        "Scene runtime smoke passed (scene='{}', entities={}, behaviorNodes={}, actionsExecuted={}, frames={}, recreates={}, images={}, pipelines={}, shaders={}, buffers={}, allocations={}, validationErrors={}, validationWarnings={})",
                        sceneName,
                        scene.entityCount(),
                        scene.behaviorGraph().nodeCount(),
                        appState.totalActionsExecuted,
                        appState.framesCompleted,
                        appState.recreateCount,
                        device.imageCount(),
                        device.pipelineCount(),
                        device.shaderCount(),
                        device.bufferCount(),
                        stats.allocation_count,
                        valErrors,
                        valWarnings
                    );
                }
            }
            else if (valErrors > 0u) {
                base::logError("Sandbox", "Runtime exiting with {} Vulkan validation error(s)", valErrors);
                exitCode = 1;
            }
        }

        window_owner.reset();
        const auto destroyed = (context.windowCount() == 0u);
        if (!destroyed) {
            base::logError("Sandbox", "Failed to destroy runtime window cleanly");
            return 1;
        }
        base::logInfo("Sandbox", "Scene runtime exiting cleanly (scene='{}', destroyed={}, remainingWindows={})", sceneName, destroyed, context.windowCount());
        return exitCode;
    }
}

int main(int argc, char* argv[]) {
    bool             smokeMode = false;
    std::string_view scenePath{};
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "--smoke") {
            smokeMode = true;
        }
        else if (arg == "--scene") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing scene path after --scene");
                return 1;
            }
            scenePath = std::string_view{argv[++i]};
        }
    }

    if (!scenePath.empty()) {
        return runSceneRuntimeMode(scenePath, smokeMode);
    }
    if (smokeMode) {
        return runSmokeMode();
    }
    return runInteractiveMode();
}
