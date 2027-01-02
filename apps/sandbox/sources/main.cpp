#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

import aru;

namespace {
    using GetCurrentProcessIdFn = uint32_t (*)();
    inline constexpr auto max_frames_in_flight = uint32_t{2u};

    enum class FrameOutcome : uint32_t {
        Presented     = 0,
        NeedsRecreate = 1,
        Failed        = 2
    };

    struct FrameSyncState {
        std::vector<aru::graphics::CommandPoolHandle>     command_pools{};
        std::vector<aru::graphics::CommandBufferHandle>   command_buffers{};
        std::vector<aru::graphics::BinarySemaphoreHandle> acquire_semaphores{};
        std::array<uint64_t, max_frames_in_flight>        slot_timeline_values{0u, 0u};
        uint64_t                                          next_timeline_value{1u};
        uint32_t                                          slot{0u};
    };

    [[nodiscard]] aru::graphics::ClearColor computeClearColor(std::chrono::steady_clock::time_point start_time) noexcept {
        const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - start_time).count();
        return aru::graphics::ClearColor{
            .r = 0.08f + 0.07f * std::sin(elapsed * 1.1f),
            .g = 0.14f + 0.10f * std::sin(elapsed * 1.1f + 2.0943951f),
            .b = 0.24f + 0.14f * std::sin(elapsed * 1.1f + 4.1887902f),
            .a = 1.0f
        };
    }

    [[nodiscard]] bool initFrameSyncState(aru::graphics::Device& device, FrameSyncState& frame_state) {
        frame_state.command_pools.reserve(max_frames_in_flight);
        frame_state.command_buffers.reserve(max_frames_in_flight);
        frame_state.acquire_semaphores.reserve(max_frames_in_flight);

        for (auto i = uint32_t{0u}; i < max_frames_in_flight; ++i) {
            auto pool_result = device.createCommandPool();
            if (!pool_result.has_value()) {
                aru::base::logError("Sandbox", "Failed to create command pool {}: {}", i, pool_result.error().format());
                return false;
            }
            frame_state.command_pools.push_back(std::move(pool_result.value()));

            auto cmd_result = frame_state.command_pools.back()->allocateCommandBuffer();
            if (!cmd_result.has_value()) {
                aru::base::logError("Sandbox", "Failed to allocate command buffer {}: {}", i, cmd_result.error().format());
                return false;
            }
            frame_state.command_buffers.push_back(std::move(cmd_result.value()));

            auto sem_result = device.createBinarySemaphore();
            if (!sem_result.has_value()) {
                aru::base::logError("Sandbox", "Failed to create acquire semaphore {}: {}", i, sem_result.error().format());
                return false;
            }
            frame_state.acquire_semaphores.push_back(std::move(sem_result.value()));
        }

        return true;
    }

    struct alignas(16) TriangleVertex {
        float position[4];
        float color[4];
    };
    static_assert(sizeof(TriangleVertex) == 32u);

    struct TrianglePushConstants {
        uint64_t vertex_buffer_address{0u};
        float    time{0.0f};
        float    aspect_ratio{1.0f};
    };
    static_assert(sizeof(TrianglePushConstants) == 16u);

    struct TriangleResources {
        aru::graphics::BufferHandle   vertex_buffer{};
        uint64_t                      vertex_buffer_address{0u};
        aru::graphics::PipelineHandle pipeline{};
        aru::graphics::Format         pipeline_format{aru::graphics::Format::Unknown};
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

        auto texture          = render2d::Texture2D{};
        auto batch_owner      = render2d::SpriteBatchHandle{};
        auto offscreen_image  = gfx::ImageHandle{};
        auto ok               = false;

        const auto cleanup = [&]() noexcept {
            static_cast<void>(device.waitIdle());
            if (batch_owner) {
                batch_owner->destroy(device);
                batch_owner.reset();
            }
            if (offscreen_image.isValid()) {
                static_cast<void>(device.destroyImage(offscreen_image));
                offscreen_image = {};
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
            .color_format            = gfx::Format::R8G8B8A8Unorm,
            .shader_spirv_words      = std::span{spriteSpirv},
            .max_frames_in_flight    = 1u,
            .initial_sprite_capacity = 128u
        });
        if (!batchResult.has_value()) {
            base::logError("Sandbox", "Failed to create SpriteBatch: {}", batchResult.error().format());
            cleanup();
            return false;
        }
        batch_owner = std::move(batchResult.value());

        constexpr auto offscreen_extent = gfx::Extent2D{.width = 128u, .height = 128u};
        const auto     offscreen_usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto     img_result       = device.createImage(gfx::ImageDesc{
            .extent = offscreen_extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = offscreen_usage
        });
        if (!img_result.has_value()) {
            base::logError("Sandbox", "Failed to create offscreen SpriteBatch image: {}", img_result.error().format());
            cleanup();
            return false;
        }
        offscreen_image = img_result.value();

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            base::logError("Sandbox", "device.waitIdle failed before SpriteBatch smoke render: {}", waitResult.error().format());
            cleanup();
            return false;
        }

        if (const auto resetResult = frameState.command_pools[0]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "CommandPool reset failed for SpriteBatch smoke render: {}", resetResult.error().format());
            cleanup();
            return false;
        }

        const auto& cmd = *frameState.command_buffers[0];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer begin failed for SpriteBatch smoke render: {}", beginResult.error().format());
            cleanup();
            return false;
        }

        if (const auto b1 = cmd.transitionImage(offscreen_image, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b1.has_value()) {
            base::logError("Sandbox", "Offscreen transition Undefined -> ColorAttachment failed: {}", b1.error().format());
            cleanup();
            return false;
        }

        if (const auto r1 = cmd.beginRendering(offscreen_image, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.06f, 0.08f, 0.12f, 1.0f}}); !r1.has_value()) {
            base::logError("Sandbox", "Offscreen beginRendering failed: {}", r1.error().format());
            cleanup();
            return false;
        }

        auto cam = render2d::Camera2D{};
        cam.viewport_size = {static_cast<float>(offscreen_extent.width), static_cast<float>(offscreen_extent.height)};

        auto& sprite_batch = *batch_owner;
        sprite_batch.begin(cam);
        for (auto i = uint32_t{0u}; i < 128u; ++i) {
            const auto x = -56.0f + static_cast<float>(i % 16u) * 7.5f;
            const auto y = -56.0f + static_cast<float>(i / 16u) * 14.0f;
            sprite_batch.drawSprite(render2d::SpriteDesc{
                .position               = {x, y},
                .size                   = {12.0f, 12.0f},
                .origin                 = {0.5f, 0.5f},
                .rotation_radians       = static_cast<float>(i) * 0.05f,
                .uv_min                 = {0.0f, 0.0f},
                .uv_max                 = {1.0f, 1.0f},
                .color                  = {1.0f, 1.0f, 1.0f, 1.0f},
                .bindless_texture_index = texture.bindless_index,
                .sort_layer             = static_cast<float>(i % 4u)
            });
        }
        sprite_batch.end();

        const auto flushResult = sprite_batch.flush(device, cmd, 0u, offscreen_extent);
        cmd.endRendering();
        if (!flushResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch::flush failed in smoke mode: {}", flushResult.error().format());
            cleanup();
            return false;
        }

        const auto draws = flushResult.value();
        if (draws != 1u) {
            base::logError("Sandbox", "Expected SpriteBatch::flush to emit 1 draw call for 128 sprites, got {}", draws);
            cleanup();
            return false;
        }

        if (const auto b2 = cmd.transitionImage(offscreen_image, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly); !b2.has_value()) {
            base::logError("Sandbox", "Offscreen transition ColorAttachment -> ShaderReadOnly failed: {}", b2.error().format());
            cleanup();
            return false;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer end failed for SpriteBatch smoke render: {}", endResult.error().format());
            cleanup();
            return false;
        }

        const auto                                     signal_value = frameState.next_timeline_value;
        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>  signalTimeline{
            gfx::TimelineSemaphoreOp{.semaphore = &frameTimeline, .value = signal_value, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        if (const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                .command_buffers            = std::span{cmdBuffers},
                .signal_timeline_semaphores = std::span{signalTimeline}
            }); !submitResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch smoke submit failed: {}", submitResult.error().format());
            cleanup();
            return false;
        }
        frameState.slot_timeline_values[0] = signal_value;
        ++frameState.next_timeline_value;

        if (const auto waitResult = frameTimeline.wait(signal_value); !waitResult.has_value()) {
            base::logError("Sandbox", "SpriteBatch smoke timeline wait failed: {}", waitResult.error().format());
            cleanup();
            return false;
        }

        base::logInfo("Sandbox", "SpriteBatch facade smoke ok (sprites={}, draws={}, tex={}x{}, bindless={})", sprite_batch.spriteCount(), draws, texture.extent.width, texture.extent.height, texture.bindless_index);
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
        outResources.vertex_buffer = vbResult.value();

        const auto uploadResult = device.uploadBufferData(outResources.vertex_buffer, 0u, std::as_bytes(std::span{vertices}));
        if (!uploadResult.has_value()) {
            base::logError("Sandbox", "Failed to upload triangle vertex buffer: {}", uploadResult.error().format());
            static_cast<void>(device.destroyBuffer(outResources.vertex_buffer));
            outResources.vertex_buffer = {};
            return false;
        }

        const auto infoResult = device.bufferInfo(outResources.vertex_buffer);
        if (!infoResult.has_value() || infoResult.value().device_address == 0u) {
            base::logError("Sandbox", "Failed to query valid device address for triangle vertex buffer");
            static_cast<void>(device.destroyBuffer(outResources.vertex_buffer));
            outResources.vertex_buffer = {};
            return false;
        }
        outResources.vertex_buffer_address = infoResult.value().device_address;

        const auto pipelineResult = createTrianglePipeline(device, colorFormat);
        if (!pipelineResult.has_value()) {
            base::logError("Sandbox", "Failed to create triangle graphics pipeline: {}", pipelineResult.error().format());
            static_cast<void>(device.destroyBuffer(outResources.vertex_buffer));
            outResources.vertex_buffer         = {};
            outResources.vertex_buffer_address = 0u;
            return false;
        }

        outResources.pipeline        = pipelineResult.value();
        outResources.pipeline_format = colorFormat;
        return true;
    }

    [[nodiscard]] bool ensureTrianglePipelineFormat(
        aru::graphics::Device& device,
        aru::graphics::Format  newFormat,
        TriangleResources&     resources
    ) {
        if (resources.pipeline_format == newFormat) {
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

        resources.pipeline        = pipelineResult.value();
        resources.pipeline_format = newFormat;
        return true;
    }

    void destroyTriangleResources(aru::graphics::Device& device, TriangleResources& resources) noexcept {
        if (resources.pipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.pipeline));
            resources.pipeline = {};
        }
        if (resources.vertex_buffer.isValid()) {
            static_cast<void>(device.destroyBuffer(resources.vertex_buffer));
            resources.vertex_buffer         = {};
            resources.vertex_buffer_address = 0u;
        }
        resources.pipeline_format = aru::graphics::Format::Unknown;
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

        const auto slot = frameState.slot;

        if (frameState.slot_timeline_values[slot] > 0u) {
            const auto waitResult = frameTimeline.wait(frameState.slot_timeline_values[slot]);
            if (!waitResult.has_value()) {
                base::logError("Sandbox", "Timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(*frameState.acquire_semaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Sandbox", "acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        auto suboptimal_acquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
        if (!renderFinishedResult.has_value()) {
            base::logError("Sandbox", "renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const auto& render_finished = renderFinishedResult.value().get();

        if (const auto resetResult = frameState.command_pools[slot]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto& cmd = *frameState.command_buffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !barrierResult.has_value()) {
            base::logError("Sandbox", "Transition Undefined -> ColorAttachment failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto color_attachment = gfx::ColorAttachmentDesc{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::Store,
            .clear_color = clearColor
        };
        if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, color_attachment); !renderResult.has_value()) {
            base::logError("Sandbox", "beginSwapchainRendering failed: {}", renderResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto extent       = swapchain.extent();
        const auto aspect_ratio = (extent.height > 0u) ? (static_cast<float>(extent.width) / static_cast<float>(extent.height)) : 1.0f;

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

        const auto pc = TrianglePushConstants{
            .vertex_buffer_address = triangle.vertex_buffer_address,
            .time                  = elapsedSeconds,
            .aspect_ratio          = aspect_ratio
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

        const auto signal_value = frameState.next_timeline_value;

        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = frameState.acquire_semaphores[slot].get(),
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = &render_finished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = &frameTimeline,
                .value     = signal_value,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const auto submit_desc = gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmdBuffers},
            .wait_binary_semaphores     = std::span{waitBinary},
            .signal_binary_semaphores   = std::span{signalBinary},
            .signal_timeline_semaphores = std::span{signalTimeline}
        };

        if (const auto submitResult = graphicsQueue.submit(submit_desc); !submitResult.has_value()) {
            base::logError("Sandbox", "graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&render_finished};
        const auto present_desc = gfx::QueuePresentDesc{
            .swapchain       = &swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{presentWaits}
        };

        const auto presentResult = presentQueue.present(present_desc);
        if (!presentResult.has_value()) {
            base::logError("Sandbox", "presentQueue.present failed: {}", presentResult.error().format());
            return FrameOutcome::Failed;
        }

        frameState.slot_timeline_values[slot] = signal_value;
        ++frameState.next_timeline_value;
        frameState.slot = (slot + 1u) % max_frames_in_flight;

        const auto present_status = presentResult.value();
        if (suboptimal_acquire || present_status == gfx::SwapchainStatus::OutOfDate || present_status == gfx::SwapchainStatus::Suboptimal) {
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
                        if (frameState.next_timeline_value > framesCompleted + 1u) {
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

            const auto vertex_buffer_address = triangle.vertex_buffer_address;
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
                vertex_buffer_address,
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
        aru::graphics::ImageHandle      depth_image{};
        aru::graphics::Extent2D         depth_extent{};
        aru::render3d::Renderer3DHandle renderer3d_owner{};
        aru::graphics::Format            renderer_color_format{aru::graphics::Format::Unknown};
        aru::render3d::GpuMesh           pyramid_mesh{};
        aru::render3d::GpuMesh           cube_mesh{};
        aru::render3d::GpuMesh           sphere_mesh{};
        aru::render3d::GpuMesh           plane_mesh{};
        std::vector<uint32_t>            mesh_spirv{};
        std::vector<uint32_t>            shadow_spirv{};
        std::vector<uint32_t>            grid_spirv{};
        std::vector<uint32_t>            gizmo_spirv{};
        aru::render2d::SpriteBatchHandle sprite_batch_owner{};
        aru::graphics::Format            sprite_color_format{aru::graphics::Format::Unknown};
        aru::graphics::SamplerHandle     sprite_sampler{};
        aru::render2d::Texture2D         icon_texture{};
        std::vector<uint32_t>            sprite_spirv{};
    };

    enum class SceneRenderMode : uint32_t {
        Auto   = 0,
        Only3D = 1,
        Only2D = 2
    };

    [[nodiscard]] constexpr std::string_view sceneRenderModeName(SceneRenderMode mode) noexcept {
        switch (mode) {
            case SceneRenderMode::Only3D:
                return "3d";
            case SceneRenderMode::Only2D:
                return "2d";
            case SceneRenderMode::Auto:
            default:
                return "auto";
        }
    }

    [[nodiscard]] aru::base::Result<aru::render2d::Texture2D> loadRuntimeIconTexture(
        aru::graphics::Device&       device,
        aru::graphics::SamplerHandle sampler
    ) {
        namespace base     = aru::base;
        namespace render2d = aru::render2d;

#if defined(ARU_ASSETS_DIR)
        const auto configured_path = std::string{ARU_ASSETS_DIR} + "/icon.png";
        auto       icon_res        = render2d::loadTexture2D(device, sampler, configured_path);
        if (icon_res.has_value()) {
            return icon_res;
        }
#endif
        const auto fallback_path = std::string{"assets/icon.png"};
        auto       rel_res       = render2d::loadTexture2D(device, sampler, fallback_path);
        if (rel_res.has_value()) {
            return rel_res;
        }

        base::logWarn("Sandbox", "Failed to load icon.png ({}); falling back to 64x64 checkerboard texture", rel_res.error().format());
        return render2d::createTexture2D(device, sampler, render2d::makeCheckerboardImage(64u, 64u));
    }

    void destroySceneDepthImage(aru::graphics::Device& device, SceneRuntimeResources& resources) noexcept {
        if (resources.depth_image.isValid()) {
            static_cast<void>(device.destroyImage(resources.depth_image));
            resources.depth_image = {};
        }
        resources.depth_extent = {};
    }

    [[nodiscard]] bool ensureSceneDepthImage(
        aru::graphics::Device&  device,
        aru::graphics::Extent2D extent,
        SceneRuntimeResources&  resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        if (resources.depth_image.isValid() && resources.depth_extent == extent) {
            return true;
        }
        if (extent.width == 0u || extent.height == 0u) {
            return false;
        }

        if (resources.depth_image.isValid()) {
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

        resources.depth_image  = depthResult.value();
        resources.depth_extent = extent;
        return true;
    }

    [[nodiscard]] bool ensureSceneRendererFormat(
        aru::graphics::Device& device,
        aru::graphics::Format  colorFormat,
        SceneRuntimeResources& resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const auto need_3d = !resources.renderer3d_owner || resources.renderer_color_format != colorFormat;
        const auto need_2d = !resources.sprite_batch_owner || resources.sprite_color_format != colorFormat;
        if (!need_3d && !need_2d) {
            return true;
        }

        if (resources.renderer3d_owner || resources.sprite_batch_owner) {
            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "device.waitIdle failed before runtime renderer recreate: {}", waitResult.error().format());
                return false;
            }
        }

        if (need_3d) {
            if (resources.renderer3d_owner) {
                resources.renderer3d_owner->destroy(device);
                resources.renderer3d_owner.reset();
                resources.renderer_color_format = gfx::Format::Unknown;
            }

            auto rendererResult = aru::render3d::createRenderer3D(device, aru::render3d::Renderer3DDesc{
                .color_format          = colorFormat,
                .depth_format          = gfx::Format::D32Sfloat,
                .mesh_spirv_words      = std::span{resources.mesh_spirv},
                .grid_spirv_words      = std::span{resources.grid_spirv},
                .gizmo_spirv_words     = std::span{resources.gizmo_spirv},
                .max_frames_in_flight  = max_frames_in_flight,
                .initial_draw_capacity = 256u,
                .shadow_spirv_words    = std::span{resources.shadow_spirv},
                .shadow_map_resolution = 2048u
            });
            if (!rendererResult.has_value()) {
                base::logError("Sandbox", "Failed to create runtime Renderer3D: {}", rendererResult.error().format());
                return false;
            }

            resources.renderer3d_owner      = std::move(rendererResult.value());
            resources.renderer_color_format = colorFormat;
        }

        if (need_2d) {
            if (resources.sprite_batch_owner) {
                resources.sprite_batch_owner->destroy(device);
                resources.sprite_batch_owner.reset();
                resources.sprite_color_format = gfx::Format::Unknown;
            }

            auto spriteBatchResult = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
                .color_format            = colorFormat,
                .shader_spirv_words      = std::span{resources.sprite_spirv},
                .max_frames_in_flight    = max_frames_in_flight,
                .initial_sprite_capacity = 256u
            });
            if (!spriteBatchResult.has_value()) {
                base::logError("Sandbox", "Failed to create runtime SpriteBatch: {}", spriteBatchResult.error().format());
                return false;
            }

            resources.sprite_batch_owner  = std::move(spriteBatchResult.value());
            resources.sprite_color_format = colorFormat;
        }

        return true;
    }

    [[nodiscard]] bool initSceneRuntimeResources(
        aru::graphics::Device&  device,
        aru::graphics::Format   colorFormat,
        aru::graphics::Extent2D extent,
        SceneRuntimeResources&  resources
    ) {
        namespace gfx = aru::graphics;

        resources.mesh_spirv   = loadShaderSpirv("mesh3d.spv");
        resources.shadow_spirv = loadShaderSpirv("shadow3d.spv");
        resources.grid_spirv   = loadShaderSpirv("grid3d.spv");
        resources.gizmo_spirv  = loadShaderSpirv("gizmo3d.spv");
        resources.sprite_spirv = loadShaderSpirv("sprite2d.spv");
        if (resources.mesh_spirv.empty() || resources.shadow_spirv.empty() || resources.grid_spirv.empty() || resources.gizmo_spirv.empty() || resources.sprite_spirv.empty()) {
            aru::base::logError("Sandbox", "Failed to load mesh3d/shadow3d/grid3d/gizmo3d/sprite2d SPIR-V shaders for runtime mode");
            return false;
        }

        const auto sampler_result = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        if (!sampler_result.has_value()) {
            aru::base::logError("Sandbox", "Failed to create runtime sprite sampler: {}", sampler_result.error().format());
            return false;
        }
        resources.sprite_sampler = sampler_result.value();

        auto icon_result = loadRuntimeIconTexture(device, resources.sprite_sampler);
        if (!icon_result.has_value()) {
            aru::base::logError("Sandbox", "Failed to create runtime icon texture: {}", icon_result.error().format());
            return false;
        }
        resources.icon_texture = icon_result.value();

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

        return uploadOne(aru::render3d::makePyramidMesh(), resources.pyramid_mesh, "pyramid") &&
               uploadOne(aru::render3d::makeCubeMesh(), resources.cube_mesh, "cube") &&
               uploadOne(aru::render3d::makeUvSphereMesh(), resources.sphere_mesh, "sphere") &&
               uploadOne(aru::render3d::makePlaneMesh(), resources.plane_mesh, "plane");
    }

    void destroySceneRuntimeResources(aru::graphics::Device& device, SceneRuntimeResources& resources) noexcept {
        aru::render3d::destroyMesh(device, resources.plane_mesh);
        aru::render3d::destroyMesh(device, resources.sphere_mesh);
        aru::render3d::destroyMesh(device, resources.cube_mesh);
        aru::render3d::destroyMesh(device, resources.pyramid_mesh);
        if (resources.sprite_batch_owner) {
            resources.sprite_batch_owner->destroy(device);
            resources.sprite_batch_owner.reset();
        }
        resources.sprite_color_format = aru::graphics::Format::Unknown;
        aru::render2d::destroyTexture2D(device, resources.icon_texture);
        if (resources.sprite_sampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.sprite_sampler));
            resources.sprite_sampler = {};
        }
        if (resources.renderer3d_owner) {
            resources.renderer3d_owner->destroy(device);
            resources.renderer3d_owner.reset();
        }
        resources.renderer_color_format = aru::graphics::Format::Unknown;
        destroySceneDepthImage(device, resources);
    }

    [[nodiscard]] const aru::render3d::GpuMesh* resolveRuntimePrimitiveMesh(
        const SceneRuntimeResources&   resources,
        aru::engine::PrimitiveMeshKind kind
    ) noexcept {
        switch (kind) {
            case aru::engine::PrimitiveMeshKind::Pyramid:
                return &resources.pyramid_mesh;
            case aru::engine::PrimitiveMeshKind::Cube:
                return &resources.cube_mesh;
            case aru::engine::PrimitiveMeshKind::Sphere:
                return &resources.sphere_mesh;
            case aru::engine::PrimitiveMeshKind::Plane:
                return &resources.plane_mesh;
            case aru::engine::PrimitiveMeshKind::None:
            default:
                return nullptr;
        }
    }

    [[nodiscard]] bool sceneHasVisibleMeshes(const SceneRuntimeResources& resources, const aru::engine::Scene& scene) noexcept {
        for (const auto entity : scene.entities()) {
            const auto* mesh = scene.meshRenderers().get(entity);
            if (mesh == nullptr || !mesh->visible || mesh->mesh_kind == aru::engine::PrimitiveMeshKind::None) {
                continue;
            }
            const auto* gpu_mesh = resolveRuntimePrimitiveMesh(resources, mesh->mesh_kind);
            if (gpu_mesh != nullptr && gpu_mesh->isValid()) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool sceneHasVisibleSprites(const aru::engine::Scene& scene) noexcept {
        for (const auto entity : scene.entities()) {
            const auto* sp = scene.spriteRenderers().get(entity);
            if (sp != nullptr && sp->visible) {
                return true;
            }
        }
        return false;
    }

    struct ArenaMaterialOverride {
        uint32_t albedo_tex{0u};
        uint32_t normal_tex{0u};
        uint32_t roughness_tex{0u};
        float    roughness{0.65f};
        float    metallic{0.0f};
        float    normal_strength{1.0f};
        float    uv_scale{1.0f};
    };

    struct ArenaMaterialSet {
        aru::graphics::SamplerHandle material_sampler{};
        aru::render2d::Texture2D     floor_albedo{};
        aru::render2d::Texture2D     floor_normal{};
        aru::render2d::Texture2D     floor_mr{};
        aru::render2d::Texture2D     panel_albedo{};
        aru::render2d::Texture2D     panel_normal{};
        aru::render2d::Texture2D     panel_mr{};
        aru::render3d::GltfGpuAsset  artifact_gltf{};
    };

    struct ArenaExtraDraw {
        const aru::render3d::GpuMesh* mesh{nullptr};
        aru::render3d::MeshDrawDesc   draw_desc{};
    };

    void destroyArenaMaterials(aru::graphics::Device& device, ArenaMaterialSet& mats) noexcept {
        aru::render3d::destroyGltfAsset(device, mats.artifact_gltf);
        aru::render2d::destroyTexture2D(device, mats.panel_mr);
        aru::render2d::destroyTexture2D(device, mats.panel_normal);
        aru::render2d::destroyTexture2D(device, mats.panel_albedo);
        aru::render2d::destroyTexture2D(device, mats.floor_mr);
        aru::render2d::destroyTexture2D(device, mats.floor_normal);
        aru::render2d::destroyTexture2D(device, mats.floor_albedo);
        if (mats.material_sampler.isValid()) {
            static_cast<void>(device.destroySampler(mats.material_sampler));
            mats.material_sampler = {};
        }
    }

    [[nodiscard]] aru::render2d::DecodedImage makeProceduralTileAlbedo(uint32_t size, bool tech_panel) {
        auto img = aru::render2d::DecodedImage{
            .width        = size,
            .height       = size,
            .rgba8_pixels = std::vector<std::byte>(static_cast<size_t>(size) * size * 4u)
        };
        for (auto y = uint32_t{0u}; y < size; ++y) {
            for (auto x = uint32_t{0u}; x < size; ++x) {
                const auto u       = static_cast<float>(x) / static_cast<float>(size);
                const auto v       = static_cast<float>(y) / static_cast<float>(size);
                const auto idx     = (static_cast<size_t>(y) * size + x) * 4u;
                const auto cell_x  = (x % 32u);
                const auto cell_y  = (y % 32u);
                const auto mortar  = (cell_x < 2u || cell_y < 2u);
                const auto checker = (((x / 32u) + (y / 32u)) & 1u) != 0u;
                const auto grain   = std::sin(u * 42.0f) * std::cos(v * 37.0f) * 0.04f;

                auto r = 0.0f;
                auto g = 0.0f;
                auto b = 0.0f;
                if (tech_panel) {
                    const auto border = (x < 4u || y < 4u || x >= size - 4u || y >= size - 4u);
                    const auto rivet  = ((x == 10u || x == size - 11u) && (y == 10u || y == size - 11u));
                    if (border) {
                        r = 0.56f; g = 0.66f; b = 0.80f;
                    }
                    else if (rivet) {
                        r = 0.90f; g = 0.94f; b = 0.98f;
                    }
                    else if (mortar) {
                        r = 0.24f; g = 0.30f; b = 0.38f;
                    }
                    else {
                        r = 0.72f + grain; g = 0.78f + grain; b = 0.86f + grain;
                    }
                }
                else {
                    if (mortar) {
                        r = 0.26f; g = 0.29f; b = 0.36f;
                    }
                    else if (checker) {
                        r = 0.76f + grain; g = 0.80f + grain; b = 0.88f + grain;
                    }
                    else {
                        r = 0.58f + grain; g = 0.64f + grain; b = 0.74f + grain;
                    }
                }
                img.rgba8_pixels[idx + 0u] = static_cast<std::byte>(std::clamp(r, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 1u] = static_cast<std::byte>(std::clamp(g, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 2u] = static_cast<std::byte>(std::clamp(b, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 3u] = std::byte{255u};
            }
        }
        return img;
    }

    [[nodiscard]] aru::render2d::DecodedImage makeProceduralTileNormal(uint32_t size, bool tech_panel) {
        const auto height_at = [&](uint32_t x, uint32_t y) -> float {
            const auto wx = x % size;
            const auto wy = y % size;
            if (tech_panel) {
                const auto border = (wx < 4u || wy < 4u || wx >= size - 4u || wy >= size - 4u);
                if (border) {
                    return 0.9f;
                }
                const auto sx = wx % 32u;
                const auto sy = wy % 32u;
                return (sx < 2u || sy < 2u) ? 0.15f : 0.72f;
            }
            const auto sx = wx % 32u;
            const auto sy = wy % 32u;
            if (sx < 2u || sy < 2u) {
                return 0.10f;
            }
            const auto dx = std::min(sx - 2u, 31u - sx);
            const auto dy = std::min(sy - 2u, 31u - sy);
            const auto d  = std::min(dx, dy);
            return std::min(1.0f, 0.35f + static_cast<float>(d) * 0.18f);
        };

        auto img = aru::render2d::DecodedImage{
            .width        = size,
            .height       = size,
            .rgba8_pixels = std::vector<std::byte>(static_cast<size_t>(size) * size * 4u)
        };
        for (auto y = uint32_t{0u}; y < size; ++y) {
            for (auto x = uint32_t{0u}; x < size; ++x) {
                const auto h_l = height_at((x + size - 1u) % size, y);
                const auto h_r = height_at((x + 1u) % size, y);
                const auto h_d = height_at(x, (y + size - 1u) % size);
                const auto h_u = height_at(x, (y + 1u) % size);
                const auto n   = aru::math::normalize(aru::math::Vec3{(h_l - h_r) * 2.8f, (h_d - h_u) * 2.8f, 1.0f});
                const auto idx = (static_cast<size_t>(y) * size + x) * 4u;
                img.rgba8_pixels[idx + 0u] = static_cast<std::byte>(std::clamp(n.x * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 1u] = static_cast<std::byte>(std::clamp(n.y * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 2u] = static_cast<std::byte>(std::clamp(n.z * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f);
                img.rgba8_pixels[idx + 3u] = std::byte{255u};
            }
        }
        return img;
    }

    [[nodiscard]] aru::render2d::DecodedImage makeProceduralTileMetallicRoughness(uint32_t size, bool tech_panel) {
        auto img = aru::render2d::DecodedImage{
            .width        = size,
            .height       = size,
            .rgba8_pixels = std::vector<std::byte>(static_cast<size_t>(size) * size * 4u)
        };
        for (auto y = uint32_t{0u}; y < size; ++y) {
            for (auto x = uint32_t{0u}; x < size; ++x) {
                const auto idx    = (static_cast<size_t>(y) * size + x) * 4u;
                const auto mortar = ((x % 32u) < 2u || (y % 32u) < 2u);
                const auto border = tech_panel && (x < 4u || y < 4u || x >= size - 4u || y >= size - 4u);
                const auto rough  = mortar ? 0.96f : (border ? 0.25f : (tech_panel ? 0.42f : 0.62f));
                const auto metal  = border ? 0.85f : (tech_panel ? 0.35f : 0.05f);
                img.rgba8_pixels[idx + 0u] = std::byte{255u};
                img.rgba8_pixels[idx + 1u] = static_cast<std::byte>(rough * 255.0f);
                img.rgba8_pixels[idx + 2u] = static_cast<std::byte>(metal * 255.0f);
                img.rgba8_pixels[idx + 3u] = std::byte{255u};
            }
        }
        return img;
    }

    [[nodiscard]] std::vector<std::byte> buildShowcaseArtifactGlb() {
        const auto append_le32 = [](std::vector<std::byte>& out, uint32_t v) {
            const auto* p = reinterpret_cast<const std::byte*>(&v);
            out.insert(out.end(), p, p + 4u);
        };
        const auto append_f32 = [](std::vector<std::byte>& out, float v) {
            const auto* p = reinterpret_cast<const std::byte*>(&v);
            out.insert(out.end(), p, p + 4u);
        };
        const auto append_u16 = [](std::vector<std::byte>& out, uint16_t v) {
            const auto* p = reinterpret_cast<const std::byte*>(&v);
            out.insert(out.end(), p, p + 2u);
        };

        // Faceted octahedron crystal monument (24 unshared vertices = crisp flat shading, 8 triangles).
        const auto v_top = aru::math::Vec3{ 0.0f,  1.25f,  0.0f};
        const auto v_bot = aru::math::Vec3{ 0.0f, -1.00f,  0.0f};
        const auto v_px  = aru::math::Vec3{ 0.72f, 0.05f,  0.0f};
        const auto v_nx  = aru::math::Vec3{-0.72f, 0.05f,  0.0f};
        const auto v_pz  = aru::math::Vec3{ 0.0f,  0.05f,  0.72f};
        const auto v_nz  = aru::math::Vec3{ 0.0f,  0.05f, -0.72f};

        struct Tri { aru::math::Vec3 a, b, c; };
        const auto tris = std::array<Tri, 8>{{
            {v_pz, v_px, v_top}, {v_px, v_nz, v_top}, {v_nz, v_nx, v_top}, {v_nx, v_pz, v_top},
            {v_px, v_pz, v_bot}, {v_nz, v_px, v_bot}, {v_nx, v_nz, v_bot}, {v_pz, v_nx, v_bot}
        }};

        auto pos_bytes  = std::vector<std::byte>{};
        auto norm_bytes = std::vector<std::byte>{};
        auto uv_bytes   = std::vector<std::byte>{};
        auto idx_bytes  = std::vector<std::byte>{};
        auto vert_id    = uint16_t{0u};
        for (const auto& t : tris) {
            const auto n = aru::math::normalize(aru::math::cross(t.b - t.a, t.c - t.a));
            for (const auto* v : {&t.a, &t.b, &t.c}) {
                append_f32(pos_bytes, v->x); append_f32(pos_bytes, v->y); append_f32(pos_bytes, v->z);
                append_f32(norm_bytes, n.x); append_f32(norm_bytes, n.y); append_f32(norm_bytes, n.z);
            }
            append_f32(uv_bytes, 0.0f); append_f32(uv_bytes, 1.0f);
            append_f32(uv_bytes, 1.0f); append_f32(uv_bytes, 1.0f);
            append_f32(uv_bytes, 0.5f); append_f32(uv_bytes, 0.0f);
            append_u16(idx_bytes, vert_id++);
            append_u16(idx_bytes, vert_id++);
            append_u16(idx_bytes, vert_id++);
        }

        auto bin = std::vector<std::byte>{};
        const auto pos_off  = bin.size(); bin.insert(bin.end(), pos_bytes.begin(), pos_bytes.end());
        const auto norm_off = bin.size(); bin.insert(bin.end(), norm_bytes.begin(), norm_bytes.end());
        const auto uv_off   = bin.size(); bin.insert(bin.end(), uv_bytes.begin(), uv_bytes.end());
        const auto idx_off  = bin.size(); bin.insert(bin.end(), idx_bytes.begin(), idx_bytes.end());
        while ((bin.size() % 4u) != 0u) {
            bin.push_back(std::byte{0u});
        }

        auto json = std::string{
            R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
            R"("nodes":[{"name":"CrystalArtifact","mesh":0,"translation":[0.0,1.15,0.0]}],)"
            R"("materials":[{"name":"Crystal","pbrMetallicRoughness":{"baseColorFactor":[0.55,0.92,1.0,1.0],"roughnessFactor":0.22,"metallicFactor":0.75}}],)"
            R"("meshes":[{"name":"CrystalMesh","primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"indices":3,"material":0}]}],)"
            R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + R"(}],)"
            R"("bufferViews":[)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(pos_off) + R"(,"byteLength":)" + std::to_string(pos_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(norm_off) + R"(,"byteLength":)" + std::to_string(norm_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(uv_off) + R"(,"byteLength":)" + std::to_string(uv_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(idx_off) + R"(,"byteLength":)" + std::to_string(idx_bytes.size()) + R"(}],)"
            R"("accessors":[)"
            R"({"bufferView":0,"componentType":5126,"count":24,"type":"VEC3"},)"
            R"({"bufferView":1,"componentType":5126,"count":24,"type":"VEC3"},)"
            R"({"bufferView":2,"componentType":5126,"count":24,"type":"VEC2"},)"
            R"({"bufferView":3,"componentType":5123,"count":24,"type":"SCALAR"}]})"
        };
        while ((json.size() % 4u) != 0u) {
            json.push_back(' ');
        }

        auto glb = std::vector<std::byte>{};
        const auto total_len = static_cast<uint32_t>(12u + 8u + json.size() + 8u + bin.size());
        append_le32(glb, 0x46546C67u);
        append_le32(glb, 2u);
        append_le32(glb, total_len);
        append_le32(glb, static_cast<uint32_t>(json.size()));
        append_le32(glb, 0x4E4F534Au);
        for (const auto ch : json) {
            glb.push_back(static_cast<std::byte>(ch));
        }
        append_le32(glb, static_cast<uint32_t>(bin.size()));
        append_le32(glb, 0x004E4942u);
        glb.insert(glb.end(), bin.begin(), bin.end());
        return glb;
    }

    [[nodiscard]] bool initArenaMaterials(aru::graphics::Device& device, ArenaMaterialSet& mats, std::string_view external_gltf_path = {}) {
        namespace gfx      = aru::graphics;
        namespace render2d = aru::render2d;
        namespace render3d = aru::render3d;

        auto samp_res = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::Repeat,
            .address_v  = gfx::AddressMode::Repeat
        });
        if (!samp_res) {
            return false;
        }
        mats.material_sampler = *samp_res;

        auto f_alb = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileAlbedo(64u, false));
        auto f_nrm = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileNormal(64u, false));
        auto f_mr  = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileMetallicRoughness(64u, false));
        auto p_alb = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileAlbedo(64u, true));
        auto p_nrm = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileNormal(64u, true));
        auto p_mr  = render2d::createTexture2D(device, mats.material_sampler, makeProceduralTileMetallicRoughness(64u, true));
        if (!f_alb || !f_nrm || !f_mr || !p_alb || !p_nrm || !p_mr) {
            destroyArenaMaterials(device, mats);
            return false;
        }
        mats.floor_albedo = *f_alb;
        mats.floor_normal = *f_nrm;
        mats.floor_mr     = *f_mr;
        mats.panel_albedo = *p_alb;
        mats.panel_normal = *p_nrm;
        mats.panel_mr     = *p_mr;

        auto gltf_res = !external_gltf_path.empty()
                            ? render3d::loadGltfFile(external_gltf_path)
                            : render3d::loadGlbMemory(buildShowcaseArtifactGlb());
        if (!gltf_res) {
            aru::base::logError("Sandbox", "Failed to load glTF asset: {}", gltf_res.error().format());
            destroyArenaMaterials(device, mats);
            return false;
        }
        auto gpu_res = render3d::uploadGltfAsset(device, mats.material_sampler, *gltf_res);
        if (!gpu_res) {
            aru::base::logError("Sandbox", "Failed to upload glTF asset: {}", gpu_res.error().format());
            destroyArenaMaterials(device, mats);
            return false;
        }
        mats.artifact_gltf = std::move(*gpu_res);
        return true;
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
        const aru::render2d::Camera2D&          base_camera_2d,
        SceneRenderMode                         render_mode,
        uint32_t&                               out_meshes_rendered,
        uint32_t&                               out_sprites_rendered,
        bool&                                   needsRecreate,
        const aru::render3d::PointLight3D*      point_lights_ptr  = nullptr,
        uint32_t                                point_light_count = 0u,
        bool                                    shadows_enabled   = true,
        uint32_t*                               out_shadow_draws  = nullptr,
        bool                                    textures_enabled  = true,
        std::span<const ArenaExtraDraw>         extra_draws       = {}
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        out_meshes_rendered  = 0u;
        out_sprites_rendered = 0u;
        if (out_shadow_draws != nullptr) {
            *out_shadow_draws = 0u;
        }

        const auto slot = frameState.slot;

        if (frameState.slot_timeline_values[slot] > 0u) {
            const auto waitResult = frameTimeline.wait(frameState.slot_timeline_values[slot]);
            if (!waitResult.has_value()) {
                base::logError("Sandbox", "Runtime timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(*frameState.acquire_semaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Sandbox", "Runtime acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        const auto suboptimal_acquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
        if (!renderFinishedResult.has_value()) {
            base::logError("Sandbox", "Runtime renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const auto& render_finished = renderFinishedResult.value().get();

        if (const auto resetResult = frameState.command_pools[slot]->reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto& cmd = *frameState.command_buffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !barrierResult.has_value()) {
            base::logError("Sandbox", "Runtime color transition Undefined -> ColorAttachment failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto extent              = swapchain.extent();
        const auto allow_3d            = (render_mode != SceneRenderMode::Only2D);
        const auto allow_2d            = (render_mode != SceneRenderMode::Only3D);
        const auto has_visible_meshes  = sceneHasVisibleMeshes(resources, scene);
        const auto has_visible_sprites = sceneHasVisibleSprites(scene);
        const auto run_3d              = allow_3d && has_visible_meshes && static_cast<bool>(resources.renderer3d_owner);
        const auto run_2d              = allow_2d && has_visible_sprites && static_cast<bool>(resources.sprite_batch_owner);

        constexpr auto clear_color = gfx::ClearColor{0.06f, 0.08f, 0.12f, 1.0f};
        auto           color_cleared = false;

        if (run_3d) {
            auto camera = baseCamera;
            if (extent.width > 0u && extent.height > 0u) {
                camera.viewport_size = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
            }

            auto lighting = aru::render3d::SceneLighting3D{};
            for (const auto& light : scene.lights().data()) {
                if (light.enabled) {
                    lighting.light_direction = light.direction;
                    lighting.light_intensity = light.intensity;
                    lighting.sky_color       = light.sky_color;
                    lighting.ground_color    = light.ground_color;
                    break;
                }
            }
            lighting.shadow.enabled = shadows_enabled;
            if (point_lights_ptr != nullptr && point_light_count > 0u) {
                const auto clamped_pl      = std::min(point_light_count, aru::render3d::max_point_lights);
                lighting.point_light_count = clamped_pl;
                for (auto i = uint32_t{0u}; i < clamped_pl; ++i) {
                    lighting.point_lights[i] = point_lights_ptr[i];
                }
            }

            auto& renderer3d = *resources.renderer3d_owner;
            renderer3d.begin(camera, lighting);

            for (const auto entity : scene.entities()) {
                const auto* mesh = scene.meshRenderers().get(entity);
                if (mesh == nullptr || !mesh->visible || mesh->mesh_kind == aru::engine::PrimitiveMeshKind::None) {
                    continue;
                }
                const auto* gpu_mesh = resolveRuntimePrimitiveMesh(resources, mesh->mesh_kind);
                if (gpu_mesh == nullptr || !gpu_mesh->isValid()) {
                    continue;
                }
                auto draw_desc = aru::render3d::MeshDrawDesc{
                    .model_matrix = scene.worldMatrix(entity),
                    .base_color   = mesh->color,
                    .rim_color    = mesh->rim_color,
                    .rim_power    = mesh->rim_power
                };
                if (textures_enabled) {
                    if (const auto* ov = scene.get<ArenaMaterialOverride>(entity)) {
                        draw_desc.albedo_texture_index    = ov->albedo_tex;
                        draw_desc.normal_texture_index    = ov->normal_tex;
                        draw_desc.roughness_texture_index = ov->roughness_tex;
                        draw_desc.roughness               = ov->roughness;
                        draw_desc.metallic                = ov->metallic;
                        draw_desc.normal_strength         = ov->normal_strength;
                        draw_desc.uv_scale                = ov->uv_scale;
                    }
                }
                renderer3d.drawMesh(*gpu_mesh, draw_desc);
            }
            for (const auto& extra : extra_draws) {
                if (extra.mesh != nullptr && extra.mesh->isValid()) {
                    renderer3d.drawMesh(*extra.mesh, extra.draw_desc);
                }
            }

            renderer3d.end();
            out_meshes_rendered = renderer3d.queuedMeshCount();
            if (const auto uploadRes = renderer3d.uploadFrameData(device, slot); !uploadRes.has_value()) {
                base::logError("Sandbox", "Runtime Renderer3D::uploadFrameData failed: {}", uploadRes.error().format());
                return FrameOutcome::Failed;
            }
            if (renderer3d.isShadowMapSupported()) {
                const auto shadow_res = renderer3d.flushShadowMap(device, cmd, slot);
                if (!shadow_res.has_value()) {
                    base::logError("Sandbox", "Runtime Renderer3D::flushShadowMap failed: {}", shadow_res.error().format());
                    return FrameOutcome::Failed;
                }
                if (out_shadow_draws != nullptr) {
                    *out_shadow_draws = shadow_res.value();
                }
            }

            if (const auto depthBarrier = cmd.transitionImage(resources.depth_image, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment); !depthBarrier.has_value()) {
                base::logError("Sandbox", "Runtime depth transition Undefined -> DepthStencilAttachment failed: {}", depthBarrier.error().format());
                return FrameOutcome::Failed;
            }

            const auto color_attachment = gfx::ColorAttachmentDesc{
                .load_op     = gfx::LoadOp::Clear,
                .store_op    = gfx::StoreOp::Store,
                .clear_color = clear_color
            };
            const auto depth_attachment = gfx::DepthAttachmentDesc{
                .load_op     = gfx::LoadOp::Clear,
                .store_op    = gfx::StoreOp::DontCare,
                .clear_value = gfx::ClearDepthStencil{.depth = 1.0f, .stencil = 0u}
            };
            if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, color_attachment, resources.depth_image, depth_attachment); !renderResult.has_value()) {
                base::logError("Sandbox", "Runtime 3D beginSwapchainRendering failed: {}", renderResult.error().format());
                return FrameOutcome::Failed;
            }
            if (const auto flushRes = renderer3d.flushMeshes(device, cmd, slot, extent, false); !flushRes.has_value()) {
                base::logError("Sandbox", "Runtime Renderer3D::flushMeshes failed: {}", flushRes.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            cmd.endRendering();
            color_cleared = true;
        }

        if (run_2d) {
            if (color_cleared) {
                if (const auto pass_barrier = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ColorAttachment); !pass_barrier.has_value()) {
                    base::logError("Sandbox", "Runtime color barrier between 3D and 2D passes failed: {}", pass_barrier.error().format());
                    return FrameOutcome::Failed;
                }
            }

            const auto color_attachment = gfx::ColorAttachmentDesc{
                .load_op     = color_cleared ? gfx::LoadOp::Load : gfx::LoadOp::Clear,
                .store_op    = gfx::StoreOp::Store,
                .clear_color = clear_color
            };
            if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, color_attachment); !renderResult.has_value()) {
                base::logError("Sandbox", "Runtime 2D beginSwapchainRendering failed: {}", renderResult.error().format());
                return FrameOutcome::Failed;
            }

            auto camera_2d = base_camera_2d;
            if (extent.width > 0u && extent.height > 0u) {
                camera_2d.viewport_size = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
            }

            auto& sprite_batch = *resources.sprite_batch_owner;
            sprite_batch.begin(camera_2d);
            for (const auto entity : scene.entities()) {
                const auto* sp = scene.spriteRenderers().get(entity);
                if (sp == nullptr || !sp->visible) {
                    continue;
                }
                const auto  world_pos = scene.worldPosition(entity);
                const auto* tr        = scene.transforms().get(entity);
                const auto  rot_z     = (tr != nullptr) ? tr->rotation_euler.z : 0.0f;
                const auto  tex_idx   = (sp->use_icon_texture && resources.icon_texture.isValid())
                    ? resources.icon_texture.bindless_index
                    : 0u;
                sprite_batch.drawSprite(aru::render2d::SpriteDesc{
                    .position               = {world_pos.x, world_pos.y},
                    .size                   = sp->size,
                    .origin                 = sp->origin,
                    .rotation_radians       = rot_z,
                    .uv_min                 = {0.0f, 0.0f},
                    .uv_max                 = {1.0f, 1.0f},
                    .color                  = sp->color,
                    .bindless_texture_index = tex_idx,
                    .sort_layer             = sp->sort_layer
                });
            }
            sprite_batch.end();
            out_sprites_rendered = sprite_batch.spriteCount();

            if (const auto flush_res = sprite_batch.flush(device, cmd, slot, extent); !flush_res.has_value()) {
                base::logError("Sandbox", "Runtime SpriteBatch::flush failed: {}", flush_res.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            cmd.endRendering();
            color_cleared = true;
        }

        if (!color_cleared) {
            const auto color_attachment = gfx::ColorAttachmentDesc{
                .load_op     = gfx::LoadOp::Clear,
                .store_op    = gfx::StoreOp::Store,
                .clear_color = clear_color
            };
            if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, color_attachment); !renderResult.has_value()) {
                base::logError("Sandbox", "Runtime empty beginSwapchainRendering failed: {}", renderResult.error().format());
                return FrameOutcome::Failed;
            }
            cmd.endRendering();
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !barrierResult.has_value()) {
            base::logError("Sandbox", "Runtime color transition ColorAttachment -> PresentSrc failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "Runtime CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const auto signal_value = frameState.next_timeline_value;

        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = frameState.acquire_semaphores[slot].get(),
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = &render_finished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = &frameTimeline,
                .value     = signal_value,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const auto submit_desc = gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmdBuffers},
            .wait_binary_semaphores     = std::span{waitBinary},
            .signal_binary_semaphores   = std::span{signalBinary},
            .signal_timeline_semaphores = std::span{signalTimeline}
        };

        if (const auto submitResult = graphicsQueue.submit(submit_desc); !submitResult.has_value()) {
            base::logError("Sandbox", "Runtime graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&render_finished};
        const auto present_desc = gfx::QueuePresentDesc{
            .swapchain       = &swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{presentWaits}
        };

        const auto presentResult = presentQueue.present(present_desc);
        if (!presentResult.has_value()) {
            base::logError("Sandbox", "Runtime presentQueue.present failed: {}", presentResult.error().format());
            return FrameOutcome::Failed;
        }

        frameState.slot_timeline_values[slot] = signal_value;
        ++frameState.next_timeline_value;
        frameState.slot = (slot + 1u) % max_frames_in_flight;

        const auto present_status = presentResult.value();
        if (suboptimal_acquire || present_status == gfx::SwapchainStatus::OutOfDate || present_status == gfx::SwapchainStatus::Suboptimal) {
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
        ArenaMaterialSet*                       materials{};
        aru::graphics::SwapchainDesc*           swapchainDesc{};
        aru::render3d::Camera3D                 camera{};
        aru::render2d::Camera2D                 camera_2d{};
        SceneRenderMode                         render_mode{SceneRenderMode::Auto};
        aru::engine::BehaviorInputState         latchedInput{};
        double                                  simElapsed{0.0};
        uint64_t                                totalActionsExecuted{0u};
        uint32_t                                last_meshes_rendered{0u};
        uint32_t                                last_sprites_rendered{0u};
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

        const auto prev_next_timeline = state->frameState->next_timeline_value;
        auto       meshes_rendered    = uint32_t{0u};
        auto       sprites_rendered   = uint32_t{0u};
        const auto outcome            = renderSceneRuntimeFrame(
            *state->device,
            *state->swapchain,
            *state->graphicsQueue,
            *state->presentQueue,
            *state->frameTimeline,
            *state->frameState,
            *state->resources,
            *state->scene,
            state->camera,
            state->camera_2d,
            state->render_mode,
            meshes_rendered,
            sprites_rendered,
            state->needsRecreate
        );
        if (outcome == FrameOutcome::Failed) {
            return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Runtime frame rendering failed.");
        }
        if (state->frameState->next_timeline_value > prev_next_timeline) {
            state->last_meshes_rendered  = meshes_rendered;
            state->last_sprites_rendered = sprites_rendered;
            ++state->framesCompleted;
        }
        return {};
    }

    [[nodiscard]] bool sceneHasActiveTickBehavior(const aru::engine::Scene& scene) noexcept {
        const auto& graph = scene.behaviorGraph();
        for (const auto& node : graph.nodes()) {
            if (!node.enabled || node.kind != aru::engine::BehaviorNodeKind::OnTick) {
                continue;
            }
            for (const auto& edge : graph.edges()) {
                if (edge.from_node_id == node.id) {
                    return true;
                }
            }
        }
        return false;
    }

    [[nodiscard]] int runSceneRuntimeMode(std::string_view scenePath, bool smokeMode, SceneRenderMode render_mode) {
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
                .render_mode   = render_mode,
                .smokeMode     = smokeMode
            };

            for (const auto entity : scene.entities()) {
                const auto* cam = scene.cameras().get(entity);
                if (cam != nullptr && cam->primary) {
                    appState.camera.fov_y_radians = cam->fov_y_radians;
                    appState.camera.near_plane    = cam->near_plane;
                    appState.camera.far_plane     = cam->far_plane;

                    const auto cam_world_pos = scene.worldPosition(entity);
                    const auto offset        = cam_world_pos - appState.camera.target;
                    const auto dist          = aru::math::length(offset);
                    if (std::isfinite(dist) && dist > aru::math::epsilon) {
                        appState.camera.distance      = std::clamp(dist, aru::render3d::Camera3D::min_distance, aru::render3d::Camera3D::max_distance);
                        const auto sin_p              = std::clamp(offset.y / dist, -1.0f, 1.0f);
                        appState.camera.pitch_radians = std::clamp(std::asin(sin_p), -aru::render3d::Camera3D::max_pitch, aru::render3d::Camera3D::max_pitch);
                        const auto horiz_sq           = offset.x * offset.x + offset.z * offset.z;
                        if (horiz_sq > aru::math::epsilon) {
                            appState.camera.yaw_radians = std::atan2(offset.x, offset.z);
                        }
                    }
                    break;
                }
            }

            auto step_app = aru::engine::StepApp{
                aru::engine::AppCallbacks{
                    .on_fixed_tick = onSceneRuntimeFixedTick,
                    .on_update     = onSceneRuntimeUpdate,
                    .on_render     = onSceneRuntimeRender,
                    .user_state    = &appState
                },
                1.0f / 60.0f
            };
            if (const auto initRes = step_app.init(); !initRes.has_value()) {
                base::logError("Sandbox", "Runtime StepApp::init failed: {}", initRes.error().format());
                static_cast<void>(device.waitIdle());
                destroySceneRuntimeResources(device, resources);
                return 1;
            }

            if (smokeMode) {
                auto retries = uint32_t{0u};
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

                    const auto before_frames = appState.framesCompleted;
                    const auto step_res      = step_app.step(1.0f / 60.0f);
                    if (!step_res.has_value()) {
                        base::logError("Sandbox", "Runtime smoke StepApp::step failed: {}", step_res.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (appState.framesCompleted == before_frames) {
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
                auto prev_time = std::chrono::steady_clock::now();
                while (!window.shouldClose()) {
                    context.pollEvents();
                    appState.latchedInput.latchFromInputState(window.input());
                    device.collectDeferredDestructions();

                    const auto now = std::chrono::steady_clock::now();
                    const auto dt  = std::chrono::duration<float>(now - prev_time).count();
                    prev_time      = now;

                    const auto step_res = step_app.step(dt);
                    if (!step_res.has_value()) {
                        base::logError("Sandbox", "Runtime StepApp::step failed: {}", step_res.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (step_res.value() == aru::engine::StepStatus::Exit) {
                        break;
                    }
                }
            }

            step_app.shutdown();

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Runtime device.waitIdle failed on exit: {}", waitResult.error().format());
                exitCode = 1;
            }

            destroySceneRuntimeResources(device, resources);

            const gfx::MemoryStats stats       = device.memoryStats();
            const uint64_t         valErrors   = instance.validationErrorCount();
            const uint64_t         valWarnings = instance.validationWarningCount();

            if (smokeMode) {
                const auto expect_meshes  = (render_mode != SceneRenderMode::Only2D) && sceneHasVisibleMeshes(resources, scene);
                const auto expect_sprites = (render_mode != SceneRenderMode::Only3D) && sceneHasVisibleSprites(scene);
                if (expect_meshes && appState.last_meshes_rendered == 0u) {
                    base::logError("Sandbox", "Runtime smoke expected visible 3D meshes to render, got 0");
                    exitCode = 1;
                }
                if (expect_sprites && appState.last_sprites_rendered == 0u) {
                    base::logError("Sandbox", "Runtime smoke expected visible 2D sprites to render, got 0");
                    exitCode = 1;
                }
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
                        "Scene runtime smoke passed (scene='{}', mode={}, entities={}, behaviorNodes={}, actionsExecuted={}, meshesRendered={}, spritesRendered={}, frames={}, recreates={}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={}, validationErrors={}, validationWarnings={})",
                        sceneName,
                        sceneRenderModeName(render_mode),
                        scene.entityCount(),
                        scene.behaviorGraph().nodeCount(),
                        appState.totalActionsExecuted,
                        appState.last_meshes_rendered,
                        appState.last_sprites_rendered,
                        appState.framesCompleted,
                        appState.recreateCount,
                        device.imageCount(),
                        device.samplerCount(),
                        device.bindlessTextureCount(),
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

    // -------------------------------------------------------------------------
    // Interactive ECS 2.0 + Collision 2D/3D Arena (Default Sandbox Mode)
    // -------------------------------------------------------------------------
    constexpr uint32_t arena_layer_player = 1u << 0u;
    constexpr uint32_t arena_layer_solid  = 1u << 1u;
    constexpr uint32_t arena_layer_orb    = 1u << 2u;
    constexpr uint32_t arena_layer_hazard = 1u << 3u;
    constexpr uint32_t arena_layer_hud2d  = 1u << 4u;

    struct ArenaPlayerComponent {
        float           move_speed{6.5f};
        float           dash_speed{11.5f};
        float           knockback_timer{0.0f};
        aru::math::Vec3 knockback_vel{};
    };

    struct ArenaOrbComponent {
        float    bob_phase{0.0f};
        float    base_y{0.65f};
        uint32_t points{10u};
        uint32_t spawn_slot{0u};
    };

    struct ArenaHazardComponent {
        float orbit_angle{0.0f};
        float orbit_radius{3.4f};
        float angular_speed{1.35f};
        float base_y{0.70f};
    };

    struct ArenaFlashComponent {
        aru::math::Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4 flash_color{1.0f, 0.95f, 0.35f, 1.0f};
        float           timer{0.0f};
        float           duration{0.25f};
    };

    struct ArenaHudButtonComponent {
        aru::math::Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec4 hover_color{1.0f, 1.0f, 1.0f, 1.0f};
        aru::math::Vec2 base_size{48.0f, 48.0f};
        bool            is_reset_button{false};
    };

    inline constexpr auto arena_orb_slots = std::array<aru::math::Vec3, 8>{{
        {-4.2f, 0.65f, -4.0f},
        { 4.1f, 0.65f, -3.8f},
        { 4.3f, 0.65f,  3.7f},
        {-4.1f, 0.65f,  3.9f},
        { 0.0f, 0.65f, -4.2f},
        {-4.4f, 0.65f,  0.2f},
        { 4.4f, 0.65f,  0.1f},
        { 0.1f, 0.65f,  4.4f}
    }};

    struct ArenaAppState {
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
        ArenaMaterialSet*                       materials{};
        aru::graphics::SwapchainDesc*           swapchainDesc{};
        aru::render3d::Camera3D                 camera{};
        aru::render2d::Camera2D                 camera_2d{};
        SceneRenderMode                         render_mode{SceneRenderMode::Auto};
        aru::engine::BehaviorInputState         latchedInput{};
        aru::engine::EntityId                   player_entity{};
        aru::engine::EntityId                   pillar_entity{};
        aru::engine::EntityId                   hazard_light_entity{};
        aru::engine::EntityId                   hud_reset_entity{};
        aru::engine::EntityId                   hud_bar_entity{};
        std::vector<aru::engine::CollisionPair> overlap_pairs{};
        std::vector<aru::engine::EntityId>      hud_hits{};
        double                                  sim_elapsed{0.0};
        uint32_t                                score{0u};
        uint32_t                                hazard_hits{0u};
        uint32_t                                raycast_hits{0u};
        uint32_t                                orb_collections{0u};
        uint32_t                                solid_resolutions{0u};
        uint32_t                                last_meshes_rendered{0u};
        uint32_t                                last_shadow_draws{0u};
        uint32_t                                last_sprites_rendered{0u};
        uint32_t                                frames_completed{0u};
        uint32_t                                recreate_count{0u};
        std::string                             last_picked_name{"None"};
        std::string                             last_title{};
        bool                                    hud_reset_hovered{false};
        bool                                    shadows_enabled{true};
        bool                                    point_lights_enabled{true};
        bool                                    textures_enabled{true};
        bool                                    needs_recreate{false};
        bool                                    smoke_mode{false};
    };

    void triggerFlash(
        aru::engine::Scene&    scene,
        aru::engine::EntityId  entity,
        const aru::math::Vec4& color,
        float                  duration = 0.25f
    ) noexcept {
        if (auto* flash = scene.get<ArenaFlashComponent>(entity)) {
            flash->flash_color = color;
            flash->timer       = duration;
            flash->duration    = (duration > 0.01f) ? duration : 0.25f;
        }
    }

    void updateArenaHudLayout(ArenaAppState& state, aru::graphics::Extent2D extent) noexcept {
        if (state.scene == nullptr || extent.width == 0u || extent.height == 0u) {
            return;
        }
        const auto w      = static_cast<float>(extent.width);
        const auto h      = static_cast<float>(extent.height);
        const auto half_w = w * 0.5f;
        const auto half_h = h * 0.5f;

        state.camera_2d.viewport_size = {w, h};

        if (auto* tr = state.scene->transforms().get(state.hud_reset_entity)) {
            tr->position = {-half_w + 42.0f, half_h - 42.0f, 0.0f};
        }
        if (auto* sp = state.scene->spriteRenderers().get(state.hud_bar_entity)) {
            const auto bar_width = 48.0f + static_cast<float>(std::min(state.score, 200u)) * 1.3f;
            sp->size             = {bar_width, 22.0f};
            if (auto* col = state.scene->get<aru::engine::ColliderComponent>(state.hud_bar_entity)) {
                col->half_extents = {bar_width * 0.5f, 11.0f, 0.0f};
            }
            if (auto* tr = state.scene->transforms().get(state.hud_bar_entity)) {
                tr->position = {-half_w + 80.0f + bar_width * 0.5f, half_h - 42.0f, 0.0f};
            }
            if (auto* btn = state.scene->get<ArenaHudButtonComponent>(state.hud_bar_entity)) {
                btn->base_size = sp->size;
            }
        }
    }

    void updateArenaWindowTitle(ArenaAppState& state) {
        if (state.window == nullptr || state.smoke_mode) {
            return;
        }
        auto title = std::string{"Arunimesta Phase 8B Arena | Score: "} + std::to_string(state.score) +
                     " | Hits: " + std::to_string(state.hazard_hits) +
                     " | Pick: " + state.last_picked_name +
                     " | [B]Shadow:" + (state.shadows_enabled ? "On" : "Off") +
                     " [L]Lights:" + (state.point_lights_enabled ? "On" : "Off") +
                     " [T]Tex:" + (state.textures_enabled ? "On" : "Off") +
                     (state.hud_reset_hovered ? " | [Click Badge=Reset]" : " | WASD+Space LMB:Pick RMB:Orbit R:Reset");
        if (title != state.last_title) {
            state.last_title = title;
            static_cast<void>(state.window->setTitle(title));
        }
    }

    void seedEcsCollisionArena(ArenaAppState& state) {
        auto& scene = *state.scene;
        scene.clear();

        // Sun light & camera.
        const auto sun = scene.createEntity("SunLight");
        static_cast<void>(scene.addLight(sun, aru::engine::LightComponent{
            .direction    = {-0.45f, -0.82f, -0.35f},
            .intensity    = 1.25f,
            .sky_color    = {0.36f, 0.46f, 0.68f, 1.0f},
            .ground_color = {0.10f, 0.11f, 0.16f, 1.0f},
            .enabled      = true
        }));

        const auto cam = scene.createEntity("MainCamera");
        scene.transforms().get(cam)->position = {0.0f, 7.6f, 10.6f};
        static_cast<void>(scene.addCamera(cam, aru::engine::CameraComponent{
            .fov_y_radians = 0.78539816f,
            .near_plane    = 0.1f,
            .far_plane     = 200.0f,
            .primary       = true
        }));

        // Visual floor plane (textured Stone Tile Albedo + Normal + Roughness/Metallic).
        const auto floor = scene.createEntity("ArenaFloor");
        scene.transforms().get(floor)->position = {0.0f, 0.0f, 0.0f};
        scene.transforms().get(floor)->scale    = {13.0f, 1.0f, 13.0f};
        static_cast<void>(scene.addMeshRenderer(floor, aru::engine::MeshRendererComponent{
            .mesh_kind = aru::engine::PrimitiveMeshKind::Plane,
            .color     = {0.72f, 0.78f, 0.90f, 1.0f},
            .rim_color = {0.24f, 0.30f, 0.42f, 0.25f},
            .rim_power = 2.0f,
            .visible   = true
        }));
        if (state.materials != nullptr && state.materials->floor_albedo.isValid()) {
            static_cast<void>(scene.emplace<ArenaMaterialOverride>(floor, ArenaMaterialOverride{
                .albedo_tex      = state.materials->floor_albedo.bindless_index,
                .normal_tex      = state.materials->floor_normal.bindless_index,
                .roughness_tex   = state.materials->floor_mr.bindless_index,
                .roughness       = 0.85f,
                .metallic        = 0.15f,
                .normal_strength = 1.25f,
                .uv_scale        = 4.0f
            }));
        }

        // Helper to spawn solid AABB3D walls & pillars (with tech panel PBR textures).
        const auto spawn_solid_box = [&](std::string_view name, const aru::math::Vec3& pos, const aru::math::Vec3& scale, const aru::math::Vec4& color) {
            const auto e = scene.createEntity(name);
            scene.transforms().get(e)->position = pos;
            scene.transforms().get(e)->scale    = scale;
            static_cast<void>(scene.addMeshRenderer(e, aru::engine::MeshRendererComponent{
                .mesh_kind = aru::engine::PrimitiveMeshKind::Cube,
                .color     = color,
                .rim_color = {0.42f, 0.62f, 0.88f, 0.35f},
                .rim_power = 3.0f,
                .visible   = true
            }));
            static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(e, aru::engine::ColliderComponent{
                .shape        = aru::engine::ColliderShape::Aabb3D,
                .half_extents = {0.5f, 0.5f, 0.5f},
                .layer_mask   = arena_layer_solid,
                .collide_mask = arena_layer_player,
                .is_trigger   = false,
                .enabled      = true
            }));
            static_cast<void>(scene.emplace<ArenaFlashComponent>(e, ArenaFlashComponent{
                .base_color  = color,
                .flash_color = {1.0f, 0.96f, 0.45f, 1.0f}
            }));
            if (state.materials != nullptr && state.materials->panel_albedo.isValid()) {
                static_cast<void>(scene.emplace<ArenaMaterialOverride>(e, ArenaMaterialOverride{
                    .albedo_tex      = state.materials->panel_albedo.bindless_index,
                    .normal_tex      = state.materials->panel_normal.bindless_index,
                    .roughness_tex   = state.materials->panel_mr.bindless_index,
                    .roughness       = 0.72f,
                    .metallic        = 0.65f,
                    .normal_strength = 1.15f,
                    .uv_scale        = 1.0f
                }));
            }
            return e;
        };

        const auto wall_color   = aru::math::Vec4{0.25f, 0.30f, 0.40f, 1.0f};
        const auto pillar_color = aru::math::Vec4{0.34f, 0.42f, 0.54f, 1.0f};
        static_cast<void>(spawn_solid_box("WallNorth", { 0.0f, 0.55f, -6.2f}, {13.0f, 1.1f,  0.6f}, wall_color));
        static_cast<void>(spawn_solid_box("WallSouth", { 0.0f, 0.55f,  6.2f}, {13.0f, 1.1f,  0.6f}, wall_color));
        static_cast<void>(spawn_solid_box("WallWest",  {-6.2f, 0.55f,  0.0f}, { 0.6f, 1.1f, 12.0f}, wall_color));
        static_cast<void>(spawn_solid_box("WallEast",  { 6.2f, 0.55f,  0.0f}, { 0.6f, 1.1f, 12.0f}, wall_color));

        state.pillar_entity = spawn_solid_box("PillarA", {-2.5f, 0.75f, -1.8f}, {1.3f, 1.5f, 1.3f}, pillar_color);
        static_cast<void>(spawn_solid_box("PillarB", { 2.6f, 0.75f, -1.2f}, {1.2f, 1.5f, 1.2f}, pillar_color));
        static_cast<void>(spawn_solid_box("PillarC", { 0.2f, 0.75f,  2.4f}, {1.8f, 1.5f, 1.0f}, pillar_color));

        // Player entity (solid AABB3D + custom ArenaPlayerComponent).
        const auto player_color = aru::math::Vec4{0.18f, 0.85f, 1.0f, 1.0f};
        state.player_entity     = scene.createEntity("Player");
        scene.transforms().get(state.player_entity)->position = {0.0f, 0.50f, 0.0f};
        scene.transforms().get(state.player_entity)->scale    = {0.9f, 0.9f, 0.9f};
        static_cast<void>(scene.addMeshRenderer(state.player_entity, aru::engine::MeshRendererComponent{
            .mesh_kind = aru::engine::PrimitiveMeshKind::Cube,
            .color     = player_color,
            .rim_color = {0.65f, 0.98f, 1.0f, 0.65f},
            .rim_power = 2.4f,
            .visible   = true
        }));
        static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(state.player_entity, aru::engine::ColliderComponent{
            .shape        = aru::engine::ColliderShape::Aabb3D,
            .half_extents = {0.5f, 0.5f, 0.5f},
            .layer_mask   = arena_layer_player,
            .collide_mask = arena_layer_solid | arena_layer_orb | arena_layer_hazard,
            .is_trigger   = false,
            .enabled      = true
        }));
        static_cast<void>(scene.emplace<ArenaPlayerComponent>(state.player_entity, ArenaPlayerComponent{}));
        static_cast<void>(scene.emplace<ArenaFlashComponent>(state.player_entity, ArenaFlashComponent{
            .base_color  = player_color,
            .flash_color = {0.35f, 1.0f, 0.45f, 1.0f}
        }));

        // 5 collectible Sphere3D trigger orbs.
        const auto orb_color = aru::math::Vec4{1.0f, 0.82f, 0.18f, 1.0f};
        for (auto i = uint32_t{0u}; i < 5u; ++i) {
            const auto orb = scene.createEntity(std::string{"Orb"} + std::to_string(i + 1u));
            scene.transforms().get(orb)->position = arena_orb_slots[i];
            scene.transforms().get(orb)->scale    = {0.65f, 0.65f, 0.65f};
            static_cast<void>(scene.addMeshRenderer(orb, aru::engine::MeshRendererComponent{
                .mesh_kind = aru::engine::PrimitiveMeshKind::Sphere,
                .color     = orb_color,
                .rim_color = {1.0f, 0.96f, 0.55f, 0.65f},
                .rim_power = 2.2f,
                .visible   = true
            }));
            static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(orb, aru::engine::ColliderComponent{
                .shape        = aru::engine::ColliderShape::Sphere3D,
                .radius       = 0.5f,
                .layer_mask   = arena_layer_orb,
                .collide_mask = arena_layer_player,
                .is_trigger   = true,
                .enabled      = true
            }));
            static_cast<void>(scene.emplace<ArenaOrbComponent>(orb, ArenaOrbComponent{
                .bob_phase  = static_cast<float>(i) * 1.1f,
                .base_y     = 0.65f,
                .points     = 10u,
                .spawn_slot = i
            }));
            static_cast<void>(scene.emplace<ArenaFlashComponent>(orb, ArenaFlashComponent{
                .base_color  = orb_color,
                .flash_color = {1.0f, 1.0f, 0.85f, 1.0f}
            }));
        }

        // 2 patrolling Pyramid hazards (Sphere3D triggers).
        const auto hazard_color = aru::math::Vec4{0.95f, 0.22f, 0.28f, 1.0f};
        for (auto i = uint32_t{0u}; i < 2u; ++i) {
            const auto angle = static_cast<float>(i) * 3.14159265f;
            const auto rad   = (i == 0u) ? 3.4f : 4.2f;
            const auto speed = (i == 0u) ? 1.25f : -0.95f;
            const auto haz   = scene.createEntity(std::string{"Hazard"} + std::to_string(i + 1u));
            scene.transforms().get(haz)->position = {std::cos(angle) * rad, 0.70f, std::sin(angle) * rad};
            scene.transforms().get(haz)->scale    = {0.85f, 1.10f, 0.85f};
            static_cast<void>(scene.addMeshRenderer(haz, aru::engine::MeshRendererComponent{
                .mesh_kind = aru::engine::PrimitiveMeshKind::Pyramid,
                .color     = hazard_color,
                .rim_color = {1.0f, 0.45f, 0.45f, 0.65f},
                .rim_power = 2.0f,
                .visible   = true
            }));
            static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(haz, aru::engine::ColliderComponent{
                .shape        = aru::engine::ColliderShape::Sphere3D,
                .radius       = 0.52f,
                .layer_mask   = arena_layer_hazard,
                .collide_mask = arena_layer_player,
                .is_trigger   = true,
                .enabled      = true
            }));
            static_cast<void>(scene.emplace<ArenaHazardComponent>(haz, ArenaHazardComponent{
                .orbit_angle   = angle,
                .orbit_radius  = rad,
                .angular_speed = speed,
                .base_y        = 0.70f
            }));
            static_cast<void>(scene.emplace<ArenaFlashComponent>(haz, ArenaFlashComponent{
                .base_color  = hazard_color,
                .flash_color = {1.0f, 0.88f, 0.35f, 1.0f}
            }));
            if (i == 0u) {
                state.hazard_light_entity = haz;
            }
        }

        // 2D Interactive HUD Reset Badge (Circle2D collider -> overlapPoint2D).
        state.hud_reset_entity = scene.createEntity("HudResetBadge");
        static_cast<void>(scene.addSpriteRenderer(state.hud_reset_entity, aru::engine::SpriteRendererComponent{
            .size             = {52.0f, 52.0f},
            .origin           = {0.5f, 0.5f},
            .color            = {0.85f, 0.92f, 1.0f, 0.95f},
            .sort_layer       = 10.0f,
            .use_icon_texture = true,
            .visible          = true
        }));
        static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(state.hud_reset_entity, aru::engine::ColliderComponent{
            .shape        = aru::engine::ColliderShape::Circle2D,
            .radius       = 26.0f,
            .layer_mask   = arena_layer_hud2d,
            .collide_mask = 0u,
            .is_trigger   = true,
            .enabled      = true
        }));
        static_cast<void>(scene.emplace<ArenaHudButtonComponent>(state.hud_reset_entity, ArenaHudButtonComponent{
            .base_color      = {0.85f, 0.92f, 1.0f, 0.95f},
            .hover_color     = {1.0f, 0.85f, 0.35f, 1.0f},
            .base_size       = {52.0f, 52.0f},
            .is_reset_button = true
        }));

        // 2D Interactive Score Bar (Aabb2D collider -> overlapPoint2D).
        state.hud_bar_entity = scene.createEntity("HudScoreBar");
        static_cast<void>(scene.addSpriteRenderer(state.hud_bar_entity, aru::engine::SpriteRendererComponent{
            .size             = {48.0f, 22.0f},
            .origin           = {0.5f, 0.5f},
            .color            = {0.20f, 0.82f, 0.62f, 0.90f},
            .sort_layer       = 9.0f,
            .use_icon_texture = false,
            .visible          = true
        }));
        static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(state.hud_bar_entity, aru::engine::ColliderComponent{
            .shape        = aru::engine::ColliderShape::Aabb2D,
            .half_extents = {24.0f, 11.0f, 0.0f},
            .layer_mask   = arena_layer_hud2d,
            .collide_mask = 0u,
            .is_trigger   = true,
            .enabled      = true
        }));
        static_cast<void>(scene.emplace<ArenaHudButtonComponent>(state.hud_bar_entity, ArenaHudButtonComponent{
            .base_color      = {0.20f, 0.82f, 0.62f, 0.90f},
            .hover_color     = {0.42f, 1.0f, 0.78f, 1.0f},
            .base_size       = {48.0f, 22.0f},
            .is_reset_button = false
        }));

        state.score             = 0u;
        state.hazard_hits       = 0u;
        state.last_picked_name  = "None";
        state.hud_reset_hovered = false;
        state.sim_elapsed       = 0.0;
        if (state.swapchain != nullptr) {
            updateArenaHudLayout(state, state.swapchain->extent());
        }
        updateArenaWindowTitle(state);
    }

    [[nodiscard]] aru::engine::StepStatus onArenaFixedTick(void* userState, float fixed_dt) {
        auto* state = static_cast<ArenaAppState*>(userState);
        if (state == nullptr || state->scene == nullptr) {
            return aru::engine::StepStatus::Exit;
        }
        auto& scene = *state->scene;
        state->sim_elapsed += static_cast<double>(fixed_dt);
        const auto elapsed = static_cast<float>(state->sim_elapsed);

        // 1. Player movement via ECS 2.0 forEach (camera-relative XZ plane).
        auto move_x = 0.0f;
        auto move_z = 0.0f;
        if (state->latchedInput.isKeyDown(aru::windowing::KeyCode::A) || state->latchedInput.isKeyDown(aru::windowing::KeyCode::Left)) {
            move_x -= 1.0f;
        }
        if (state->latchedInput.isKeyDown(aru::windowing::KeyCode::D) || state->latchedInput.isKeyDown(aru::windowing::KeyCode::Right)) {
            move_x += 1.0f;
        }
        if (state->latchedInput.isKeyDown(aru::windowing::KeyCode::W) || state->latchedInput.isKeyDown(aru::windowing::KeyCode::Up)) {
            move_z += 1.0f;
        }
        if (state->latchedInput.isKeyDown(aru::windowing::KeyCode::S) || state->latchedInput.isKeyDown(aru::windowing::KeyCode::Down)) {
            move_z -= 1.0f;
        }
        const auto dash = state->latchedInput.isKeyDown(aru::windowing::KeyCode::Space);

        const auto cam_fwd    = state->camera.forward();
        const auto cam_right  = state->camera.right();
        const auto flat_fwd   = aru::math::normalize(aru::math::Vec3{cam_fwd.x, 0.0f, cam_fwd.z});
        const auto flat_right = aru::math::normalize(aru::math::Vec3{cam_right.x, 0.0f, cam_right.z});
        const auto wish_raw   = flat_right * move_x + flat_fwd * move_z;
        const auto wish_dir   = (aru::math::lengthSquared(wish_raw) > 1.0e-5f) ? aru::math::normalize(wish_raw) : aru::math::Vec3{};

        scene.forEach<aru::engine::TransformComponent, ArenaPlayerComponent>(
            [&](aru::engine::EntityId, aru::engine::TransformComponent& tr, ArenaPlayerComponent& player) {
                const auto speed = dash ? player.dash_speed : player.move_speed;
                tr.position += wish_dir * (speed * fixed_dt);
                if (player.knockback_timer > 0.0f) {
                    tr.position += player.knockback_vel * fixed_dt;
                    player.knockback_timer = std::max(0.0f, player.knockback_timer - fixed_dt);
                    player.knockback_vel *= 0.88f;
                }
                tr.position.y = 0.50f;
            }
        );

        // 2. Orbiting hazards & bobbing orbs via ECS 2.0 forEach.
        scene.forEach<aru::engine::TransformComponent, ArenaHazardComponent>(
            [&](aru::engine::EntityId, aru::engine::TransformComponent& tr, ArenaHazardComponent& haz) {
                haz.orbit_angle += haz.angular_speed * fixed_dt;
                tr.position = {
                    std::cos(haz.orbit_angle) * haz.orbit_radius,
                    haz.base_y,
                    std::sin(haz.orbit_angle) * haz.orbit_radius
                };
                tr.rotation_euler.y += fixed_dt * 2.2f;
            }
        );
        scene.forEach<aru::engine::TransformComponent, ArenaOrbComponent>(
            [&](aru::engine::EntityId, aru::engine::TransformComponent& tr, ArenaOrbComponent& orb) {
                tr.position.y = orb.base_y + 0.14f * std::sin(elapsed * 3.0f + orb.bob_phase);
            }
        );

        // 3. Collect & resolve all active 3D collisions & triggers.
        static_cast<void>(aru::engine::collectOverlaps(scene, state->overlap_pairs));
        auto* player_tr   = scene.transforms().get(state->player_entity);
        auto* player_comp = scene.get<ArenaPlayerComponent>(state->player_entity);
        auto  hud_dirty   = false;
        if (player_tr != nullptr && player_comp != nullptr) {
            for (const auto& pair : state->overlap_pairs) {
                const auto a_is_player = (pair.entity_a == state->player_entity);
                const auto b_is_player = (pair.entity_b == state->player_entity);
                if (!a_is_player && !b_is_player) {
                    continue;
                }
                const auto other         = a_is_player ? pair.entity_b : pair.entity_a;
                const auto away_from_oth = a_is_player ? -pair.normal : pair.normal;

                if (!pair.is_trigger) {
                    // Solid wall/pillar push-out via MTV.
                    player_tr->position.x += away_from_oth.x * pair.penetration;
                    player_tr->position.z += away_from_oth.z * pair.penetration;
                    player_tr->position.y  = 0.50f;
                    ++state->solid_resolutions;
                }
                else if (auto* orb = scene.get<ArenaOrbComponent>(other)) {
                    state->score += orb->points;
                    ++state->orb_collections;
                    // Relocate orb to the next slot farthest from the player.
                    orb->spawn_slot = (orb->spawn_slot + 3u) % static_cast<uint32_t>(arena_orb_slots.size());
                    if (auto* orb_tr = scene.transforms().get(other)) {
                        const auto next_slot = arena_orb_slots[orb->spawn_slot];
                        orb_tr->position     = {next_slot.x, orb->base_y, next_slot.z};
                    }
                    triggerFlash(scene, state->player_entity, {0.30f, 1.0f, 0.45f, 1.0f}, 0.25f);
                    hud_dirty = true;
                }
                else if (scene.has<ArenaHazardComponent>(other) && player_comp->knockback_timer <= 0.0f) {
                    ++state->hazard_hits;
                    const auto push_dir          = aru::math::normalize(aru::math::Vec3{away_from_oth.x, 0.0f, away_from_oth.z});
                    player_comp->knockback_vel   = (aru::math::lengthSquared(push_dir) > 1.0e-5f ? push_dir : aru::math::Vec3{1.0f, 0.0f, 0.0f}) * 9.0f;
                    player_comp->knockback_timer = 0.45f;
                    triggerFlash(scene, state->player_entity, {1.0f, 0.25f, 0.25f, 1.0f}, 0.35f);
                    triggerFlash(scene, other, {1.0f, 0.90f, 0.35f, 1.0f}, 0.25f);
                    hud_dirty = true;
                }
            }
        }

        // 4. Decay highlight flash timers via ECS 2.0 forEach.
        scene.forEach<aru::engine::MeshRendererComponent, ArenaFlashComponent>(
            [&](aru::engine::EntityId, aru::engine::MeshRendererComponent& mesh, ArenaFlashComponent& flash) {
                if (flash.timer > 0.0f) {
                    flash.timer = std::max(0.0f, flash.timer - fixed_dt);
                    const auto t = flash.timer / std::max(flash.duration, 0.01f);
                    mesh.color   = flash.base_color * (1.0f - t) + flash.flash_color * t;
                }
                else {
                    mesh.color = flash.base_color;
                }
            }
        );

        state->latchedInput.clearPressed();
        if (hud_dirty) {
            if (state->swapchain != nullptr) {
                updateArenaHudLayout(*state, state->swapchain->extent());
            }
            updateArenaWindowTitle(*state);
        }
        return aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::engine::StepStatus onArenaUpdate(void* userState, const aru::engine::FrameContext&) {
        auto* state = static_cast<ArenaAppState*>(userState);
        if (state == nullptr || state->window == nullptr || state->scene == nullptr) {
            return aru::engine::StepStatus::Exit;
        }
        if (state->smoke_mode) {
            return aru::engine::StepStatus::Continue;
        }

        const auto& input = state->window->input();
        if (input.isKeyPressed(aru::windowing::KeyCode::Escape)) {
            state->window->requestClose();
            return aru::engine::StepStatus::Exit;
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::R)) {
            seedEcsCollisionArena(*state);
            return aru::engine::StepStatus::Continue;
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::B)) {
            state->shadows_enabled = !state->shadows_enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::L)) {
            state->point_lights_enabled = !state->point_lights_enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::T)) {
            state->textures_enabled = !state->textures_enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
            state->camera.orbit(-static_cast<float>(input.mouseDeltaX()) * 0.006f, static_cast<float>(input.mouseDeltaY()) * 0.006f);
        }
        if (input.scrollDeltaY() != 0.0f) {
            state->camera.zoom(std::pow(0.90f, input.scrollDeltaY()));
        }

        const auto extent = state->swapchain->extent();
        if (extent.width > 0u && extent.height > 0u) {
            state->camera.viewport_size = {static_cast<float>(extent.width), static_cast<float>(extent.height)};
            updateArenaHudLayout(*state, extent);
        }

        // 2D overlapPoint2D hover & click on HUD sprites.
        const auto mouse_px  = aru::math::Vec2{static_cast<float>(input.mouseX()), static_cast<float>(input.mouseY())};
        const auto world_2d  = state->camera_2d.screenToWorld(mouse_px);
        const auto hit_count = aru::engine::overlapPoint2D(*state->scene, world_2d, state->hud_hits, arena_layer_hud2d, true);

        auto consumed_click = false;
        auto reset_hovered  = false;
        state->scene->forEach<aru::engine::SpriteRendererComponent, ArenaHudButtonComponent>(
            [&](aru::engine::EntityId entity, aru::engine::SpriteRendererComponent& sp, ArenaHudButtonComponent& btn) {
                const auto hovered = (hit_count > 0u) && (std::find(state->hud_hits.begin(), state->hud_hits.end(), entity) != state->hud_hits.end());
                sp.color           = hovered ? btn.hover_color : btn.base_color;
                sp.size            = hovered ? btn.base_size * 1.12f : btn.base_size;
                if (btn.is_reset_button && hovered) {
                    reset_hovered = true;
                    if (input.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
                        consumed_click = true;
                    }
                }
            }
        );

        if (consumed_click) {
            seedEcsCollisionArena(*state);
            return aru::engine::StepStatus::Continue;
        }
        if (reset_hovered != state->hud_reset_hovered) {
            state->hud_reset_hovered = reset_hovered;
            updateArenaWindowTitle(*state);
        }

        // 3D raycast pick on left mouse click.
        if (input.isMouseButtonPressed(aru::windowing::MouseButton::Left)) {
            const auto ray = state->camera.screenPointToRay(mouse_px);
            const auto hit = aru::engine::raycast3D(*state->scene, ray.origin, ray.direction, 200.0f);
            if (hit.has_value()) {
                const auto* name_comp  = state->scene->names().get(hit->entity);
                state->last_picked_name = (name_comp != nullptr) ? name_comp->name : std::string{"Entity"};
                ++state->raycast_hits;
                triggerFlash(*state->scene, hit->entity, {1.0f, 0.96f, 0.35f, 1.0f}, 0.35f);
                aru::base::logInfo("Sandbox", "Raycast3D hit '{}' (distance={:.2f}, trigger={})", state->last_picked_name, hit->distance, hit->is_trigger);
                updateArenaWindowTitle(*state);
            }
            else if (state->last_picked_name != "None") {
                state->last_picked_name = "None";
                updateArenaWindowTitle(*state);
            }
        }

        return state->window->shouldClose() ? aru::engine::StepStatus::Exit : aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::base::Result<void> onArenaRender(void* userState, const aru::engine::FrameContext&) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        auto* state = static_cast<ArenaAppState*>(userState);
        if (state == nullptr) {
            return base::makeUnexpected(base::ErrorCode::InvalidState, "Arena app state is null.");
        }

        if (!state->smoke_mode) {
            if (state->window->shouldClose()) {
                return {};
            }
            const auto win_ext = state->window->extent();
            if (state->window->isMinimized() || win_ext.width == 0u || win_ext.height == 0u) {
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
                return {};
            }
            const auto swap_ext = state->swapchain->extent();
            if (state->needs_recreate || win_ext.width != swap_ext.width || win_ext.height != swap_ext.height) {
                state->swapchainDesc->desired_extent = gfx::Extent2D{.width = win_ext.width, .height = win_ext.height};
                const auto rec_res                   = state->swapchain->recreate(*state->swapchainDesc);
                if (!rec_res.has_value()) {
                    if (rec_res.error().code == base::ErrorCode::InvalidArgument) {
                        state->needs_recreate = true;
                        std::this_thread::sleep_for(std::chrono::milliseconds(16));
                        return {};
                    }
                    return std::unexpected(rec_res.error());
                }
                if (!ensureSceneDepthImage(*state->device, state->swapchain->extent(), *state->resources) ||
                    !ensureSceneRendererFormat(*state->device, state->swapchain->format(), *state->resources)) {
                    return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Failed to rebuild arena resources after swapchain recreate.");
                }
                ++state->recreate_count;
                state->needs_recreate = false;
                updateArenaHudLayout(*state, state->swapchain->extent());
            }
        }
        else if (state->needs_recreate) {
            state->swapchainDesc->desired_extent = gfx::Extent2D{.width = state->window->extent().width, .height = state->window->extent().height};
            if (const auto rec_res = state->swapchain->recreate(*state->swapchainDesc); !rec_res.has_value()) {
                return std::unexpected(rec_res.error());
            }
            if (!ensureSceneDepthImage(*state->device, state->swapchain->extent(), *state->resources) ||
                !ensureSceneRendererFormat(*state->device, state->swapchain->format(), *state->resources)) {
                return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Failed to rebuild arena resources in smoke mode.");
            }
            ++state->recreate_count;
            state->needs_recreate = false;
            updateArenaHudLayout(*state, state->swapchain->extent());
        }

        auto arena_point_lights = std::array<aru::render3d::PointLight3D, aru::render3d::max_point_lights>{};
        auto arena_pl_count     = uint32_t{0u};
        if (state->point_lights_enabled && state->scene != nullptr) {
            if (const auto* ptr = state->scene->transforms().get(state->player_entity)) {
                arena_point_lights[arena_pl_count++] = aru::render3d::PointLight3D{
                    .position  = {ptr->position.x, ptr->position.y + 1.35f, ptr->position.z},
                    .radius    = 7.5f,
                    .color     = {0.25f, 0.88f, 1.0f},
                    .intensity = 3.2f
                };
            }
            if (const auto* htr = state->scene->transforms().get(state->hazard_light_entity)) {
                arena_point_lights[arena_pl_count++] = aru::render3d::PointLight3D{
                    .position  = {htr->position.x, htr->position.y + 1.35f, htr->position.z},
                    .radius    = 7.0f,
                    .color     = {1.0f, 0.36f, 0.24f},
                    .intensity = 3.0f
                };
            }
        }

        auto extra_draws = std::vector<ArenaExtraDraw>{};
        if (state->materials != nullptr && state->materials->artifact_gltf.isValid()) {
            const auto t         = static_cast<float>(state->sim_elapsed);
            const auto root_xform = aru::math::Mat4::translate({0.0f, 0.25f * std::sin(t * 2.0f), -3.5f}) *
                                    aru::math::Mat4::rotateY(t * 0.85f);
            for (const auto& prim : state->materials->artifact_gltf.primitives) {
                auto desc         = aru::render3d::MeshDrawDesc{};
                desc.model_matrix = root_xform * prim.node_matrix;
                if (prim.material_index < state->materials->artifact_gltf.materials.size()) {
                    const auto& mat = state->materials->artifact_gltf.materials[prim.material_index];
                    desc.base_color = mat.base_color_factor;
                    desc.roughness  = mat.roughness_factor;
                    desc.metallic   = mat.metallic_factor;
                    desc.normal_strength = mat.normal_scale;
                    if (state->textures_enabled) {
                        if (mat.albedo_image_index < state->materials->artifact_gltf.textures.size() &&
                            state->materials->artifact_gltf.textures[mat.albedo_image_index].isValid()) {
                            desc.albedo_texture_index = state->materials->artifact_gltf.textures[mat.albedo_image_index].bindless_index;
                        }
                        if (mat.normal_image_index < state->materials->artifact_gltf.textures.size() &&
                            state->materials->artifact_gltf.textures[mat.normal_image_index].isValid()) {
                            desc.normal_texture_index = state->materials->artifact_gltf.textures[mat.normal_image_index].bindless_index;
                        }
                        if (mat.roughness_image_index < state->materials->artifact_gltf.textures.size() &&
                            state->materials->artifact_gltf.textures[mat.roughness_image_index].isValid()) {
                            desc.roughness_texture_index = state->materials->artifact_gltf.textures[mat.roughness_image_index].bindless_index;
                        }
                    }
                    desc.rim_color  = {0.75f, 0.96f, 1.0f, 0.70f};
                    desc.rim_power  = 2.0f;
                }
                extra_draws.push_back(ArenaExtraDraw{.mesh = &prim.mesh, .draw_desc = desc});
            }
        }

        const auto prev_next_timeline = state->frameState->next_timeline_value;
        auto       meshes_rendered    = uint32_t{0u};
        auto       shadow_draws       = uint32_t{0u};
        auto       sprites_rendered   = uint32_t{0u};
        const auto outcome            = renderSceneRuntimeFrame(
            *state->device,
            *state->swapchain,
            *state->graphicsQueue,
            *state->presentQueue,
            *state->frameTimeline,
            *state->frameState,
            *state->resources,
            *state->scene,
            state->camera,
            state->camera_2d,
            state->render_mode,
            meshes_rendered,
            sprites_rendered,
            state->needs_recreate,
            arena_point_lights.data(),
            arena_pl_count,
            state->shadows_enabled,
            &shadow_draws,
            state->textures_enabled,
            extra_draws
        );
        if (outcome == FrameOutcome::Failed) {
            return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Arena frame rendering failed.");
        }
        if (state->frameState->next_timeline_value > prev_next_timeline) {
            state->last_meshes_rendered  = meshes_rendered;
            state->last_shadow_draws     = shadow_draws;
            state->last_sprites_rendered = sprites_rendered;
            ++state->frames_completed;
        }
        return {};
    }

    [[nodiscard]] int runEcsArenaMode(bool smoke_mode, SceneRenderMode render_mode, std::string_view gltf_path = {}) {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto context_res = win::createContext();
        if (!context_res.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", context_res.error().format());
            return 1;
        }
        auto  context_owner = std::move(context_res.value());
        auto& context       = *context_owner;

        const base::Flags<win::WindowFlag> window_flags = smoke_mode
            ? base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
            : (win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi})));
        auto window_res = context.createWindow(win::WindowDesc{
            .title  = "Arunimesta ECS 2.0 + Collision Arena",
            .extent = smoke_mode ? win::WindowExtent{.width = 640u, .height = 360u} : win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = window_flags
        });
        if (!window_res.has_value()) {
            base::logError("Sandbox", "Failed to create arena window: {}", window_res.error().format());
            return 1;
        }
        auto  window_owner = std::move(window_res.value());
        auto& window       = *window_owner;

        auto exit_code = 0;

        {
            auto instance_res = gfx::createInstance(gfx::InstanceDesc{
                .application_name = smoke_mode ? "Arunimesta ECS Arena Smoke" : "Arunimesta ECS Arena"
            });
            if (!instance_res.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instance_res.error().format());
                return 1;
            }
            auto  instance_owner = std::move(instance_res.value());
            auto& instance       = *instance_owner;

            auto surface_res = instance.createSurface(window.nativeSurfaceHandle());
            if (!surface_res.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surface_res.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surface_res.value());
            auto& surface       = *surface_owner;

            auto adapter_res = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapter_res.has_value()) {
                base::logError("Sandbox", "Failed to select adapter: {}", adapter_res.error().format());
                return 1;
            }
            auto device_res = instance.createDevice(gfx::DeviceDesc{.adapter_index = adapter_res.value().get().info().adapter_index}, &surface);
            if (!device_res.has_value()) {
                base::logError("Sandbox", "Failed to create device: {}", device_res.error().format());
                return 1;
            }
            auto  device_owner = std::move(device_res.value());
            auto& device       = *device_owner;

            auto gfx_q_res  = device.graphicsQueue();
            auto pres_q_res = device.presentQueue();
            if (!gfx_q_res.has_value() || !pres_q_res.has_value()) {
                base::logError("Sandbox", "Failed to acquire queues for arena mode");
                return 1;
            }
            const auto& graphics_queue = gfx_q_res.value().get();
            const auto& present_queue  = pres_q_res.value().get();

            auto swapchain_desc = gfx::SwapchainDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchain_res = device.createSwapchain(surface, swapchain_desc);
            if (!swapchain_res.has_value()) {
                base::logError("Sandbox", "Failed to create swapchain: {}", swapchain_res.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapchain_res.value());
            auto& swapchain       = *swapchain_owner;

            auto timeline_res = device.createTimelineSemaphore(0u);
            if (!timeline_res.has_value()) {
                base::logError("Sandbox", "Failed to create timeline semaphore: {}", timeline_res.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timeline_res.value());
            auto& frame_timeline = *timeline_owner;

            auto frame_state = FrameSyncState{};
            if (!initFrameSyncState(device, frame_state)) {
                return 1;
            }

            auto resources = SceneRuntimeResources{};
            if (!initSceneRuntimeResources(device, swapchain.format(), swapchain.extent(), resources)) {
                destroySceneRuntimeResources(device, resources);
                return 1;
            }
            auto materials = ArenaMaterialSet{};
            if (!initArenaMaterials(device, materials, gltf_path)) {
                destroyArenaMaterials(device, materials);
                destroySceneRuntimeResources(device, resources);
                return 1;
            }

            auto scene     = aru::engine::Scene{};
            auto app_state = ArenaAppState{
                .scene         = &scene,
                .context       = &context,
                .window        = &window,
                .device        = &device,
                .swapchain     = &swapchain,
                .graphicsQueue = &graphics_queue,
                .presentQueue  = &present_queue,
                .frameTimeline = &frame_timeline,
                .frameState    = &frame_state,
                .resources     = &resources,
                .materials     = &materials,
                .swapchainDesc = &swapchain_desc,
                .render_mode   = render_mode,
                .smoke_mode    = smoke_mode
            };
            app_state.camera.target        = {0.0f, 0.4f, 0.0f};
            app_state.camera.distance      = 13.5f;
            app_state.camera.yaw_radians   = 0.0f;
            app_state.camera.pitch_radians = 0.62f;
            app_state.camera.viewport_size = {static_cast<float>(swapchain.extent().width), static_cast<float>(swapchain.extent().height)};

            seedEcsCollisionArena(app_state);

            auto step_app = aru::engine::StepApp{
                aru::engine::AppCallbacks{
                    .on_fixed_tick = onArenaFixedTick,
                    .on_update     = onArenaUpdate,
                    .on_render     = onArenaRender,
                    .user_state    = &app_state
                },
                1.0f / 60.0f
            };
            if (const auto init_res = step_app.init(); !init_res.has_value()) {
                base::logError("Sandbox", "Arena StepApp::init failed: {}", init_res.error().format());
                static_cast<void>(device.waitIdle());
                destroySceneRuntimeResources(device, resources);
                return 1;
            }

            auto smoke_ray_ok   = false;
            auto smoke_hud_ok   = false;
            auto smoke_solid_ok = false;

            if (smoke_mode) {
                // Verify 3D raycast hits Player.
                const auto cam_pos  = app_state.camera.position();
                const auto to_ply   = aru::math::normalize(scene.transforms().get(app_state.player_entity)->position - cam_pos);
                const auto ray_hit  = aru::engine::raycast3D(scene, cam_pos, to_ply, 100.0f);
                smoke_ray_ok        = ray_hit.has_value() && ray_hit->entity == app_state.player_entity;

                // Verify 2D overlapPoint2D hits Reset Badge.
                const auto badge_pos = scene.transforms().get(app_state.hud_reset_entity)->position;
                smoke_hud_ok         = aru::engine::overlapPoint2D(scene, {badge_pos.x, badge_pos.y}, app_state.hud_hits, arena_layer_hud2d, true) > 0u &&
                                       std::find(app_state.hud_hits.begin(), app_state.hud_hits.end(), app_state.hud_reset_entity) != app_state.hud_hits.end();

                // Verify solid collision detection when Player overlaps PillarA.
                auto* ply_tr        = scene.transforms().get(app_state.player_entity);
                const auto saved_p  = ply_tr->position;
                ply_tr->position    = scene.transforms().get(app_state.pillar_entity)->position;
                static_cast<void>(aru::engine::collectOverlaps(scene, app_state.overlap_pairs));
                for (const auto& pair : app_state.overlap_pairs) {
                    if (!pair.is_trigger &&
                        ((pair.entity_a == app_state.player_entity && pair.entity_b == app_state.pillar_entity) ||
                         (pair.entity_a == app_state.pillar_entity && pair.entity_b == app_state.player_entity))) {
                        smoke_solid_ok = true;
                        break;
                    }
                }
                ply_tr->position = saved_p;

                auto retries = uint32_t{0u};
                while (app_state.frames_completed < 8u) {
                    context.pollEvents();
                    app_state.latchedInput.latchFromInputState(window.input());
                    device.collectDeferredDestructions();

                    if (app_state.frames_completed == 5u && app_state.recreate_count == 0u) {
                        swapchain_desc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto rec_res = swapchain.recreate(swapchain_desc); !rec_res.has_value()) {
                            base::logError("Sandbox", "Arena smoke swapchain recreate failed: {}", rec_res.error().format());
                            exit_code = 1;
                            break;
                        }
                        if (!ensureSceneDepthImage(device, swapchain.extent(), resources) ||
                            !ensureSceneRendererFormat(device, swapchain.format(), resources)) {
                            exit_code = 1;
                            break;
                        }
                        ++app_state.recreate_count;
                        app_state.needs_recreate = false;
                        updateArenaHudLayout(app_state, swapchain.extent());
                    }

                    const auto before_frames = app_state.frames_completed;
                    const auto step_res      = step_app.step(1.0f / 60.0f);
                    if (!step_res.has_value()) {
                        base::logError("Sandbox", "Arena smoke StepApp::step failed: {}", step_res.error().format());
                        exit_code = 1;
                        break;
                    }
                    if (app_state.frames_completed == before_frames) {
                        if (++retries > 8u) {
                            base::logError("Sandbox", "Arena smoke exceeded frame retry limit");
                            exit_code = 1;
                            break;
                        }
                    }
                    else {
                        retries = 0u;
                    }
                }
            }
            else {
                auto prev_time = std::chrono::steady_clock::now();
                while (!window.shouldClose()) {
                    context.pollEvents();
                    app_state.latchedInput.latchFromInputState(window.input());
                    device.collectDeferredDestructions();

                    const auto now = std::chrono::steady_clock::now();
                    const auto dt  = std::chrono::duration<float>(now - prev_time).count();
                    prev_time      = now;

                    const auto step_res = step_app.step(dt);
                    if (!step_res.has_value()) {
                        base::logError("Sandbox", "Arena StepApp::step failed: {}", step_res.error().format());
                        exit_code = 1;
                        break;
                    }
                    if (step_res.value() == aru::engine::StepStatus::Exit) {
                        break;
                    }
                }
            }

            step_app.shutdown();
            if (const auto wait_res = device.waitIdle(); !wait_res.has_value()) {
                base::logError("Sandbox", "Arena waitIdle failed: {}", wait_res.error().format());
                exit_code = 1;
            }
            const auto shadow_supported = resources.renderer3d_owner && resources.renderer3d_owner->isShadowMapSupported();
            const auto gltf_prim_count  = materials.artifact_gltf.primitives.size();
            destroyArenaMaterials(device, materials);
            destroySceneRuntimeResources(device, resources);

            const auto stats        = device.memoryStats();
            const auto val_errors   = instance.validationErrorCount();
            const auto val_warnings = instance.validationWarningCount();

            if (smoke_mode) {
                if (scene.customPoolCount() < 5u || !smoke_ray_ok || !smoke_hud_ok || !smoke_solid_ok) {
                    base::logError(
                        "Sandbox",
                        "Arena smoke check failed (customPools={}, raycastOk={}, hud2dOk={}, solidOk={})",
                        scene.customPoolCount(),
                        smoke_ray_ok,
                        smoke_hud_ok,
                        smoke_solid_ok
                    );
                    exit_code = 1;
                }
                if (render_mode != SceneRenderMode::Only2D && app_state.last_meshes_rendered == 0u) {
                    base::logError("Sandbox", "Arena smoke expected 3D meshes rendered, got 0");
                    exit_code = 1;
                }
                if (render_mode != SceneRenderMode::Only2D && (!shadow_supported || app_state.last_shadow_draws == 0u)) {
                    base::logError("Sandbox", "Arena smoke expected directional shadow map pass to execute");
                    exit_code = 1;
                }
                if (render_mode != SceneRenderMode::Only3D && app_state.last_sprites_rendered == 0u) {
                    base::logError("Sandbox", "Arena smoke expected 2D HUD sprites rendered, got 0");
                    exit_code = 1;
                }
                if (device.imageCount() != 0u || device.samplerCount() != 0u || device.bindlessTextureCount() != 0u ||
                    device.pipelineCount() != 0u || device.shaderCount() != 0u || device.bufferCount() != 0u ||
                    stats.allocation_count != 0u) {
                    base::logError(
                        "Sandbox",
                        "Arena smoke leak detected (images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={})",
                        device.imageCount(),
                        device.samplerCount(),
                        device.bindlessTextureCount(),
                        device.pipelineCount(),
                        device.shaderCount(),
                        device.bufferCount(),
                        stats.allocation_count
                    );
                    exit_code = 1;
                }
                if (val_errors > 0u || val_warnings > 0u) {
                    base::logError("Sandbox", "Arena smoke failed with {} validation error(s) and {} warning(s)", val_errors, val_warnings);
                    exit_code = 1;
                }
                if (exit_code == 0) {
                    base::logInfo(
                        "Sandbox",
                        "ECS 2.0 + Collision Arena smoke passed (mode={}, entities={}, customPools={}, raycastOk={}, hud2dOk={}, solidOk={}, meshesRendered={}, shadowDraws={}, pointLights={}, gltfPrimitives={}, texturedMaterials=true, spritesRendered={}, frames={}, recreates={}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={}, validationErrors={}, validationWarnings={})",
                        sceneRenderModeName(render_mode),
                        scene.entityCount(),
                        scene.customPoolCount(),
                        smoke_ray_ok,
                        smoke_hud_ok,
                        smoke_solid_ok,
                        app_state.last_meshes_rendered,
                        app_state.last_shadow_draws,
                        aru::render3d::max_point_lights,
                        gltf_prim_count,
                        app_state.last_sprites_rendered,
                        app_state.frames_completed,
                        app_state.recreate_count,
                        device.imageCount(),
                        device.samplerCount(),
                        device.bindlessTextureCount(),
                        device.pipelineCount(),
                        device.shaderCount(),
                        device.bufferCount(),
                        stats.allocation_count,
                        val_errors,
                        val_warnings
                    );
                }
            }
            else if (val_errors > 0u) {
                base::logError("Sandbox", "Arena exiting with {} Vulkan validation error(s)", val_errors);
                exit_code = 1;
            }
        }

        window_owner.reset();
        const auto destroyed = (context.windowCount() == 0u);
        if (!destroyed) {
            base::logError("Sandbox", "Failed to destroy arena window cleanly");
            return 1;
        }
        base::logInfo("Sandbox", "ECS 2.0 + Collision Arena exiting cleanly (destroyed={}, remainingWindows={})", destroyed, context.windowCount());
        return exit_code;
    }
}

