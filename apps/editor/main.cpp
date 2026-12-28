#include "font8x16.hpp"
#include "font_ttf.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

import aru.core;
import aru.renderer;
import aru.ui;
import aru.editor;

namespace {
    inline constexpr uint32_t maxFramesInFlight          = 2u;
    inline constexpr uint32_t initialUiPrimitiveCapacity = 4096u;
    inline constexpr uint32_t minViewportExtent          = 16u;

    enum class FrameOutcome : uint32_t {
        Presented     = 0,
        NeedsRecreate = 1,
        Failed        = 2
    };

    struct alignas(16) GpuUiPrimitive {
        float    bounds[4]{};
        float    clipRect[4]{};
        float    color[4]{};
        float    p0p1[4]{};
        float    p2p3[4]{};
        uint32_t kind{0u};
        uint32_t textureIndex{0u};
        float    cornerRadius{0.0f};
        float    thickness{1.0f};
    };
    static_assert(sizeof(GpuUiPrimitive) == 96u);

    struct alignas(16) UiPushConstants {
        uint64_t primitivesAddress{0u};
        float    viewportWidth{0.0f};
        float    viewportHeight{0.0f};
    };
    static_assert(sizeof(UiPushConstants) == 16u);

    struct alignas(16) TriangleVertex {
        float position[4]{};
        float color[4]{};
    };
    static_assert(sizeof(TriangleVertex) == 32u);

    struct TrianglePushConstants {
        uint64_t vertexBufferAddress{0u};
        float    time{0.0f};
        float    aspectRatio{1.0f};
    };
    static_assert(sizeof(TrianglePushConstants) == 16u);

    struct FrameSyncState {
        std::vector<aru::graphics::handle::CommandPool>     commandPools{};
        std::vector<aru::graphics::handle::CommandBuffer>   commandBuffers{};
        std::vector<aru::graphics::handle::BinarySemaphore> acquireSemaphores{};
        std::array<uint64_t, maxFramesInFlight>             slotTimelineValues{0u, 0u};
        uint64_t                                            nextTimelineValue{1u};
        uint32_t                                            slot{0u};
    };

    struct EditorGpuResources {
        aru::graphics::ImageHandle                             fontAtlas{};
        aru::graphics::SamplerHandle                           fontSampler{};
        uint32_t                                               fontBindlessIndex{aru::graphics::invalidBindlessIndex};

        aru::graphics::ImageHandle                             viewportImage{};
        aru::graphics::Extent2D                                viewportExtent{};
        aru::graphics::SamplerHandle                           viewportSampler{};
        uint32_t                                               viewportBindlessIndex{aru::graphics::invalidBindlessIndex};

        aru::graphics::PipelineHandle                          trianglePipeline{};
        aru::graphics::PipelineHandle                          wireframeTrianglePipeline{};
        aru::graphics::PipelineHandle                          uiPipeline{};
        aru::graphics::Format                                  uiPipelineFormat{aru::graphics::Format::Unknown};

        aru::render2d::SpriteBatchOwner                        spriteBatchOwner{};
        aru::render2d::Texture2D                               iconTexture{};

        std::array<aru::graphics::BufferHandle, maxFramesInFlight> triangleVertexBuffers{};
        std::array<uint64_t, maxFramesInFlight>                    triangleVertexAddresses{0u, 0u};

        std::array<aru::graphics::BufferHandle, maxFramesInFlight> uiPrimitiveBuffers{};
        std::array<uint64_t, maxFramesInFlight>                    uiPrimitiveAddresses{0u, 0u};
        std::array<size_t, maxFramesInFlight>                      uiPrimitiveCapacities{0u, 0u};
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

    [[nodiscard]] bool initFrameSyncState(aru::graphics::handle::Device& device, FrameSyncState& frameState) {
        frameState.commandPools.reserve(maxFramesInFlight);
        frameState.commandBuffers.reserve(maxFramesInFlight);
        frameState.acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            if (!poolResult.has_value()) {
                aru::base::logError("Editor", "Failed to create command pool {}: {}", i, poolResult.error().format());
                return false;
            }
            frameState.commandPools.push_back(poolResult.value());

            auto cmdResult = frameState.commandPools.back().allocateCommandBuffer();
            if (!cmdResult.has_value()) {
                aru::base::logError("Editor", "Failed to allocate command buffer {}: {}", i, cmdResult.error().format());
                return false;
            }
            frameState.commandBuffers.push_back(cmdResult.value());

            auto semResult = device.createBinarySemaphore();
            if (!semResult.has_value()) {
                aru::base::logError("Editor", "Failed to create acquire semaphore {}: {}", i, semResult.error().format());
                return false;
            }
            frameState.acquireSemaphores.push_back(semResult.value());
        }

        return true;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createTrianglePipeline(
        aru::graphics::handle::Device& device,
        aru::graphics::ShaderHandle    shader,
        aru::graphics::Format          colorFormat,
        aru::graphics::PolygonMode     polygonMode
    ) {
        namespace gfx = aru::graphics;

        const std::array<gfx::Format, 1>            colorFormats{colorFormat};
        const std::array<gfx::PushConstantRange, 1> pushConstants{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::Vertex,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(TrianglePushConstants))
            }
        };