int main(int argc, char* argv[]) {
    auto smoke_mode  = false;
    auto demo_2d     = false;
    auto scene_path  = std::string_view{};
    auto gltf_path   = std::string_view{};
    auto render_mode = SceneRenderMode::Auto;
    for (auto i = 1; i < argc; ++i) {
        const auto arg = std::string_view{argv[i]};
        if (arg == "--smoke") {
            smoke_mode = true;
        }
        else if (arg == "--demo-2d") {
            demo_2d = true;
        }
        else if (arg == "--gltf") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing glTF/GLB path after --gltf");
                return 1;
            }
            gltf_path = std::string_view{argv[++i]};
        }
        else if (arg == "--scene") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing scene path after --scene");
                return 1;
            }
            scene_path = std::string_view{argv[++i]};
        }
        else if (arg == "--mode") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing render mode after --mode (expected auto|3d|2d)");
                return 1;
            }
            const auto mode_arg = std::string_view{argv[++i]};
            if (mode_arg == "auto") {
                render_mode = SceneRenderMode::Auto;
            }
            else if (mode_arg == "3d") {
                render_mode = SceneRenderMode::Only3D;
            }
            else if (mode_arg == "2d") {
                render_mode = SceneRenderMode::Only2D;
            }
            else {
                aru::base::logError("Sandbox", "Unknown render mode '{}' (expected auto|3d|2d)", mode_arg);
                return 1;
            }
        }
    }

    if (!scene_path.empty()) {
        return runSceneRuntimeMode(scene_path, smoke_mode, render_mode);
    }
    if (demo_2d) {
        return smoke_mode ? runSmokeMode() : runInteractiveMode();
    }
    return runEcsArenaMode(smoke_mode, render_mode, gltf_path);
}