        const gfx::GraphicsPipelineDesc desc{
            .vertexStage            = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entryPoint = "vsMain"},
            .fragmentStage          = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entryPoint = "fsMain"},
            .colorAttachmentFormats = std::span{colorFormats},
            .depthAttachmentFormat  = gfx::Format::Unknown,
            .pushConstantRanges     = std::span{pushConstants},
            .topology               = gfx::PrimitiveTopology::TriangleList,
            .polygonMode            = polygonMode,
            .cullMode               = gfx::CullMode::None,
            .frontFace              = gfx::FrontFace::CounterClockwise,
            .blendMode              = gfx::BlendMode::Opaque,
            .useBindlessTextures    = false
        };

        return device.createGraphicsPipeline(desc);
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createUiPipeline(
        aru::graphics::handle::Device& device,
        aru::graphics::ShaderHandle    shader,
        aru::graphics::Format          colorFormat
    ) {
        namespace gfx = aru::graphics;

        const std::array<gfx::Format, 1>            colorFormats{colorFormat};
        const std::array<gfx::PushConstantRange, 1> pushConstants{
            gfx::PushConstantRange{
                .stages = gfx::ShaderStageFlag::AllGraphics,
                .offset = 0u,
                .size   = static_cast<uint32_t>(sizeof(UiPushConstants))
            }
        };

        const gfx::GraphicsPipelineDesc desc{
            .vertexStage            = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entryPoint = "vsMain"},
            .fragmentStage          = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entryPoint = "fsMain"},
            .colorAttachmentFormats = std::span{colorFormats},
            .depthAttachmentFormat  = gfx::Format::Unknown,
            .pushConstantRanges     = std::span{pushConstants},
            .topology               = gfx::PrimitiveTopology::TriangleList,
            .polygonMode            = gfx::PolygonMode::Fill,
            .cullMode               = gfx::CullMode::None,
            .frontFace              = gfx::FrontFace::CounterClockwise,
            .blendMode              = gfx::BlendMode::AlphaBlend,
            .useBindlessTextures    = true
        };

        return device.createGraphicsPipeline(desc);
    }

    [[nodiscard]] bool createViewportTarget(
        aru::graphics::handle::Device& device,
        aru::graphics::Extent2D        extent,
        EditorGpuResources&            resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const base::Flags<gfx::ImageUsageFlag> usage = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto imgResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = usage
        });
        if (!imgResult.has_value()) {
            base::logError("Editor", "Failed to create offscreen viewport image ({}x{}): {}", extent.width, extent.height, imgResult.error().format());
            return false;
        }

        const auto slotResult = device.registerBindlessTexture(imgResult.value(), resources.viewportSampler);
        if (!slotResult.has_value()) {
            base::logError("Editor", "Failed to register offscreen viewport bindless texture: {}", slotResult.error().format());
            static_cast<void>(device.destroyImage(imgResult.value()));
            return false;
        }

        resources.viewportImage         = imgResult.value();
        resources.viewportExtent        = extent;
        resources.viewportBindlessIndex = slotResult.value();
        return true;
    }

    void destroyViewportTarget(aru::graphics::handle::Device& device, EditorGpuResources& resources) noexcept {
        if (resources.viewportBindlessIndex != aru::graphics::invalidBindlessIndex) {
            static_cast<void>(device.unregisterBindlessTexture(resources.viewportBindlessIndex));
            resources.viewportBindlessIndex = aru::graphics::invalidBindlessIndex;
        }
        if (resources.viewportImage.isValid()) {
            static_cast<void>(device.destroyImage(resources.viewportImage));
            resources.viewportImage = {};
        }
        resources.viewportExtent = {};
    }

    [[nodiscard]] bool ensureViewportSize(
        aru::graphics::handle::Device& device,
        uint32_t                       desiredWidth,
        uint32_t                       desiredHeight,
        aru::graphics::Extent2D        swapchainExtent,
        EditorGpuResources&            resources
    ) {
        const uint32_t maxW     = std::max(minViewportExtent, swapchainExtent.width);
        const uint32_t maxH     = std::max(minViewportExtent, swapchainExtent.height);
        const uint32_t clampedW = std::clamp(desiredWidth, minViewportExtent, maxW);
        const uint32_t clampedH = std::clamp(desiredHeight, minViewportExtent, maxH);

        const int64_t dw = std::abs(static_cast<int64_t>(clampedW) - static_cast<int64_t>(resources.viewportExtent.width));
        const int64_t dh = std::abs(static_cast<int64_t>(clampedH) - static_cast<int64_t>(resources.viewportExtent.height));
        if (resources.viewportImage.isValid() && dw < 2 && dh < 2) {
            return true;
        }

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            aru::base::logError("Editor", "device.waitIdle failed before viewport resize: {}", waitResult.error().format());
            return false;
        }

        destroyViewportTarget(device, resources);
        return createViewportTarget(device, aru::graphics::Extent2D{.width = clampedW, .height = clampedH}, resources);
    }

    [[nodiscard]] bool ensureUiPrimitiveCapacity(
        aru::graphics::handle::Device& device,
        uint32_t                       slot,
        size_t                         requiredCount,
        EditorGpuResources&            resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        if (requiredCount <= resources.uiPrimitiveCapacities[slot] && resources.uiPrimitiveBuffers[slot].isValid()) {
            return true;
        }

        size_t newCapacity = std::max<size_t>(initialUiPrimitiveCapacity, resources.uiPrimitiveCapacities[slot]);
        while (newCapacity < requiredCount) {
            newCapacity *= 2u;
        }

        const base::Flags<gfx::BufferUsageFlag> usage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Storage} | gfx::BufferUsageFlag::DeviceAddress;
        const auto bufResult = device.createBuffer(gfx::BufferDesc{
            .size               = static_cast<uint64_t>(newCapacity * sizeof(GpuUiPrimitive)),
            .usage              = usage,
            .memoryUsage        = gfx::MemoryUsage::CpuToGpu,
            .persistentlyMapped = true
        });
        if (!bufResult.has_value()) {
            base::logError("Editor", "Failed to create UI primitive buffer (cap={}): {}", newCapacity, bufResult.error().format());
            return false;
        }

        const auto infoResult = device.bufferInfo(bufResult.value());
        if (!infoResult.has_value() || infoResult.value().deviceAddress == 0u) {
            base::logError("Editor", "Failed to query device address for UI primitive buffer");
            static_cast<void>(device.destroyBuffer(bufResult.value()));
            return false;
        }

        if (resources.uiPrimitiveBuffers[slot].isValid()) {
            static_cast<void>(device.destroyBuffer(resources.uiPrimitiveBuffers[slot]));
        }

        resources.uiPrimitiveBuffers[slot]    = bufResult.value();
        resources.uiPrimitiveAddresses[slot]  = infoResult.value().deviceAddress;
        resources.uiPrimitiveCapacities[slot] = newCapacity;
        return true;
    }

    void destroyEditorResources(aru::graphics::handle::Device& device, EditorGpuResources& resources) noexcept {
        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            if (resources.uiPrimitiveBuffers[i].isValid()) {
                static_cast<void>(device.destroyBuffer(resources.uiPrimitiveBuffers[i]));
                resources.uiPrimitiveBuffers[i]    = {};
                resources.uiPrimitiveAddresses[i]  = 0u;
                resources.uiPrimitiveCapacities[i] = 0u;
            }
            if (resources.triangleVertexBuffers[i].isValid()) {
                static_cast<void>(device.destroyBuffer(resources.triangleVertexBuffers[i]));
                resources.triangleVertexBuffers[i]   = {};
                resources.triangleVertexAddresses[i] = 0u;
            }
        }

        if (resources.uiPipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.uiPipeline));
            resources.uiPipeline = {};
        }
        if (resources.wireframeTrianglePipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.wireframeTrianglePipeline));
            resources.wireframeTrianglePipeline = {};
        }
        if (resources.trianglePipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.trianglePipeline));
            resources.trianglePipeline = {};
        }
        resources.uiPipelineFormat = aru::graphics::Format::Unknown;

        if (resources.spriteBatchOwner) {
            aru::render2d::handle::SpriteBatch{*resources.spriteBatchOwner}.destroy(device);
            resources.spriteBatchOwner.reset();
        }
        aru::render2d::destroyTexture2D(device, resources.iconTexture);

        destroyViewportTarget(device, resources);

        if (resources.viewportSampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.viewportSampler));
            resources.viewportSampler = {};
        }

        if (resources.fontBindlessIndex != aru::graphics::invalidBindlessIndex) {
            static_cast<void>(device.unregisterBindlessTexture(resources.fontBindlessIndex));
            resources.fontBindlessIndex = aru::graphics::invalidBindlessIndex;
        }
        if (resources.fontAtlas.isValid()) {
            static_cast<void>(device.destroyImage(resources.fontAtlas));
            resources.fontAtlas = {};
        }
        if (resources.fontSampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.fontSampler));
            resources.fontSampler = {};
        }
    }

    void applyFontMetrics(
        aru::ui::handle::UiContext&            ui,
        const aru::editor_app::LoadedFontAtlas& fontAtlas
    ) {
        aru::ui::ThemeTokens theme = ui.theme();
        const auto           configure = [&](aru::ui::TextMetrics& metrics) noexcept {
            metrics.charWidth       = fontAtlas.charWidth;
            metrics.lineHeight      = fontAtlas.lineHeight;
            metrics.asciiAdvances   = fontAtlas.asciiAdvances;
            metrics.useProportional = fontAtlas.isTtf;
        };
        configure(theme.fontUiBody);
        configure(theme.fontUiSm);
        configure(theme.fontUiHeading);
        configure(theme.fontMono);
        ui.setTheme(theme);
    }

    [[nodiscard]] aru::base::Result<aru::render2d::Texture2D> loadEditorIconTexture(
        aru::graphics::handle::Device& device,
        aru::graphics::SamplerHandle   sampler,
        bool&                          outHasIconTexture
    ) {
        namespace base     = aru::base;
        namespace render2d = aru::render2d;

#if defined(ARU_ASSETS_DIR)
        const std::string configuredPath = std::string{ARU_ASSETS_DIR} + "/icon.png";
        auto              iconRes        = render2d::loadTexture2D(device, sampler, configuredPath);
        if (iconRes.has_value()) {
            outHasIconTexture = true;
            base::logInfo("Editor", "Icon texture loaded from '{}' ({}x{}, bindless={})", configuredPath, iconRes->extent.width, iconRes->extent.height, iconRes->bindlessIndex);
            return iconRes;
        }
#endif
        const std::string fallbackPath = "assets/icon.png";
        auto              relRes       = render2d::loadTexture2D(device, sampler, fallbackPath);
        if (relRes.has_value()) {
            outHasIconTexture = true;
            base::logInfo("Editor", "Icon texture loaded from '{}' ({}x{}, bindless={})", fallbackPath, relRes->extent.width, relRes->extent.height, relRes->bindlessIndex);
            return relRes;
        }

        outHasIconTexture = false;
        base::logWarn("Editor", "Failed to load icon.png ({}); falling back to 64x64 checkerboard texture", relRes.error().format());
        return render2d::createTexture2D(device, sampler, render2d::makeCheckerboardImage(64u, 64u));
    }

    [[nodiscard]] bool initEditorResources(
        aru::graphics::handle::Device&          device,
        aru::graphics::Format                   swapchainFormat,
        aru::graphics::Extent2D                 swapchainExtent,
        const aru::editor_app::LoadedFontAtlas& fontAtlas,
        aru::editor::EditorWorkspaceState&      workspace,
        EditorGpuResources&                     resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        // 1. Font atlas & samplers
        base::logInfo(
            "Editor",
            "Font atlas loaded: font={} ({}x{}) lineHeight={:.1f} ascent={:.1f}",
            fontAtlas.isTtf ? "TTF" : "Bitmap8x16",
            fontAtlas.width,
            fontAtlas.height,
            fontAtlas.lineHeight,
            fontAtlas.ascent
        );

        const base::Flags<gfx::ImageUsageFlag> fontUsage = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::Sampled} | gfx::ImageUsageFlag::TransferDst;
        const auto fontImgResult = device.createImage(gfx::ImageDesc{
            .extent = gfx::Extent2D{.width = fontAtlas.width, .height = fontAtlas.height},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = fontUsage
        });
        if (!fontImgResult.has_value()) {
            base::logError("Editor", "Failed to create font atlas image: {}", fontImgResult.error().format());
            return false;
        }
        resources.fontAtlas = fontImgResult.value();

        if (const auto uploadResult = device.uploadImageData(resources.fontAtlas, fontAtlas.rgba8Pixels, gfx::ImageLayout::ShaderReadOnly); !uploadResult.has_value()) {
            base::logError("Editor", "Failed to upload font atlas pixels: {}", uploadResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }

        const gfx::FilterMode fontFilter = fontAtlas.isTtf ? gfx::FilterMode::Linear : gfx::FilterMode::Nearest;
        const auto fontSamplerResult = device.createSampler(gfx::SamplerDesc{
            .minFilter = fontFilter,
            .magFilter = fontFilter,
            .addressU  = gfx::AddressMode::ClampToEdge,
            .addressV  = gfx::AddressMode::ClampToEdge
        });
        if (!fontSamplerResult.has_value()) {
            base::logError("Editor", "Failed to create font sampler: {}", fontSamplerResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.fontSampler = fontSamplerResult.value();

        const auto fontBindlessResult = device.registerBindlessTexture(resources.fontAtlas, resources.fontSampler);
        if (!fontBindlessResult.has_value()) {
            base::logError("Editor", "Failed to register font atlas bindless slot: {}", fontBindlessResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.fontBindlessIndex = fontBindlessResult.value();

        const auto viewportSamplerResult = device.createSampler(gfx::SamplerDesc{
            .minFilter = gfx::FilterMode::Linear,
            .magFilter = gfx::FilterMode::Linear,
            .addressU  = gfx::AddressMode::ClampToEdge,
            .addressV  = gfx::AddressMode::ClampToEdge
        });
        if (!viewportSamplerResult.has_value()) {
            base::logError("Editor", "Failed to create viewport sampler: {}", viewportSamplerResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.viewportSampler = viewportSamplerResult.value();

        // 2. Initial offscreen viewport render target
        const gfx::Extent2D initialViewportExtent{
            .width  = std::max(minViewportExtent, swapchainExtent.width / 2u),
            .height = std::max(minViewportExtent, swapchainExtent.height / 2u)
        };
        if (!createViewportTarget(device, initialViewportExtent, resources)) {
            destroyEditorResources(device, resources);
            return false;
        }

        // 3. Triangle vertex buffers (per frame-in-flight so live scale slider never races GPU)
        const base::Flags<gfx::BufferUsageFlag> vbUsage = base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::Vertex} | gfx::BufferUsageFlag::DeviceAddress;
        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            const auto vbResult = device.createBuffer(gfx::BufferDesc{
                .size               = sizeof(TriangleVertex) * 3u,
                .usage              = vbUsage,
                .memoryUsage        = gfx::MemoryUsage::CpuToGpu,
                .persistentlyMapped = true
            });
            if (!vbResult.has_value()) {
                base::logError("Editor", "Failed to create triangle vertex buffer {}: {}", i, vbResult.error().format());
                destroyEditorResources(device, resources);
                return false;
            }
            resources.triangleVertexBuffers[i] = vbResult.value();

            const auto infoResult = device.bufferInfo(vbResult.value());
            if (!infoResult.has_value() || infoResult.value().deviceAddress == 0u) {
                base::logError("Editor", "Failed to query device address for triangle vertex buffer {}", i);
                destroyEditorResources(device, resources);
                return false;
            }
            resources.triangleVertexAddresses[i] = infoResult.value().deviceAddress;
        }

        // 4. UI primitive buffers (per frame-in-flight)
        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            if (!ensureUiPrimitiveCapacity(device, i, initialUiPrimitiveCapacity, resources)) {
                destroyEditorResources(device, resources);
                return false;
            }
        }

        // 5. Shaders & pipelines (destroy shader modules immediately after pipeline creation)
        const std::vector<uint32_t> triSpirv = loadShaderSpirv("triangle.spv");
        if (triSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled triangle.spv");
            destroyEditorResources(device, resources);
            return false;
        }
        const auto triShaderResult = device.createShader(gfx::ShaderDesc{.spirvWords = std::span{triSpirv}});
        if (!triShaderResult.has_value()) {
            base::logError("Editor", "Failed to create triangle shader module: {}", triShaderResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        const gfx::ShaderHandle triShader = triShaderResult.value();

        const auto triPipeResult = createTrianglePipeline(device, triShader, gfx::Format::R8G8B8A8Unorm, gfx::PolygonMode::Fill);
        if (!triPipeResult.has_value()) {
            base::logError("Editor", "Failed to create triangle pipeline: {}", triPipeResult.error().format());
            static_cast<void>(device.destroyShader(triShader));
            destroyEditorResources(device, resources);
            return false;
        }
        resources.trianglePipeline = triPipeResult.value();

        const auto wirePipeResult = createTrianglePipeline(device, triShader, gfx::Format::R8G8B8A8Unorm, gfx::PolygonMode::Line);
        if (wirePipeResult.has_value()) {
            resources.wireframeTrianglePipeline = wirePipeResult.value();
        }
        else {
            base::logWarn("Editor", "Wireframe triangle pipeline unavailable: {}", wirePipeResult.error().format());
        }
        static_cast<void>(device.destroyShader(triShader));

        const std::vector<uint32_t> uiSpirv = loadShaderSpirv("ui.spv");
        if (uiSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled ui.spv");
            destroyEditorResources(device, resources);
            return false;
        }
        const auto uiShaderResult = device.createShader(gfx::ShaderDesc{.spirvWords = std::span{uiSpirv}});
        if (!uiShaderResult.has_value()) {
            base::logError("Editor", "Failed to create UI shader module: {}", uiShaderResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        const gfx::ShaderHandle uiShader = uiShaderResult.value();

        const auto uiPipeResult = createUiPipeline(device, uiShader, swapchainFormat);
        static_cast<void>(device.destroyShader(uiShader));
        if (!uiPipeResult.has_value()) {
            base::logError("Editor", "Failed to create UI pipeline: {}", uiPipeResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.uiPipeline       = uiPipeResult.value();
        resources.uiPipelineFormat = swapchainFormat;

        // 6. Sprite2D icon texture & batch
        auto iconRes = loadEditorIconTexture(device, resources.viewportSampler, workspace.hasIconTexture);
        if (!iconRes.has_value()) {
            base::logError("Editor", "Failed to create editor icon texture: {}", iconRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.iconTexture = iconRes.value();

        const std::vector<uint32_t> spriteSpirv = loadShaderSpirv("sprite2d.spv");
        if (spriteSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled sprite2d.spv");
            destroyEditorResources(device, resources);
            return false;
        }
        auto batchRes = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
            .colorFormat           = gfx::Format::R8G8B8A8Unorm,
            .shaderSpirvWords      = std::span{spriteSpirv},
            .maxFramesInFlight     = maxFramesInFlight,
            .initialSpriteCapacity = 1024u
        });
        if (!batchRes.has_value()) {
            base::logError("Editor", "Failed to create SpriteBatch: {}", batchRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.spriteBatchOwner = std::move(batchRes.value());

        return true;
    }

    [[nodiscard]] bool ensureUiPipelineFormat(
        aru::graphics::handle::Device& device,
        aru::graphics::Format          newFormat,
        EditorGpuResources&            resources
    ) {
        if (resources.uiPipelineFormat == newFormat && resources.uiPipeline.isValid()) {
            return true;
        }

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            aru::base::logError("Editor", "device.waitIdle failed before UI pipeline recreation: {}", waitResult.error().format());
            return false;
        }

        if (resources.uiPipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.uiPipeline));
            resources.uiPipeline = {};
        }

        const std::vector<uint32_t> uiSpirv = loadShaderSpirv("ui.spv");
        if (uiSpirv.empty()) {
            aru::base::logError("Editor", "Failed to reload ui.spv during swapchain format change");
            return false;
        }
        const auto uiShaderResult = device.createShader(aru::graphics::ShaderDesc{.spirvWords = std::span{uiSpirv}});
        if (!uiShaderResult.has_value()) {
            aru::base::logError("Editor", "Failed to recreate UI shader module: {}", uiShaderResult.error().format());
            return false;
        }
        const auto uiPipeResult = createUiPipeline(device, uiShaderResult.value(), newFormat);
        static_cast<void>(device.destroyShader(uiShaderResult.value()));
        if (!uiPipeResult.has_value()) {
            aru::base::logError("Editor", "Failed to recreate UI pipeline: {}", uiPipeResult.error().format());
            return false;
        }

        resources.uiPipeline       = uiPipeResult.value();
        resources.uiPipelineFormat = newFormat;
        return true;
    }

    void expandDrawCommands(
        const aru::ui::handle::UiContext&       ui,
        const EditorGpuResources&               resources,
        const aru::editor_app::LoadedFontAtlas& fontAtlas,
        std::vector<GpuUiPrimitive>&            outPrimitives
    ) {
        outPrimitives.clear();
        const auto commands = ui.drawCommands();
        outPrimitives.reserve(commands.size() * 4u);

        for (const aru::ui::UiDrawCommand& cmd : commands) {
            if (cmd.clipRect.width <= 0.0f || cmd.clipRect.height <= 0.0f) {
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::DotGrid) {
                if (cmd.bounds.width <= 0.0f || cmd.bounds.height <= 0.0f) {
                    continue;
                }
                outPrimitives.push_back(GpuUiPrimitive{
                    .bounds       = {cmd.bounds.x, cmd.bounds.y, cmd.bounds.width, cmd.bounds.height},
                    .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                    .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                    .p0p1         = {cmd.p0.x, cmd.p0.y, cmd.p1.x, cmd.p1.y},
                    .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                    .kind         = 6u,
                    .textureIndex = 0u,
                    .cornerRadius = 0.0f,
                    .thickness    = 1.0f
                });
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::TextGlyph) {
                const std::string_view text = ui.commandText(cmd);
                if (fontAtlas.isTtf) {
                    float cursorX   = cmd.bounds.x;
                    float baselineY = cmd.bounds.y + std::floor((cmd.bounds.height - fontAtlas.lineHeight) * 0.5f + fontAtlas.ascent);

                    for (const char ch : text) {
                        if (ch == '\r') {
                            continue;
                        }
                        if (ch == '\n') {
                            cursorX = cmd.bounds.x;
                            baselineY += fontAtlas.lineHeight;
                            continue;
                        }

                        uint8_t code = static_cast<uint8_t>(ch);
                        if (code < 0x20u || code > 0x7Fu) {
                            code = static_cast<uint8_t>('?');
                        }
                        const aru::editor_app::PackedGlyph& g = fontAtlas.glyphs[static_cast<size_t>(code - 0x20u)];
                        if (ch != ' ' && g.valid) {
                            outPrimitives.push_back(GpuUiPrimitive{
                                .bounds       = {cursorX + g.x0, baselineY + g.y0, g.x1 - g.x0, g.y1 - g.y0},
                                .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                                .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                                .p0p1         = {g.u0, g.v0, g.u1, g.v1},
                                .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                                .kind         = static_cast<uint32_t>(aru::ui::DrawPrimitiveKind::TextGlyph),
                                .textureIndex = resources.fontBindlessIndex,
                                .cornerRadius = 0.0f,
                                .thickness    = 1.0f
                            });
                        }
                        cursorX += (g.xadvance > 0.0f) ? g.xadvance : fontAtlas.charWidth;
                    }
                    continue;
                }

                float penX = cmd.bounds.x;
                float penY = cmd.bounds.y;

                for (const char ch : text) {
                    if (ch == '\r') {
                        continue;
                    }
                    if (ch == '\n') {
                        penX = cmd.bounds.x;
                        penY += static_cast<float>(aru::editor::app::fontGlyphHeight);
                        continue;
                    }
                    if (ch == ' ') {
                        penX += static_cast<float>(aru::editor::app::fontGlyphWidth);
                        continue;
                    }

                    const aru::editor::app::GlyphUv uv = aru::editor::app::glyphUv(ch);
                    outPrimitives.push_back(GpuUiPrimitive{
                        .bounds       = {penX, penY, static_cast<float>(aru::editor::app::fontGlyphWidth), static_cast<float>(aru::editor::app::fontGlyphHeight)},
                        .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                        .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                        .p0p1         = {uv.u0, uv.v0, uv.u1, uv.v1},
                        .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                        .kind         = static_cast<uint32_t>(aru::ui::DrawPrimitiveKind::TextGlyph),
                        .textureIndex = resources.fontBindlessIndex,
                        .cornerRadius = 0.0f,
                        .thickness    = 1.0f
                    });
                    penX += static_cast<float>(aru::editor::app::fontGlyphWidth);
                }
                continue;
            }

            if (cmd.kind != aru::ui::DrawPrimitiveKind::BezierEdge && (cmd.bounds.width <= 0.0f || cmd.bounds.height <= 0.0f)) {
                continue;
            }

            const uint32_t texIndex = (cmd.kind == aru::ui::DrawPrimitiveKind::ViewportTexture)
                ? resources.viewportBindlessIndex
                : static_cast<uint32_t>(cmd.resourceHandleId);

            outPrimitives.push_back(GpuUiPrimitive{
                .bounds       = {cmd.bounds.x, cmd.bounds.y, cmd.bounds.width, cmd.bounds.height},
                .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                .p0p1         = {cmd.p0.x, cmd.p0.y, cmd.p1.x, cmd.p1.y},
                .p2p3         = {cmd.p2.x, cmd.p2.y, cmd.p3.x, cmd.p3.y},
                .kind         = static_cast<uint32_t>(cmd.kind),
                .textureIndex = texIndex,
                .cornerRadius = cmd.cornerRadius,
                .thickness    = cmd.thickness
            });
        }
    }

    [[nodiscard]] FrameOutcome renderEditorFrame(
        aru::graphics::handle::Device&                  device,
        aru::graphics::handle::Swapchain&               swapchain,
        const aru::graphics::handle::Queue&             graphicsQueue,
        const aru::graphics::handle::Queue&             presentQueue,
        const aru::graphics::handle::TimelineSemaphore& frameTimeline,
        FrameSyncState&                                 frameState,
        EditorGpuResources&                             resources,
        aru::editor::EditorWorkspaceState&              workspaceState,
        float                                           triangleTime,
        std::span<const GpuUiPrimitive>                 uiPrimitives,
        uint32_t                                        uiDrawCommandCount,
        bool&                                           needsRecreate
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const uint32_t slot = frameState.slot;

        if (frameState.slotTimelineValues[slot] > 0u) {
            if (const auto waitResult = frameTimeline.wait(frameState.slotTimelineValues[slot]); !waitResult.has_value()) {
                base::logError("Editor", "Timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(frameState.acquireSemaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Editor", "acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::AcquiredImage acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }
        const bool suboptimalAcquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.imageIndex);
        if (!renderFinishedResult.has_value()) {
            base::logError("Editor", "renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const gfx::handle::BinarySemaphore renderFinished = renderFinishedResult.value();

        // Upload live scaled triangle vertices into this frame's CpuToGpu buffer.
        const float s = std::clamp(workspaceState.triangleScale, 0.1f, 4.0f);
        const std::array<TriangleVertex, 3> triVertices{
            TriangleVertex{.position = {0.0f * s, -0.58f * s, 0.0f, 1.0f}, .color = {1.0f, 0.15f, 0.2f, 1.0f}},
            TriangleVertex{.position = {0.58f * s, 0.48f * s, 0.0f, 1.0f}, .color = {0.15f, 0.95f, 0.35f, 1.0f}},
            TriangleVertex{.position = {-0.58f * s, 0.48f * s, 0.0f, 1.0f}, .color = {0.2f, 0.45f, 1.0f, 1.0f}}
        };
        if (const auto writeTriResult = device.writeBuffer(resources.triangleVertexBuffers[slot], 0u, std::as_bytes(std::span{triVertices})); !writeTriResult.has_value()) {
            base::logError("Editor", "Failed to write triangle vertex buffer: {}", writeTriResult.error().format());
            return FrameOutcome::Failed;
        }

        // Upload UI primitive array into this frame's CpuToGpu buffer (grow if needed).
        const uint32_t primCount = static_cast<uint32_t>(uiPrimitives.size());
        if (primCount > 0u) {
            if (!ensureUiPrimitiveCapacity(device, slot, uiPrimitives.size(), resources)) {
                return FrameOutcome::Failed;
            }
            if (const auto writeUiResult = device.writeBuffer(resources.uiPrimitiveBuffers[slot], 0u, std::as_bytes(uiPrimitives)); !writeUiResult.has_value()) {
                base::logError("Editor", "Failed to write UI primitive buffer: {}", writeUiResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        if (const auto resetResult = frameState.commandPools[slot].reset(); !resetResult.has_value()) {
            base::logError("Editor", "CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::handle::CommandBuffer& cmd = frameState.commandBuffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Editor", "CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        // Pass 1: Render enabled RenderGraph scene passes into the offscreen viewport target.
        workspaceState.renderGraph.beginFrameStats();
        const aru::renderer::RenderPassInfo* spritePass   = workspaceState.renderGraph.findPass(workspaceState.sprite2dPassId);
        const aru::renderer::RenderPassInfo* trianglePass = workspaceState.renderGraph.findPass(workspaceState.trianglePassId);

        if (const auto b1 = cmd.transitionImage(resources.viewportImage, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b1.has_value()) {
            base::logError("Editor", "Viewport transition Undefined -> ColorAttachment failed: {}", b1.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::ClearColor vpClear = (spritePass != nullptr)
            ? spritePass->clearColor
            : ((trianglePass != nullptr) ? trianglePass->clearColor : gfx::ClearColor{0.06f, 0.08f, 0.12f, 1.0f});
        if (const auto r1 = cmd.beginRendering(resources.viewportImage, gfx::ColorAttachmentDesc{.loadOp = gfx::LoadOp::Clear, .storeOp = gfx::StoreOp::Store, .clearColor = vpClear}); !r1.has_value()) {
            base::logError("Editor", "Offscreen beginRendering failed: {}", r1.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::Extent2D vpExt    = resources.viewportExtent;
        const float         vpAspect = (vpExt.height > 0u) ? (static_cast<float>(vpExt.width) / static_cast<float>(vpExt.height)) : 1.0f;

        if (trianglePass != nullptr && trianglePass->enabled) {
            cmd.setViewport(gfx::Viewport{0.0f, 0.0f, static_cast<float>(vpExt.width), static_cast<float>(vpExt.height), 0.0f, 1.0f});
            cmd.setScissor(gfx::Rect2D{0, 0, vpExt.width, vpExt.height});

            const gfx::PipelineHandle activeTriPipeline = (workspaceState.wireframePipeline && resources.wireframeTrianglePipeline.isValid())
                ? resources.wireframeTrianglePipeline
                : resources.trianglePipeline;

            if (const auto bindTri = cmd.bindGraphicsPipeline(activeTriPipeline); !bindTri.has_value()) {
                base::logError("Editor", "bindGraphicsPipeline (triangle) failed: {}", bindTri.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            const TrianglePushConstants triPc{
                .vertexBufferAddress = resources.triangleVertexAddresses[slot],
                .time                = triangleTime,
                .aspectRatio         = vpAspect
            };
            if (const auto pcTri = cmd.pushConstants(activeTriPipeline, gfx::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&triPc, 1u})); !pcTri.has_value()) {
                base::logError("Editor", "pushConstants (triangle) failed: {}", pcTri.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            cmd.draw(3u);
            workspaceState.renderGraph.recordPassStats(workspaceState.trianglePassId, 1u, 3u);
        }

        if (spritePass != nullptr && spritePass->enabled && resources.spriteBatchOwner) {
            aru::render2d::Camera2D vpCamera = workspaceState.camera2D;
            if (vpExt.width > 0u && vpExt.height > 0u) {
                vpCamera.viewportSize = {static_cast<float>(vpExt.width), static_cast<float>(vpExt.height)};
            }

            aru::render2d::handle::SpriteBatch spriteBatch{*resources.spriteBatchOwner};
            spriteBatch.begin(vpCamera);

            const uint32_t targetCount = std::max(1u, workspaceState.spriteCountTarget);
            const float    triScale    = std::clamp(workspaceState.triangleScale, 0.25f, 2.0f);

            spriteBatch.drawSprite(aru::render2d::SpriteDesc{
                .position             = {0.0f, 0.0f},
                .size                 = {160.0f * triScale, 160.0f * triScale},
                .origin               = {0.5f, 0.5f},
                .rotationRadians      = triangleTime * 0.65f,
                .uvMin                = {0.0f, 0.0f},
                .uvMax                = {1.0f, 1.0f},
                .color                = {1.0f, 1.0f, 1.0f, 1.0f},
                .bindlessTextureIndex = resources.iconTexture.bindlessIndex,
                .sortLayer            = 2.0f
            });

            constexpr float twoPi      = 6.283185307f;
            const uint32_t  extraCount = targetCount - 1u;
            for (uint32_t i = 1u; i < targetCount; ++i) {
                const float           t       = static_cast<float>(i - 1u) / static_cast<float>(std::max(1u, extraCount));
                const float           angle   = t * twoPi * 4.0f + triangleTime * (0.4f + 0.2f * t);
                const float           radius  = 110.0f + t * 240.0f;
                const float           sSize   = 18.0f + 14.0f * (1.0f - t);
                const bool            useIcon = ((i % 3u) == 0u);
                const aru::math::Vec4 tint    = useIcon
                    ? aru::math::Vec4{1.0f, 1.0f, 1.0f, 0.90f}
                    : aru::math::Vec4{
                        0.35f + 0.65f * (0.5f + 0.5f * std::sin(angle)),
                        0.35f + 0.65f * (0.5f + 0.5f * std::sin(angle + 2.0943951f)),
                        0.35f + 0.65f * (0.5f + 0.5f * std::sin(angle + 4.1887902f)),
                        0.85f
                    };

                spriteBatch.drawSprite(aru::render2d::SpriteDesc{
                    .position             = {std::cos(angle) * radius, std::sin(angle) * radius},
                    .size                 = {sSize, sSize},
                    .origin               = {0.5f, 0.5f},
                    .rotationRadians      = -angle,
                    .uvMin                = {0.0f, 0.0f},
                    .uvMax                = {1.0f, 1.0f},
                    .color                = tint,
                    .bindlessTextureIndex = useIcon ? resources.iconTexture.bindlessIndex : 0u,
                    .sortLayer            = useIcon ? 1.0f : t * 0.9f
                });
            }

            spriteBatch.end();
            const auto drawsRes = spriteBatch.flush(device, cmd, slot, vpExt);
            if (!drawsRes.has_value()) {
                base::logError("Editor", "SpriteBatch::flush failed: {}", drawsRes.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }
            workspaceState.renderGraph.recordPassStats(workspaceState.sprite2dPassId, drawsRes.value(), spriteBatch.spriteCount());
        }

        cmd.endRendering();

        if (const auto b2 = cmd.transitionImage(resources.viewportImage, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly); !b2.has_value()) {
            base::logError("Editor", "Viewport transition ColorAttachment -> ShaderReadOnly failed: {}", b2.error().format());
            return FrameOutcome::Failed;
        }

        // Pass 2: Composite UI workspace onto the swapchain image.
        if (const auto b3 = cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b3.has_value()) {
            base::logError("Editor", "Swapchain transition Undefined -> ColorAttachment failed: {}", b3.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::ClearColor swapClear{.r = 0.06f, .g = 0.06f, .b = 0.07f, .a = 1.0f};
        if (const auto r2 = cmd.beginSwapchainRendering(swapchain, acquired.imageIndex, gfx::ColorAttachmentDesc{.loadOp = gfx::LoadOp::Clear, .storeOp = gfx::StoreOp::Store, .clearColor = swapClear}); !r2.has_value()) {
            base::logError("Editor", "beginSwapchainRendering failed: {}", r2.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::Extent2D swapExt = swapchain.extent();
        cmd.setViewport(gfx::Viewport{0.0f, 0.0f, static_cast<float>(swapExt.width), static_cast<float>(swapExt.height), 0.0f, 1.0f});
        cmd.setScissor(gfx::Rect2D{0, 0, swapExt.width, swapExt.height});

        if (primCount > 0u) {
            if (const auto bindUi = cmd.bindGraphicsPipeline(resources.uiPipeline); !bindUi.has_value()) {
                base::logError("Editor", "bindGraphicsPipeline (ui) failed: {}", bindUi.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            const UiPushConstants uiPc{
                .primitivesAddress = resources.uiPrimitiveAddresses[slot],
                .viewportWidth     = static_cast<float>(swapExt.width),
                .viewportHeight    = static_cast<float>(swapExt.height)
            };
            if (const auto pcUi = cmd.pushConstants(resources.uiPipeline, gfx::ShaderStageFlag::AllGraphics, 0u, std::as_bytes(std::span{&uiPc, 1u})); !pcUi.has_value()) {
                base::logError("Editor", "pushConstants (ui) failed: {}", pcUi.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            cmd.draw(primCount * 6u);
        }

        cmd.endRendering();
        workspaceState.renderGraph.recordPassStats(workspaceState.uiPassId, 1u, uiDrawCommandCount);

        if (const auto b4 = cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !b4.has_value()) {
            base::logError("Editor", "Swapchain transition ColorAttachment -> PresentSrc failed: {}", b4.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Editor", "CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const uint64_t signalValue = frameState.nextTimelineValue;
        const std::array<gfx::handle::CommandBuffer, 1> cmdBuffers{cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>     waitBinary{
            gfx::BinarySemaphoreOp{.semaphore = frameState.acquireSemaphores[slot], .stage = gfx::PipelineStageFlag::ColorAttachmentOutput}
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{.semaphore = renderFinished, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{.semaphore = frameTimeline, .value = signalValue, .stage = gfx::PipelineStageFlag::AllCommands}
        };

        if (const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                .commandBuffers           = std::span{cmdBuffers},
                .waitBinarySemaphores     = std::span{waitBinary},
                .signalBinarySemaphores   = std::span{signalBinary},
                .signalTimelineSemaphores = std::span{signalTimeline}
            }); !submitResult.has_value()) {
            base::logError("Editor", "graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<gfx::handle::BinarySemaphore, 1> presentWaits{renderFinished};
        const auto presentResult = presentQueue.present(gfx::QueuePresentDesc{
            .swapchain      = &swapchain,
            .imageIndex     = acquired.imageIndex,
            .waitSemaphores = std::span{presentWaits}
        });
        if (!presentResult.has_value()) {
            base::logError("Editor", "presentQueue.present failed: {}", presentResult.error().format());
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

    [[nodiscard]] bool verifyCleanShutdown(
        const aru::graphics::handle::Device&   device,
        const aru::graphics::handle::Instance& instance
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        bool ok = true;
        if (device.imageCount() != 0u) {
            base::logError("Editor", "Image leak detected: imageCount={}", device.imageCount());
            ok = false;
        }
        if (device.samplerCount() != 0u) {
            base::logError("Editor", "Sampler leak detected: samplerCount={}", device.samplerCount());
            ok = false;
        }
        if (device.pipelineCount() != 0u) {
            base::logError("Editor", "Pipeline leak detected: pipelineCount={}", device.pipelineCount());
            ok = false;
        }
        if (device.shaderCount() != 0u) {
            base::logError("Editor", "Shader leak detected: shaderCount={}", device.shaderCount());
            ok = false;
        }
        if (device.bufferCount() != 0u) {
            base::logError("Editor", "Buffer leak detected: bufferCount={}", device.bufferCount());
            ok = false;
        }
        if (device.bindlessTextureCount() != 0u) {
            base::logError("Editor", "Bindless texture leak detected: bindlessTextureCount={}", device.bindlessTextureCount());
            ok = false;
        }

        const gfx::MemoryStats memStats = device.memoryStats();
        if (memStats.allocationCount != 0u) {
            base::logError("Editor", "Memory allocation leak detected: allocationCount={}", memStats.allocationCount);
            ok = false;
        }

        const uint64_t valErrors   = instance.validationErrorCount();
        const uint64_t valWarnings = instance.validationWarningCount();
        if (valErrors > 0u || valWarnings > 0u) {
            base::logError("Editor", "Vulkan validation issues detected: errors={}, warnings={}", valErrors, valWarnings);
            ok = false;
        }

        return ok;
    }

    [[nodiscard]] int runSmokeMode() {
        namespace base   = aru::base;
        namespace win    = aru::windowing;
        namespace gfx    = aru::graphics;
        namespace uiNs   = aru::ui;
        namespace editor = aru::editor;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Editor", "Failed to create windowing context: {}", contextResult.error().format());
            return 1;
        }
        win::handle::Context context{*contextResult.value()};

        const win::WindowDesc winDesc{
            .title  = "Arunimesta Editor Smoke",
            .extent = win::WindowExtent{.width = 640u, .height = 360u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        };
        auto windowResult = context.createWindow(winDesc);
        if (!windowResult.has_value()) {
            base::logError("Editor", "Failed to create hidden smoke window: {}", windowResult.error().format());
            return 1;
        }
        win::handle::Window window = windowResult.value();

        const aru::editor_app::LoadedFontAtlas fontAtlas = aru::editor_app::loadEditorFontAtlas(16.0f);

        auto uiContextResult = uiNs::createUiContext(uiNs::darkDefaultTheme());
        if (!uiContextResult.has_value()) {
            base::logError("Editor", "Failed to create UI context: {}", uiContextResult.error().format());
            return 1;
        }
        uiNs::handle::UiContext ui{*uiContextResult.value()};
        applyFontMetrics(ui, fontAtlas);

        editor::EditorWorkspaceState workspace{};
        if (const auto initRes = editor::initEditorWorkspace(workspace); !initRes.has_value()) {
            base::logError("Editor", "Failed to initialize editor workspace: {}", initRes.error().format());
            return 1;
        }

        int exitCode = 0;
        {
            auto instanceResult = gfx::createInstance(gfx::InstanceDesc{.applicationName = "Arunimesta Editor Smoke"});
            if (!instanceResult.has_value()) {
                base::logError("Editor", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }
            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Editor", "Failed to create surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Editor", "Failed to select GPU adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::AdapterInfo& adapterInfo = adapterResult.value().info();

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = adapterInfo.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Editor", "Failed to create device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto gfxQueueRes = device.graphicsQueue();
            auto prsQueueRes = device.presentQueue();
            if (!gfxQueueRes.has_value() || !prsQueueRes.has_value()) {
                base::logError("Editor", "Failed to acquire graphics/present queues");
                return 1;
            }
            gfx::handle::Queue graphicsQueue = gfxQueueRes.value();
            gfx::handle::Queue presentQueue  = prsQueueRes.value();

            gfx::SwapchainDesc swapDesc{
                .desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapResult = device.createSwapchain(surface, swapDesc);
            if (!swapResult.has_value()) {
                base::logError("Editor", "Failed to create swapchain: {}", swapResult.error().format());
                return 1;
            }
            gfx::handle::Swapchain swapchain = swapResult.value();

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Editor", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            gfx::handle::TimelineSemaphore frameTimeline = timelineResult.value();

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            EditorGpuResources resources{};
            if (!initEditorResources(device, swapchain.format(), swapchain.extent(), fontAtlas, workspace, resources)) {
                return 1;
            }
            base::logInfo("Editor", "Smoke icon texture status: hasIconTexture={}", workspace.hasIconTexture);
            workspace.spriteCountTarget = 1024u;

            std::vector<GpuUiPrimitive> uiPrimitives{};
            aru::math::Rect             lastViewportBounds{};
            editor::EditorFrameStats    stats{};
            float                       triangleTime    = 0.0f;
            bool                        needsRecreate   = false;
            uint32_t                    framesCompleted = 0u;

            const auto runFrames = [&](uint32_t count) -> bool {
                uint32_t done    = 0u;
                uint32_t retries = 0u;
                while (done < count) {
                    context.pollEvents();
                    if (needsRecreate) {
                        if (++retries > 4u) {
                            base::logError("Editor", "Exceeded swapchain recreate retries in smoke mode");
                            return false;
                        }
                        swapDesc.desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto recRes = swapchain.recreate(swapDesc); !recRes.has_value()) {
                            base::logError("Editor", "Swapchain recreate failed: {}", recRes.error().format());
                            return false;
                        }
                        if (!ensureUiPipelineFormat(device, swapchain.format(), resources)) {
                            return false;
                        }
                        needsRecreate = false;
                    }

                    if (lastViewportBounds.width >= static_cast<float>(minViewportExtent) &&
                        lastViewportBounds.height >= static_cast<float>(minViewportExtent)) {
                        if (!ensureViewportSize(device, static_cast<uint32_t>(lastViewportBounds.width), static_cast<uint32_t>(lastViewportBounds.height), swapchain.extent(), resources)) {
                            return false;
                        }
                    }

                    constexpr float dt = 1.0f / 60.0f;
                    if (workspace.playing) {
                        triangleTime += dt * workspace.triangleSpeed;
                    }

                    const gfx::Extent2D swapExt = swapchain.extent();
                    stats.fps                = 60.0f;
                    stats.gpuDrawCalls       = workspace.renderGraph.totalDrawCalls();
                    stats.vramAllocatedBytes = device.memoryStats().allocatedBytes;
                    stats.allocationCount    = device.memoryStats().allocationCount;
                    stats.validationErrors   = instance.validationErrorCount();
                    stats.validationWarnings = instance.validationWarningCount();
                    stats.lastHint           = ui.refreshHint();

                    ui.feedEvents(context.events());
                    ui.beginFrame(aru::math::Rect{0.0f, 0.0f, static_cast<float>(swapExt.width), static_cast<float>(swapExt.height)}, dt);
                    const editor::EditorBuildResult built = editor::buildEditorWorkspace(ui, workspace, static_cast<uint64_t>(resources.viewportBindlessIndex), stats);
                    if (built.themeChanged) {
                        applyFontMetrics(ui, fontAtlas);
                    }
                    if (workspace.playing) {
                        ui.requestContinuousRefresh();
                    }
                    ui.endFrame();

                    lastViewportBounds = built.viewport.bounds;
                    const uint32_t uiCmdCount = static_cast<uint32_t>(ui.drawCommands().size());
                    stats.drawCommands        = uiCmdCount;
                    stats.layoutNodes         = ui.layoutNodeCount();

                    expandDrawCommands(ui, resources, fontAtlas, uiPrimitives);
                    const FrameOutcome outcome = renderEditorFrame(device, swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, resources, workspace, triangleTime, uiPrimitives, uiCmdCount, needsRecreate);
                    if (outcome == FrameOutcome::Failed) {
                        return false;
                    }
                    if (frameState.nextTimelineValue > framesCompleted + 1u) {
                        ++done;
                        ++framesCompleted;
                        retries = 0u;
                    }
                }
                return true;
            };

            bool ok = true;

            // 2 frames in Creator mode
            ok = ok && runFrames(2u);

            // 2 frames in Builder mode
            if (ok && !editor::setLayerMode(workspace, editor::EditorLayerMode::Builder).has_value()) {
                base::logError("Editor", "Failed to switch to Builder mode");
                ok = false;
            }
            ok = ok && runFrames(2u);

            // 2 frames in Systems mode exercising theme toggle, undo/redo, target profile, and wireframe pipeline
            if (ok && !editor::setLayerMode(workspace, editor::EditorLayerMode::Systems).has_value()) {
                base::logError("Editor", "Failed to switch to Systems mode");
                ok = false;
            }
            if (ok) {
                const auto wireRes = editor::setDarkTheme(workspace, false);
                const auto undoRes = workspace.commandHistory.undo();
                const auto redoRes = workspace.commandHistory.redo();
                const auto restoreRes = workspace.commandHistory.undo();
                if (!wireRes.has_value() || !undoRes.has_value() || !undoRes.value() ||
                    !redoRes.has_value() || !redoRes.value() || !restoreRes.has_value() || !restoreRes.value() ||
                    !workspace.darkTheme) {
                    base::logError("Editor", "Command history undo/redo verification failed for darkTheme");
                    ok = false;
                }
            }
            if (ok && !editor::setTargetProfile(workspace, editor::TargetBuildProfile::DedicatedVulkan).has_value()) {
                base::logError("Editor", "Failed to switch target profile to DedicatedVulkan");
                ok = false;
            }
            if (ok && resources.wireframeTrianglePipeline.isValid()) {
                if (!editor::setWireframe(workspace, true).has_value()) {
                    base::logError("Editor", "Failed to enable wireframe pipeline in smoke mode");
                    ok = false;
                }
            }
            ok = ok && runFrames(2u);

            // Toggle Sprite2DPass disabled via CommandHistory (1 frame), then undo (1 frame)
            if (ok) {
                const auto  disableRes       = editor::setPassEnabled(workspace, workspace.sprite2dPassId, false);
                const auto* passAfterDisable = workspace.renderGraph.findPass(workspace.sprite2dPassId);
                if (!disableRes.has_value() || passAfterDisable == nullptr || passAfterDisable->enabled) {
                    base::logError("Editor", "Failed to disable Sprite2DPass via setPassEnabled");
                    ok = false;
                }
                else {
                    ok = runFrames(1u);
                }
            }
            if (ok) {
                const auto  undoPassRes   = workspace.commandHistory.undo();
                const auto* passAfterUndo = workspace.renderGraph.findPass(workspace.sprite2dPassId);
                if (!undoPassRes.has_value() || !undoPassRes.value() || passAfterUndo == nullptr || !passAfterUndo->enabled) {
                    base::logError("Editor", "Failed to re-enable Sprite2DPass via CommandHistory::undo");
                    ok = false;
                }
                else {
                    ok = runFrames(1u);
                }
            }

            // Explicit swapchain recreate + 2 more frames
            if (ok) {
                swapDesc.desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                if (const auto recRes = swapchain.recreate(swapDesc); !recRes.has_value()) {
                    base::logError("Editor", "Explicit smoke swapchain recreate failed: {}", recRes.error().format());
                    ok = false;
                }
                else if (!ensureUiPipelineFormat(device, swapchain.format(), resources)) {
                    ok = false;
                }
                else {
                    needsRecreate = false;
                    ok            = runFrames(2u);
                }
            }

            static_cast<void>(device.waitIdle());
            const bool wireframeSupported = resources.wireframeTrianglePipeline.isValid();
            destroyEditorResources(device, resources);

            if (!verifyCleanShutdown(device, instance)) {
                ok = false;
            }

            if (ok) {
                const gfx::MemoryStats finalStats = device.memoryStats();
                base::logInfo(
                    "Editor",
                    "Phase 6A Editor smoke passed (gpu='{}', font={}, hasIconTexture={}, spriteCountTarget={}, frames={}, totalDrawCalls={}, wireframeSupported={}, images={}, samplers={}, pipelines={}, shaders={}, buffers={}, bindless={}, allocations={}, valErrors={}, valWarnings={})",
                    adapterInfo.name,
                    fontAtlas.isTtf ? "TTF" : "Bitmap8x16",
                    workspace.hasIconTexture,
                    workspace.spriteCountTarget,
                    framesCompleted,
                    workspace.renderGraph.totalDrawCalls(),
                    wireframeSupported,
                    device.imageCount(),
                    device.samplerCount(),
                    device.pipelineCount(),
                    device.shaderCount(),
                    device.bufferCount(),
                    device.bindlessTextureCount(),
                    finalStats.allocationCount,
                    instance.validationErrorCount(),
                    instance.validationWarningCount()
                );
            }
            else {
                exitCode = 1;
            }
        }

        window.requestClose();
        static_cast<void>(context.destroyWindow(window.id()));
        return exitCode;
    }

    [[nodiscard]] int runInteractiveMode() {
        namespace base   = aru::base;
        namespace win    = aru::windowing;
        namespace gfx    = aru::graphics;
        namespace uiNs   = aru::ui;
        namespace editor = aru::editor;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Editor", "Failed to create windowing context: {}", contextResult.error().format());
            return 1;
        }
        win::handle::Context context{*contextResult.value()};

        const base::Flags<win::WindowFlag> windowFlags = win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi}));
        const win::WindowDesc              winDesc{
            .title  = "Arunimesta Editor — Phase 5D",
            .extent = win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };
        auto windowResult = context.createWindow(winDesc);
        if (!windowResult.has_value()) {
            base::logError("Editor", "Failed to create editor window: {}", windowResult.error().format());
            return 1;
        }
        win::handle::Window window = windowResult.value();

        const aru::editor_app::LoadedFontAtlas fontAtlas = aru::editor_app::loadEditorFontAtlas(16.0f);

        auto uiContextResult = uiNs::createUiContext(uiNs::darkDefaultTheme());
        if (!uiContextResult.has_value()) {
            base::logError("Editor", "Failed to create UI context: {}", uiContextResult.error().format());
            return 1;
        }
        uiNs::handle::UiContext ui{*uiContextResult.value()};
        applyFontMetrics(ui, fontAtlas);

        editor::EditorWorkspaceState workspace{};
        if (const auto initRes = editor::initEditorWorkspace(workspace); !initRes.has_value()) {
            base::logError("Editor", "Failed to initialize editor workspace: {}", initRes.error().format());
            return 1;
        }

        int exitCode = 0;
        {
            auto instanceResult = gfx::createInstance(gfx::InstanceDesc{.applicationName = "Arunimesta Editor"});
            if (!instanceResult.has_value()) {
                base::logError("Editor", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }
            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Editor", "Failed to create surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Editor", "Failed to select GPU adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::AdapterInfo& adapterInfo = adapterResult.value().info();

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = adapterInfo.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Editor", "Failed to create device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto gfxQueueRes = device.graphicsQueue();
            auto prsQueueRes = device.presentQueue();
            if (!gfxQueueRes.has_value() || !prsQueueRes.has_value()) {
                base::logError("Editor", "Failed to acquire graphics/present queues");
                return 1;
            }
            gfx::handle::Queue graphicsQueue = gfxQueueRes.value();
            gfx::handle::Queue presentQueue  = prsQueueRes.value();

            gfx::SwapchainDesc swapDesc{
                .desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapResult = device.createSwapchain(surface, swapDesc);
            if (!swapResult.has_value()) {
                base::logError("Editor", "Failed to create swapchain: {}", swapResult.error().format());
                return 1;
            }
            gfx::handle::Swapchain swapchain = swapResult.value();

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Editor", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            gfx::handle::TimelineSemaphore frameTimeline = timelineResult.value();

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            EditorGpuResources resources{};
            if (!initEditorResources(device, swapchain.format(), swapchain.extent(), fontAtlas, workspace, resources)) {
                return 1;
            }

            base::logInfo("Editor", "Interactive editor ready (gpu='{}', hasIconTexture={}, validation={})", adapterInfo.name, workspace.hasIconTexture, instance.isValidationActive());

            std::vector<GpuUiPrimitive> uiPrimitives{};
            aru::math::Rect             lastViewportBounds{};
            editor::EditorFrameStats    stats{};
            float                       triangleTime  = 0.0f;
            bool                        needsRecreate = false;
            auto                        lastTime      = std::chrono::steady_clock::now();

            while (!window.shouldClose()) {
                const auto frameStart = std::chrono::steady_clock::now();

                const uiNs::UiRefreshMode refreshMode = ui.refreshMode();
                if (refreshMode == uiNs::UiRefreshMode::Auto && !workspace.playing && ui.refreshHint() == uiNs::FrameRefreshHint::Idle) {
                    context.waitEvents(250u);
                }
                else {
                    context.pollEvents();
                }

                if (window.shouldClose()) {
                    break;
                }

                const win::WindowExtent winExt = window.extent();
                if (window.isMinimized() || winExt.width == 0u || winExt.height == 0u) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                    context.waitEvents(50u);
                    lastTime = std::chrono::steady_clock::now();
                    continue;
                }

                if (needsRecreate || winExt.width != swapchain.extent().width || winExt.height != swapchain.extent().height) {
                    swapDesc.desiredExtent = gfx::Extent2D{.width = winExt.width, .height = winExt.height};
                    if (const auto recRes = swapchain.recreate(swapDesc); !recRes.has_value()) {
                        base::logError("Editor", "Swapchain recreate failed: {}", recRes.error().format());
                        exitCode = 1;
                        break;
                    }
                    if (!ensureUiPipelineFormat(device, swapchain.format(), resources)) {
                        exitCode = 1;
                        break;
                    }
                    needsRecreate = false;
                }

                if (lastViewportBounds.width >= static_cast<float>(minViewportExtent) &&
                    lastViewportBounds.height >= static_cast<float>(minViewportExtent)) {
                    if (!ensureViewportSize(device, static_cast<uint32_t>(lastViewportBounds.width), static_cast<uint32_t>(lastViewportBounds.height), swapchain.extent(), resources)) {
                        exitCode = 1;
                        break;
                    }
                }

                const auto  now          = std::chrono::steady_clock::now();
                const float rawDelta     = std::chrono::duration<float>(now - lastTime).count();
                const float deltaSeconds = std::clamp(rawDelta, 0.0f, 0.1f);
                lastTime                 = now;

                if (workspace.playing) {
                    triangleTime += deltaSeconds * workspace.triangleSpeed;
                }

                const gfx::Extent2D swapExt = swapchain.extent();
                const gfx::MemoryStats memStats = device.memoryStats();
                stats.fps                = (rawDelta > 0.0001f) ? (1.0f / rawDelta) : 0.0f;
                stats.gpuDrawCalls       = workspace.renderGraph.totalDrawCalls();
                stats.vramAllocatedBytes = memStats.allocatedBytes;
                stats.allocationCount    = memStats.allocationCount;
                stats.validationErrors   = instance.validationErrorCount();
                stats.validationWarnings = instance.validationWarningCount();
                stats.lastHint           = ui.refreshHint();

                if (resources.viewportExtent.width > 0u && resources.viewportExtent.height > 0u) {
                    workspace.camera2D.viewportSize = {static_cast<float>(resources.viewportExtent.width), static_cast<float>(resources.viewportExtent.height)};
                }

                ui.feedEvents(context.events());
                ui.beginFrame(aru::math::Rect{0.0f, 0.0f, static_cast<float>(swapExt.width), static_cast<float>(swapExt.height)}, deltaSeconds);
                const editor::EditorBuildResult built = editor::buildEditorWorkspace(ui, workspace, static_cast<uint64_t>(resources.viewportBindlessIndex), stats);
                if (built.viewport.hovered) {
                    const win::InputState& in      = ui.input();
                    const float            scrollY = in.scrollDeltaY();
                    if (scrollY != 0.0f) {
                        workspace.camera2D.zoomAt((scrollY > 0.0f) ? 1.12f : 0.89f, built.viewport.localMousePos);
                    }
                    if (in.isMouseButtonDown(win::MouseButton::Right) || in.isMouseButtonDown(win::MouseButton::Middle)) {
                        const float dx = static_cast<float>(in.mouseDeltaX());
                        const float dy = static_cast<float>(in.mouseDeltaY());
                        if (dx != 0.0f || dy != 0.0f) {
                            workspace.camera2D.panByScreenDelta({dx, dy});
                        }
                    }
                }
                if (built.themeChanged) {
                    applyFontMetrics(ui, fontAtlas);
                }
                if (built.requestExit) {
                    window.requestClose();
                }
                if (workspace.playing) {
                    ui.requestContinuousRefresh();
                }
                ui.endFrame();

                lastViewportBounds        = built.viewport.bounds;
                const uint32_t uiCmdCount = static_cast<uint32_t>(ui.drawCommands().size());
                stats.drawCommands        = uiCmdCount;
                stats.layoutNodes         = ui.layoutNodeCount();

                expandDrawCommands(ui, resources, fontAtlas, uiPrimitives);
                const FrameOutcome outcome = renderEditorFrame(device, swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, resources, workspace, triangleTime, uiPrimitives, uiCmdCount, needsRecreate);
                if (outcome == FrameOutcome::Failed) {
                    exitCode = 1;
                    break;
                }

                if (refreshMode == uiNs::UiRefreshMode::PowerSaver) {
                    constexpr auto targetFrameTime = std::chrono::microseconds(16667);
                    std::this_thread::sleep_until(frameStart + targetFrameTime);
                }
            }

            static_cast<void>(device.waitIdle());
            destroyEditorResources(device, resources);

            if (!verifyCleanShutdown(device, instance)) {
                exitCode = 1;
            }
        }

        static_cast<void>(context.destroyWindow(window.id()));
        return exitCode;
    }
}

int main(int argc, char** argv) {
    bool smokeMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view{argv[i]} == "--smoke") {
            smokeMode = true;
            break;
        }
    }

    return smokeMode ? runSmokeMode() : runInteractiveMode();
}
