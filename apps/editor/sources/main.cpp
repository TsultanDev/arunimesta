#include "font8x16.hpp"
#include "font_ttf.hpp"
#include "png_exporter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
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
import aru.engine;
import aru.ui;
import aru.editor;

#include "process_launcher.hpp"
#include "shader_compiler.hpp"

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
        uint32_t outputIsSrgb{0u};
        uint32_t pad0{0u};
        uint32_t pad1{0u};
        uint32_t pad2{0u};
    };
    static_assert(sizeof(UiPushConstants) == 32u);

    [[nodiscard]] constexpr bool isSrgbSwapchainFormat(aru::graphics::Format fmt) noexcept {
        return fmt == aru::graphics::Format::B8G8R8A8Srgb || fmt == aru::graphics::Format::R8G8B8A8Srgb;
    }

    [[nodiscard]] float srgbChannelToLinear(float c) noexcept {
        const float clamped = std::clamp(c, 0.0f, 1.0f);
        return (clamped <= 0.04045f) ? (clamped / 12.92f) : std::pow((clamped + 0.055f) / 1.055f, 2.4f);
    }

    struct FrameSyncState {
        std::vector<aru::graphics::CommandPoolHandle>     commandPools{};
        std::vector<aru::graphics::CommandBufferHandle>   commandBuffers{};
        std::vector<aru::graphics::BinarySemaphoreHandle> acquireSemaphores{};
        std::array<uint64_t, maxFramesInFlight>           slotTimelineValues{0u, 0u};
        uint64_t                                          nextTimelineValue{1u};
        uint32_t                                          slot{0u};
    };

    struct EditorGpuResources {
        std::array<aru::graphics::ImageHandle, 3>              fontAtlases{};
        aru::graphics::SamplerHandle                           fontSampler{};
        std::array<uint32_t, 3>                                fontBindlessIndices{
            aru::graphics::invalid_bindless_index,
            aru::graphics::invalid_bindless_index,
            aru::graphics::invalid_bindless_index
        };

        aru::graphics::ImageHandle                             viewportImage{};
        aru::graphics::ImageHandle                             viewportDepthImage{};
        aru::graphics::Extent2D                                viewportExtent{};
        aru::graphics::SamplerHandle                           viewportSampler{};
        uint32_t                                               viewportBindlessIndex{aru::graphics::invalid_bindless_index};

        aru::graphics::PipelineHandle                          uiPipeline{};
        aru::graphics::Format                                  uiPipelineFormat{aru::graphics::Format::Unknown};

        aru::render3d::Renderer3DHandle                        renderer3dOwner{};
        aru::render3d::GpuMesh                                 pyramidMesh{};
        aru::render3d::GpuMesh                                 cubeMesh{};
        aru::render3d::GpuMesh                                 sphereMesh{};
        aru::render3d::GpuMesh                                 planeMesh{};

        aru::render2d::SpriteBatchHandle                       spriteBatchOwner{};
        aru::render2d::Texture2D                               iconTexture{};
        aru::graphics::SamplerHandle                           customSpriteSampler{};
        aru::render2d::Texture2D                               customSpriteTexture{};

        std::array<aru::graphics::BufferHandle, maxFramesInFlight> uiPrimitiveBuffers{};
        std::array<uint64_t, maxFramesInFlight>                    uiPrimitiveAddresses{0u, 0u};
        std::array<size_t, maxFramesInFlight>                      uiPrimitiveCapacities{0u, 0u};
    };

    struct ShaderWatchSpec {
        std::string_view name{};
        bool             usesBindless{false};
    };

    inline constexpr std::array<ShaderWatchSpec, 5> kEditorShaderSpecs{
        ShaderWatchSpec{.name = "mesh3d.slang", .usesBindless = false},
        ShaderWatchSpec{.name = "grid3d.slang", .usesBindless = false},
        ShaderWatchSpec{.name = "gizmo3d.slang", .usesBindless = false},
        ShaderWatchSpec{.name = "sprite2d.slang", .usesBindless = true},
        ShaderWatchSpec{.name = "ui.slang", .usesBindless = true}
    };

    [[nodiscard]] std::string_view slangcExecutablePath() noexcept {
#if defined(ARU_SLANGC_EXECUTABLE)
        return ARU_SLANGC_EXECUTABLE;
#else
        return "slangc";
#endif
    }

    [[nodiscard]] std::string shaderSourcePath(std::string_view fileName) {
#if defined(ARU_SHADERS_SOURCE_DIR)
        return std::string{ARU_SHADERS_SOURCE_DIR} + "/" + std::string{fileName};
#else
        return std::string{"shaders/"} + std::string{fileName};
#endif
    }

    [[nodiscard]] std::string tempShaderSpvPath(std::string_view fileName) {
        const char*       tempEnv = std::getenv("TEMP");
        const std::string baseDir = (tempEnv != nullptr && tempEnv[0] != '\0') ? std::string{tempEnv} : std::string{"."};
        return baseDir + "/aru_hot_" + std::string{fileName} + ".spv";
    }

    [[nodiscard]] bool syncCustomSpriteTexture(
        aru::graphics::Device&          device,
        aru::editor::SpritePixelCanvas& canvas,
        EditorGpuResources&             resources
    ) {
        namespace base     = aru::base;
        namespace gfx      = aru::graphics;
        namespace render2d = aru::render2d;

        if (!resources.customSpriteSampler.isValid() || canvas.width == 0u || canvas.height == 0u) {
            return false;
        }
        const std::span<const std::byte> bytes = canvas.byteSpan();
        const size_t expectedBytes = static_cast<size_t>(canvas.width) * static_cast<size_t>(canvas.height) * 4u;
        if (bytes.size() != expectedBytes) {
            return false;
        }

        const bool needRecreate = !resources.customSpriteTexture.isValid() ||
            resources.customSpriteTexture.extent.width != canvas.width ||
            resources.customSpriteTexture.extent.height != canvas.height;
        if (needRecreate) {
            if (const auto waitRes = device.waitIdle(); !waitRes.has_value()) {
                base::logError("Editor", "device.waitIdle failed before custom sprite recreate: {}", waitRes.error().format());
                return false;
            }
            render2d::destroyTexture2D(device, resources.customSpriteTexture);

            render2d::DecodedImage decoded{};
            decoded.width  = canvas.width;
            decoded.height = canvas.height;
            decoded.rgba8_pixels.assign(bytes.begin(), bytes.end());

            auto texRes = render2d::createTexture2D(device, resources.customSpriteSampler, decoded);
            if (!texRes.has_value()) {
                base::logError("Editor", "Failed to create custom sprite texture ({}x{}): {}", canvas.width, canvas.height, texRes.error().format());
                return false;
            }
            resources.customSpriteTexture = texRes.value();
            canvas.gpuDirty               = false;
            return true;
        }

        if (canvas.gpuDirty) {
            if (const auto waitRes = device.waitIdle(); !waitRes.has_value()) {
                base::logError("Editor", "device.waitIdle failed before custom sprite upload: {}", waitRes.error().format());
                return false;
            }
            if (const auto uploadRes = device.uploadImageData(resources.customSpriteTexture.image, bytes, gfx::ImageLayout::ShaderReadOnly); !uploadRes.has_value()) {
                base::logError("Editor", "Failed to upload custom sprite pixels: {}", uploadRes.error().format());
                return false;
            }
            canvas.gpuDirty = false;
        }
        return true;
    }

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

    [[nodiscard]] bool initFrameSyncState(aru::graphics::Device& device, FrameSyncState& frameState) {
        frameState.commandPools.reserve(maxFramesInFlight);
        frameState.commandBuffers.reserve(maxFramesInFlight);
        frameState.acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            if (!poolResult.has_value()) {
                aru::base::logError("Editor", "Failed to create command pool {}: {}", i, poolResult.error().format());
                return false;
            }
            frameState.commandPools.push_back(std::move(poolResult.value()));

            auto cmdResult = frameState.commandPools.back()->allocateCommandBuffer();
            if (!cmdResult.has_value()) {
                aru::base::logError("Editor", "Failed to allocate command buffer {}: {}", i, cmdResult.error().format());
                return false;
            }
            frameState.commandBuffers.push_back(std::move(cmdResult.value()));

            auto semResult = device.createBinarySemaphore();
            if (!semResult.has_value()) {
                aru::base::logError("Editor", "Failed to create acquire semaphore {}: {}", i, semResult.error().format());
                return false;
            }
            frameState.acquireSemaphores.push_back(std::move(semResult.value()));
        }

        return true;
    }

    [[nodiscard]] aru::base::Result<aru::graphics::PipelineHandle> createUiPipeline(
        aru::graphics::Device&      device,
        aru::graphics::ShaderHandle shader,
        aru::graphics::Format       colorFormat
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
            .vertex_stage             = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entry_point = "vsMain"},
            .fragment_stage           = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entry_point = "fsMain"},
            .color_attachment_formats = std::span{colorFormats},
            .depth_attachment_format  = gfx::Format::Unknown,
            .push_constant_ranges     = std::span{pushConstants},
            .topology                 = gfx::PrimitiveTopology::TriangleList,
            .polygon_mode             = gfx::PolygonMode::Fill,
            .cull_mode                = gfx::CullMode::None,
            .front_face               = gfx::FrontFace::CounterClockwise,
            .blend_mode               = gfx::BlendMode::AlphaBlend,
            .use_bindless_textures    = true
        };

        return device.createGraphicsPipeline(desc);
    }

    [[nodiscard]] bool createViewportTarget(
        aru::graphics::Device&  device,
        aru::graphics::Extent2D extent,
        EditorGpuResources&     resources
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

        const auto depthResult = device.createImage(gfx::ImageDesc{
            .extent = extent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        if (!depthResult.has_value()) {
            base::logError("Editor", "Failed to create offscreen viewport depth image ({}x{}): {}", extent.width, extent.height, depthResult.error().format());
            static_cast<void>(device.destroyImage(imgResult.value()));
            return false;
        }

        const auto slotResult = device.registerBindlessTexture(imgResult.value(), resources.viewportSampler);
        if (!slotResult.has_value()) {
            base::logError("Editor", "Failed to register offscreen viewport bindless texture: {}", slotResult.error().format());
            static_cast<void>(device.destroyImage(depthResult.value()));
            static_cast<void>(device.destroyImage(imgResult.value()));
            return false;
        }

        resources.viewportImage         = imgResult.value();
        resources.viewportDepthImage    = depthResult.value();
        resources.viewportExtent        = extent;
        resources.viewportBindlessIndex = slotResult.value();
        return true;
    }

    void destroyViewportTarget(aru::graphics::Device& device, EditorGpuResources& resources) noexcept {
        if (resources.viewportBindlessIndex != aru::graphics::invalid_bindless_index) {
            static_cast<void>(device.unregisterBindlessTexture(resources.viewportBindlessIndex));
            resources.viewportBindlessIndex = aru::graphics::invalid_bindless_index;
        }
        if (resources.viewportDepthImage.isValid()) {
            static_cast<void>(device.destroyImage(resources.viewportDepthImage));
            resources.viewportDepthImage = {};
        }
        if (resources.viewportImage.isValid()) {
            static_cast<void>(device.destroyImage(resources.viewportImage));
            resources.viewportImage = {};
        }
        resources.viewportExtent = {};
    }

    [[nodiscard]] bool ensureViewportSize(
        aru::graphics::Device&  device,
        uint32_t                desiredWidth,
        uint32_t                desiredHeight,
        aru::graphics::Extent2D swapchainExtent,
        EditorGpuResources&     resources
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
        aru::graphics::Device& device,
        uint32_t               slot,
        size_t                 requiredCount,
        EditorGpuResources&    resources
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
            .size                = static_cast<uint64_t>(newCapacity * sizeof(GpuUiPrimitive)),
            .usage               = usage,
            .memory_usage        = gfx::MemoryUsage::CpuToGpu,
            .persistently_mapped = true
        });
        if (!bufResult.has_value()) {
            base::logError("Editor", "Failed to create UI primitive buffer (cap={}): {}", newCapacity, bufResult.error().format());
            return false;
        }

        const auto infoResult = device.bufferInfo(bufResult.value());
        if (!infoResult.has_value() || infoResult.value().device_address == 0u) {
            base::logError("Editor", "Failed to query device address for UI primitive buffer");
            static_cast<void>(device.destroyBuffer(bufResult.value()));
            return false;
        }

        if (resources.uiPrimitiveBuffers[slot].isValid()) {
            static_cast<void>(device.destroyBuffer(resources.uiPrimitiveBuffers[slot]));
        }

        resources.uiPrimitiveBuffers[slot]    = bufResult.value();
        resources.uiPrimitiveAddresses[slot]  = infoResult.value().device_address;
        resources.uiPrimitiveCapacities[slot] = newCapacity;
        return true;
    }

    void destroyEditorResources(aru::graphics::Device& device, EditorGpuResources& resources) noexcept {
        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            if (resources.uiPrimitiveBuffers[i].isValid()) {
                static_cast<void>(device.destroyBuffer(resources.uiPrimitiveBuffers[i]));
                resources.uiPrimitiveBuffers[i]    = {};
                resources.uiPrimitiveAddresses[i]  = 0u;
                resources.uiPrimitiveCapacities[i] = 0u;
            }
        }

        if (resources.uiPipeline.isValid()) {
            static_cast<void>(device.destroyPipeline(resources.uiPipeline));
            resources.uiPipeline = {};
        }
        resources.uiPipelineFormat = aru::graphics::Format::Unknown;

        aru::render3d::destroyMesh(device, resources.planeMesh);
        aru::render3d::destroyMesh(device, resources.sphereMesh);
        aru::render3d::destroyMesh(device, resources.cubeMesh);
        aru::render3d::destroyMesh(device, resources.pyramidMesh);
        if (resources.renderer3dOwner) {
            resources.renderer3dOwner->destroy(device);
            resources.renderer3dOwner.reset();
        }

        if (resources.spriteBatchOwner) {
            resources.spriteBatchOwner->destroy(device);
            resources.spriteBatchOwner.reset();
        }
        aru::render2d::destroyTexture2D(device, resources.customSpriteTexture);
        if (resources.customSpriteSampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.customSpriteSampler));
            resources.customSpriteSampler = {};
        }
        aru::render2d::destroyTexture2D(device, resources.iconTexture);

        destroyViewportTarget(device, resources);

        if (resources.viewportSampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.viewportSampler));
            resources.viewportSampler = {};
        }

        for (size_t i = 0u; i < resources.fontAtlases.size(); ++i) {
            if (resources.fontBindlessIndices[i] != aru::graphics::invalid_bindless_index) {
                static_cast<void>(device.unregisterBindlessTexture(resources.fontBindlessIndices[i]));
                resources.fontBindlessIndices[i] = aru::graphics::invalid_bindless_index;
            }
            if (resources.fontAtlases[i].isValid()) {
                static_cast<void>(device.destroyImage(resources.fontAtlases[i]));
                resources.fontAtlases[i] = {};
            }
        }
        if (resources.fontSampler.isValid()) {
            static_cast<void>(device.destroySampler(resources.fontSampler));
            resources.fontSampler = {};
        }
    }

    [[nodiscard]] constexpr size_t fontStyleIndex(aru::ui::UiFontStyle style) noexcept {
        switch (style) {
            case aru::ui::UiFontStyle::Heading:
                return 1u;
            case aru::ui::UiFontStyle::MonoSmall:
                return 2u;
            case aru::ui::UiFontStyle::Body:
            default:
                return 0u;
        }
    }

    [[nodiscard]] constexpr const aru::editor_app::LoadedFontAtlas& selectFontAtlas(
        const aru::editor_app::EditorFontSet& fontSet,
        aru::ui::UiFontStyle                  style
    ) noexcept {
        switch (style) {
            case aru::ui::UiFontStyle::Heading:
                return fontSet.heading;
            case aru::ui::UiFontStyle::MonoSmall:
                return fontSet.monoSmall;
            case aru::ui::UiFontStyle::Body:
            default:
                return fontSet.body;
        }
    }

    void applyFontMetrics(
        aru::ui::handle::UiContext&           ui,
        const aru::editor_app::EditorFontSet& fontSet
    ) {
        aru::ui::ThemeTokens theme = ui.theme();
        const auto           configure = [](aru::ui::TextMetrics& metrics, const aru::editor_app::LoadedFontAtlas& atlas) noexcept {
            metrics.charWidth       = atlas.charWidth;
            metrics.lineHeight      = atlas.lineHeight;
            metrics.asciiAdvances   = atlas.asciiAdvances;
            metrics.useProportional = atlas.isTtf;
        };
        configure(theme.fontUiBody, fontSet.body);
        configure(theme.fontUiHeading, fontSet.heading);
        configure(theme.fontMono, fontSet.monoSmall);
        configure(theme.fontUiSm, fontSet.monoSmall);
        ui.setTheme(theme);
    }

    void applyEditorWindowIcon(aru::windowing::Window& window) {
        namespace base     = aru::base;
        namespace render2d = aru::render2d;

        base::Result<render2d::DecodedImage> decodedRes = base::makeUnexpected(
            base::ErrorCode::NotFound,
            "Window icon not loaded."
        );
        std::string usedPath{};

#if defined(ARU_ASSETS_DIR)
        usedPath   = std::string{ARU_ASSETS_DIR} + "/icon.png";
        decodedRes = render2d::decodeImageFile(usedPath);
#endif
        if (!decodedRes.has_value()) {
            usedPath   = "assets/icon.png";
            decodedRes = render2d::decodeImageFile(usedPath);
        }
        if (!decodedRes.has_value()) {
            base::logWarn("Editor", "Failed to load window icon '{}': {}", usedPath, decodedRes.error().format());
            return;
        }
        if (const auto setRes = window.setIconRgba8(decodedRes->width, decodedRes->height, decodedRes->rgba8_pixels); !setRes.has_value()) {
            base::logWarn("Editor", "Failed to apply window icon from '{}': {}", usedPath, setRes.error().format());
            return;
        }
        base::logInfo("Editor", "Window icon applied from '{}' ({}x{})", usedPath, decodedRes->width, decodedRes->height);
    }

    [[nodiscard]] aru::base::Result<aru::render2d::Texture2D> loadEditorIconTexture(
        aru::graphics::Device&       device,
        aru::graphics::SamplerHandle sampler,
        bool&                        outHasIconTexture
    ) {
        namespace base     = aru::base;
        namespace render2d = aru::render2d;

#if defined(ARU_ASSETS_DIR)
        const std::string configuredPath = std::string{ARU_ASSETS_DIR} + "/icon.png";
        auto              iconRes        = render2d::loadTexture2D(device, sampler, configuredPath);
        if (iconRes.has_value()) {
            outHasIconTexture = true;
            base::logInfo("Editor", "Icon texture loaded from '{}' ({}x{}, bindless={})", configuredPath, iconRes->extent.width, iconRes->extent.height, iconRes->bindless_index);
            return iconRes;
        }
#endif
        const std::string fallbackPath = "assets/icon.png";
        auto              relRes       = render2d::loadTexture2D(device, sampler, fallbackPath);
        if (relRes.has_value()) {
            outHasIconTexture = true;
            base::logInfo("Editor", "Icon texture loaded from '{}' ({}x{}, bindless={})", fallbackPath, relRes->extent.width, relRes->extent.height, relRes->bindless_index);
            return relRes;
        }

        outHasIconTexture = false;
        base::logWarn("Editor", "Failed to load icon.png ({}); falling back to 64x64 checkerboard texture", relRes.error().format());
        return render2d::createTexture2D(device, sampler, render2d::makeCheckerboardImage(64u, 64u));
    }

    [[nodiscard]] bool initEditorResources(
        aru::graphics::Device&                device,
        aru::graphics::Format                 swapchainFormat,
        aru::graphics::Extent2D               swapchainExtent,
        const aru::editor_app::EditorFontSet& fontSet,
        aru::editor::EditorWorkspaceState&    workspace,
        EditorGpuResources&                   resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        // 1. 3-scale font atlases & samplers
        const bool anyTtf = fontSet.body.isTtf || fontSet.heading.isTtf || fontSet.monoSmall.isTtf;
        const gfx::FilterMode fontFilter = anyTtf ? gfx::FilterMode::Linear : gfx::FilterMode::Nearest;
        const auto fontSamplerResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = fontFilter,
            .mag_filter = fontFilter,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        if (!fontSamplerResult.has_value()) {
            base::logError("Editor", "Failed to create font sampler: {}", fontSamplerResult.error().format());
            return false;
        }
        resources.fontSampler = fontSamplerResult.value();

        constexpr std::array<std::string_view, 3> fontLabels{"Body", "Heading", "MonoSmall"};
        const std::array<const aru::editor_app::LoadedFontAtlas*, 3> atlases{
            &fontSet.body,
            &fontSet.heading,
            &fontSet.monoSmall
        };
        const base::Flags<gfx::ImageUsageFlag> fontUsage = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::Sampled} | gfx::ImageUsageFlag::TransferDst;

        for (size_t i = 0u; i < atlases.size(); ++i) {
            const aru::editor_app::LoadedFontAtlas& atlas = *atlases[i];
            base::logInfo(
                "Editor",
                "Font atlas [{}] loaded: font={} ({}x{}) px={:.1f} lineHeight={:.1f} ascent={:.1f}",
                fontLabels[i],
                atlas.isTtf ? "TTF" : "Bitmap8x16",
                atlas.width,
                atlas.height,
                atlas.pixelHeight,
                atlas.lineHeight,
                atlas.ascent
            );

            const auto fontImgResult = device.createImage(gfx::ImageDesc{
                .extent = gfx::Extent2D{.width = atlas.width, .height = atlas.height},
                .format = gfx::Format::R8G8B8A8Unorm,
                .usage  = fontUsage
            });
            if (!fontImgResult.has_value()) {
                base::logError("Editor", "Failed to create font atlas [{}] image: {}", fontLabels[i], fontImgResult.error().format());
                destroyEditorResources(device, resources);
                return false;
            }
            resources.fontAtlases[i] = fontImgResult.value();

            if (const auto uploadResult = device.uploadImageData(resources.fontAtlases[i], atlas.rgba8Pixels, gfx::ImageLayout::ShaderReadOnly); !uploadResult.has_value()) {
                base::logError("Editor", "Failed to upload font atlas [{}] pixels: {}", fontLabels[i], uploadResult.error().format());
                destroyEditorResources(device, resources);
                return false;
            }

            const auto fontBindlessResult = device.registerBindlessTexture(resources.fontAtlases[i], resources.fontSampler);
            if (!fontBindlessResult.has_value()) {
                base::logError("Editor", "Failed to register font atlas [{}] bindless slot: {}", fontLabels[i], fontBindlessResult.error().format());
                destroyEditorResources(device, resources);
                return false;
            }
            resources.fontBindlessIndices[i] = fontBindlessResult.value();
        }

        const auto viewportSamplerResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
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

        // 3. UI primitive buffers (per frame-in-flight)
        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            if (!ensureUiPrimitiveCapacity(device, i, initialUiPrimitiveCapacity, resources)) {
                destroyEditorResources(device, resources);
                return false;
            }
        }

        // 4. UI shader & pipeline (destroy shader module immediately after pipeline creation)
        const std::vector<uint32_t> uiSpirv = loadShaderSpirv("ui.spv");
        if (uiSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled ui.spv");
            destroyEditorResources(device, resources);
            return false;
        }
        const auto uiShaderResult = device.createShader(gfx::ShaderDesc{.spirv_words = std::span{uiSpirv}});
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

        // 5. Renderer3D & procedural 3D meshes
        const std::vector<uint32_t> meshSpirv  = loadShaderSpirv("mesh3d.spv");
        const std::vector<uint32_t> gridSpirv  = loadShaderSpirv("grid3d.spv");
        const std::vector<uint32_t> gizmoSpirv = loadShaderSpirv("gizmo3d.spv");
        if (meshSpirv.empty() || gridSpirv.empty() || gizmoSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled 3D shaders (mesh3d.spv, grid3d.spv, gizmo3d.spv)");
            destroyEditorResources(device, resources);
            return false;
        }
        auto renderer3dRes = aru::render3d::createRenderer3D(device, aru::render3d::Renderer3DDesc{
            .color_format         = gfx::Format::R8G8B8A8Unorm,
            .depth_format         = gfx::Format::D32Sfloat,
            .mesh_spirv_words     = std::span{meshSpirv},
            .grid_spirv_words     = std::span{gridSpirv},
            .gizmo_spirv_words    = std::span{gizmoSpirv},
            .max_frames_in_flight = maxFramesInFlight
        });
        if (!renderer3dRes.has_value()) {
            base::logError("Editor", "Failed to create Renderer3D: {}", renderer3dRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.renderer3dOwner = std::move(renderer3dRes.value());

        auto pyramidRes = aru::render3d::uploadMesh(device, aru::render3d::makePyramidMesh(1.4f, 1.6f));
        if (!pyramidRes.has_value()) {
            base::logError("Editor", "Failed to upload pyramid mesh: {}", pyramidRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.pyramidMesh = pyramidRes.value();

        auto cubeRes = aru::render3d::uploadMesh(device, aru::render3d::makeCubeMesh(1.0f, {0.32f, 0.36f, 0.45f, 1.0f}));
        if (!cubeRes.has_value()) {
            base::logError("Editor", "Failed to upload pedestal cube mesh: {}", cubeRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.cubeMesh = cubeRes.value();

        auto sphereRes = aru::render3d::uploadMesh(device, aru::render3d::makeUvSphereMesh(0.32f, 16u, 24u, {0.95f, 0.68f, 0.28f, 1.0f}));
        if (!sphereRes.has_value()) {
            base::logError("Editor", "Failed to upload orbit sphere mesh: {}", sphereRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.sphereMesh = sphereRes.value();

        auto planeRes = aru::render3d::uploadMesh(device, aru::render3d::makePlaneMesh(2.0f, 2.0f));
        if (!planeRes.has_value()) {
            base::logError("Editor", "Failed to upload plane mesh: {}", planeRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.planeMesh = planeRes.value();

        // 6. Sprite2D icon texture, custom micro-editor sprite texture & batch
        auto iconRes = loadEditorIconTexture(device, resources.viewportSampler, workspace.hasIconTexture);
        if (!iconRes.has_value()) {
            base::logError("Editor", "Failed to create editor icon texture: {}", iconRes.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.iconTexture = iconRes.value();

        const auto customSpriteSamplerResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Nearest,
            .mag_filter = gfx::FilterMode::Nearest,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        if (!customSpriteSamplerResult.has_value()) {
            base::logError("Editor", "Failed to create custom sprite sampler: {}", customSpriteSamplerResult.error().format());
            destroyEditorResources(device, resources);
            return false;
        }
        resources.customSpriteSampler = customSpriteSamplerResult.value();

        if (!syncCustomSpriteTexture(device, workspace.spriteCanvas, resources)) {
            destroyEditorResources(device, resources);
            return false;
        }

        const std::vector<uint32_t> spriteSpirv = loadShaderSpirv("sprite2d.spv");
        if (spriteSpirv.empty()) {
            base::logError("Editor", "Failed to load compiled sprite2d.spv");
            destroyEditorResources(device, resources);
            return false;
        }
        auto batchRes = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
            .color_format            = gfx::Format::R8G8B8A8Unorm,
            .shader_spirv_words      = std::span{spriteSpirv},
            .max_frames_in_flight    = maxFramesInFlight,
            .initial_sprite_capacity = 1024u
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
        aru::graphics::Device& device,
        aru::graphics::Format  newFormat,
        EditorGpuResources&    resources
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
        const auto uiShaderResult = device.createShader(aru::graphics::ShaderDesc{.spirv_words = std::span{uiSpirv}});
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

    [[nodiscard]] aru::base::Result<void> reloadUiPipeline(
        aru::graphics::Device&                  device,
        std::span<const uint32_t>               uiSpirvWords,
        aru::graphics::Format                   colorFormat,
        const aru::graphics::TimelineSemaphore& retireTimeline,
        uint64_t                                retireValue,
        EditorGpuResources&                     resources
    ) {
        namespace gfx = aru::graphics;
        if (uiSpirvWords.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "UI SPIR-V words must not be empty.");
        }

        const auto shaderRes = device.createShader(gfx::ShaderDesc{.spirv_words = uiSpirvWords});
        if (!shaderRes.has_value()) {
            return std::unexpected(shaderRes.error());
        }
        const auto pipeRes = createUiPipeline(device, shaderRes.value(), colorFormat);
        static_cast<void>(device.destroyShader(shaderRes.value()));
        if (!pipeRes.has_value()) {
            return std::unexpected(pipeRes.error());
        }

        const gfx::PipelineHandle oldPipe = resources.uiPipeline;
        if (oldPipe.isValid()) {
            if (const auto deferRes = device.deferDestroyPipeline(oldPipe, retireTimeline, retireValue); !deferRes.has_value()) {
                static_cast<void>(device.destroyPipeline(pipeRes.value()));
                return deferRes;
            }
        }
        resources.uiPipeline       = pipeRes.value();
        resources.uiPipelineFormat = colorFormat;
        return {};
    }

    [[nodiscard]] bool reloadEditorShaders(
        aru::graphics::Device&                  device,
        const aru::graphics::TimelineSemaphore& frameTimeline,
        uint64_t                                retireValue,
        EditorGpuResources&                     resources,
        aru::editor::EditorWorkspaceState&      workspace,
        aru::engine::AssetRegistry&             assetRegistry,
        int                                     shaderFilterIndex
    ) {
        namespace base = aru::base;

        const std::string_view slangcPath = slangcExecutablePath();
        bool                   allOk      = true;

        const auto shouldCompile = [&](int idx) noexcept -> bool {
            return shaderFilterIndex < 0 || shaderFilterIndex == idx;
        };

        // 3D shaders (mesh3d, grid3d, gizmo3d)
        std::array<aru::editor_app::ShaderCompileOutput, 3> compiled3d{};
        std::array<bool, 3>                                 attempted3d{false, false, false};
        bool                                                any3dOk = false;
        for (int i = 0; i < 3; ++i) {
            if (!shouldCompile(i)) {
                continue;
            }
            attempted3d[static_cast<size_t>(i)] = true;
            const ShaderWatchSpec& spec         = kEditorShaderSpecs[static_cast<size_t>(i)];
            const std::string      srcPath      = shaderSourcePath(spec.name);
            const std::string      tmpSpv       = tempShaderSpvPath(spec.name);
            compiled3d[static_cast<size_t>(i)]  = aru::editor_app::compileSlangShader(slangcPath, srcPath, tmpSpv, spec.usesBindless, assetRegistry);
            if (compiled3d[static_cast<size_t>(i)].ok) {
                any3dOk = true;
            }
            else {
                allOk = false;
                aru::editor::recordShaderReloadResult(workspace, spec.name, false, compiled3d[static_cast<size_t>(i)].diagnostics);
            }
        }

        if (any3dOk) {
            if (!resources.renderer3dOwner) {
                allOk = false;
                for (int i = 0; i < 3; ++i) {
                    if (attempted3d[static_cast<size_t>(i)] && compiled3d[static_cast<size_t>(i)].ok) {
                        aru::editor::recordShaderReloadResult(workspace, kEditorShaderSpecs[static_cast<size_t>(i)].name, false, "Renderer3D is not initialized.");
                    }
                }
            }
            else {
                const aru::render3d::Renderer3DReloadDesc reloadDesc{
                    .mesh_spirv_words  = compiled3d[0].ok ? std::span<const uint32_t>{compiled3d[0].spirvWords} : std::span<const uint32_t>{},
                    .grid_spirv_words  = compiled3d[1].ok ? std::span<const uint32_t>{compiled3d[1].spirvWords} : std::span<const uint32_t>{},
                    .gizmo_spirv_words = compiled3d[2].ok ? std::span<const uint32_t>{compiled3d[2].spirvWords} : std::span<const uint32_t>{}
                };
                const auto reloadRes = resources.renderer3dOwner->reloadPipelines(device, reloadDesc, frameTimeline, retireValue);
                if (!reloadRes.has_value()) {
                    allOk = false;
                    const std::string errText = reloadRes.error().format();
                    for (int i = 0; i < 3; ++i) {
                        if (attempted3d[static_cast<size_t>(i)] && compiled3d[static_cast<size_t>(i)].ok) {
                            aru::editor::recordShaderReloadResult(workspace, kEditorShaderSpecs[static_cast<size_t>(i)].name, false, errText);
                        }
                    }
                }
                else {
                    for (int i = 0; i < 3; ++i) {
                        if (attempted3d[static_cast<size_t>(i)] && compiled3d[static_cast<size_t>(i)].ok) {
                            aru::editor::recordShaderReloadResult(workspace, kEditorShaderSpecs[static_cast<size_t>(i)].name, true, compiled3d[static_cast<size_t>(i)].diagnostics);
                        }
                    }
                }
            }
        }

        // 2D sprite shader (sprite2d.slang)
        if (shouldCompile(3)) {
            const ShaderWatchSpec&               spec    = kEditorShaderSpecs[3];
            const std::string                    srcPath = shaderSourcePath(spec.name);
            const std::string                    tmpSpv  = tempShaderSpvPath(spec.name);
            aru::editor_app::ShaderCompileOutput out     = aru::editor_app::compileSlangShader(slangcPath, srcPath, tmpSpv, spec.usesBindless, assetRegistry);
            if (!out.ok) {
                allOk = false;
                aru::editor::recordShaderReloadResult(workspace, spec.name, false, out.diagnostics);
            }
            else if (!resources.spriteBatchOwner) {
                allOk = false;
                aru::editor::recordShaderReloadResult(workspace, spec.name, false, "SpriteBatch is not initialized.");
            }
            else {
                const auto reloadRes = resources.spriteBatchOwner->reloadPipeline(device, out.spirvWords, frameTimeline, retireValue);
                if (!reloadRes.has_value()) {
                    allOk = false;
                    aru::editor::recordShaderReloadResult(workspace, spec.name, false, reloadRes.error().format());
                }
                else {
                    aru::editor::recordShaderReloadResult(workspace, spec.name, true, out.diagnostics);
                }
            }
        }

        // UI shader (ui.slang)
        if (shouldCompile(4)) {
            const ShaderWatchSpec&               spec    = kEditorShaderSpecs[4];
            const std::string                    srcPath = shaderSourcePath(spec.name);
            const std::string                    tmpSpv  = tempShaderSpvPath(spec.name);
            aru::editor_app::ShaderCompileOutput out     = aru::editor_app::compileSlangShader(slangcPath, srcPath, tmpSpv, spec.usesBindless, assetRegistry);
            if (!out.ok) {
                allOk = false;
                aru::editor::recordShaderReloadResult(workspace, spec.name, false, out.diagnostics);
            }
            else {
                const auto reloadRes = reloadUiPipeline(device, out.spirvWords, resources.uiPipelineFormat, frameTimeline, retireValue, resources);
                if (!reloadRes.has_value()) {
                    allOk = false;
                    aru::editor::recordShaderReloadResult(workspace, spec.name, false, reloadRes.error().format());
                }
                else {
                    aru::editor::recordShaderReloadResult(workspace, spec.name, true, out.diagnostics);
                }
            }
        }

        if (allOk) {
            base::logInfo("Editor", "Shader hot-reload succeeded (filter={})", shaderFilterIndex);
        }
        else {
            base::logWarn("Editor", "Shader hot-reload finished with errors (filter={})", shaderFilterIndex);
        }
        return allOk;
    }

    void expandDrawCommands(
        const aru::ui::handle::UiContext&     ui,
        const EditorGpuResources&             resources,
        const aru::editor_app::EditorFontSet& fontSet,
        std::vector<GpuUiPrimitive>&          outPrimitives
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
                    .p2p3         = {cmd.p2.x, cmd.p2.y, cmd.p3.x, cmd.p3.y},
                    .kind         = 6u,
                    .textureIndex = 0u,
                    .cornerRadius = 0.0f,
                    .thickness    = 1.0f
                });
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::GradientRoundedRect) {
                if (cmd.bounds.width <= 0.0f || cmd.bounds.height <= 0.0f) {
                    continue;
                }
                outPrimitives.push_back(GpuUiPrimitive{
                    .bounds       = {cmd.bounds.x, cmd.bounds.y, cmd.bounds.width, cmd.bounds.height},
                    .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                    .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                    .p0p1         = {cmd.colorBottom.r, cmd.colorBottom.g, cmd.colorBottom.b, cmd.colorBottom.a},
                    .p2p3         = {cmd.p0.x, cmd.p0.y, cmd.p1.x, cmd.p1.y},
                    .kind         = static_cast<uint32_t>(aru::ui::DrawPrimitiveKind::GradientRoundedRect),
                    .textureIndex = 0u,
                    .cornerRadius = cmd.cornerRadius,
                    .thickness    = cmd.thickness
                });
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::SoftShadow) {
                if (cmd.bounds.width <= 0.0f || cmd.bounds.height <= 0.0f) {
                    continue;
                }
                outPrimitives.push_back(GpuUiPrimitive{
                    .bounds       = {cmd.bounds.x, cmd.bounds.y, cmd.bounds.width, cmd.bounds.height},
                    .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                    .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                    .p0p1         = {cmd.p0.x, cmd.p0.y, cmd.p1.x, cmd.p1.y},
                    .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                    .kind         = static_cast<uint32_t>(aru::ui::DrawPrimitiveKind::SoftShadow),
                    .textureIndex = 0u,
                    .cornerRadius = cmd.cornerRadius,
                    .thickness    = cmd.thickness
                });
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::Icon) {
                if (cmd.bounds.width <= 0.0f || cmd.bounds.height <= 0.0f) {
                    continue;
                }
                outPrimitives.push_back(GpuUiPrimitive{
                    .bounds       = {cmd.bounds.x, cmd.bounds.y, cmd.bounds.width, cmd.bounds.height},
                    .clipRect     = {cmd.clipRect.x, cmd.clipRect.y, cmd.clipRect.width, cmd.clipRect.height},
                    .color        = {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a},
                    .p0p1         = {cmd.p0.x, cmd.p0.y, cmd.p1.x, cmd.p1.y},
                    .p2p3         = {0.0f, 0.0f, 0.0f, 0.0f},
                    .kind         = static_cast<uint32_t>(aru::ui::DrawPrimitiveKind::Icon),
                    .textureIndex = static_cast<uint32_t>(cmd.iconId),
                    .cornerRadius = cmd.cornerRadius,
                    .thickness    = cmd.thickness
                });
                continue;
            }

            if (cmd.kind == aru::ui::DrawPrimitiveKind::TextGlyph) {
                const size_t                            atlasIdx     = fontStyleIndex(cmd.fontStyle);
                const aru::editor_app::LoadedFontAtlas& fontAtlas    = selectFontAtlas(fontSet, cmd.fontStyle);
                const uint32_t                          fontTexIndex = resources.fontBindlessIndices[atlasIdx];
                const std::string_view                  text         = ui.commandText(cmd);
                const bool                              isSingleLine = (text.find('\n') == std::string_view::npos);
                if (fontAtlas.isTtf) {
                    const auto measureLineTtf = [&](std::string_view line) noexcept -> float {
                        float width = 0.0f;
                        for (const char ch : line) {
                            if (ch == '\r') {
                                continue;
                            }
                            uint8_t code = static_cast<uint8_t>(ch);
                            if (code < 0x20u || code > 0x7Fu) {
                                code = static_cast<uint8_t>('?');
                            }
                            const aru::editor_app::PackedGlyph& g = fontAtlas.glyphs[static_cast<size_t>(code - 0x20u)];
                            width += (g.xadvance > 0.0f) ? g.xadvance : fontAtlas.charWidth;
                        }
                        return width;
                    };

                    float startX = std::round(cmd.bounds.x);
                    if (isSingleLine && cmd.textAlign != aru::ui::TextAlign::Left) {
                        const float lineW = measureLineTtf(text);
                        if (cmd.textAlign == aru::ui::TextAlign::Center) {
                            startX = std::round(cmd.bounds.x + std::max(0.0f, (cmd.bounds.width - lineW) * 0.5f));
                        }
                        else if (cmd.textAlign == aru::ui::TextAlign::Right) {
                            startX = std::round(cmd.bounds.right() - lineW);
                        }
                    }

                    float cursorX   = startX;
                    float baselineY = isSingleLine
                        ? std::round(cmd.bounds.y + (cmd.bounds.height + fontAtlas.capHeight) * 0.5f)
                        : std::round(cmd.bounds.y + fontAtlas.ascent);

                    for (const char ch : text) {
                        if (ch == '\r') {
                            continue;
                        }
                        if (ch == '\n') {
                            cursorX = startX;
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
                                .textureIndex = fontTexIndex,
                                .cornerRadius = 0.0f,
                                .thickness    = 1.0f
                            });
                        }
                        cursorX += (g.xadvance > 0.0f) ? g.xadvance : fontAtlas.charWidth;
                    }
                    continue;
                }

                float startPenX = std::round(cmd.bounds.x);
                if (isSingleLine && cmd.textAlign != aru::ui::TextAlign::Left) {
                    float charCount = 0.0f;
                    for (const char ch : text) {
                        if (ch != '\r') {
                            charCount += 1.0f;
                        }
                    }
                    const float lineW = charCount * static_cast<float>(aru::editor::app::fontGlyphWidth);
                    if (cmd.textAlign == aru::ui::TextAlign::Center) {
                        startPenX = std::round(cmd.bounds.x + std::max(0.0f, (cmd.bounds.width - lineW) * 0.5f));
                    }
                    else if (cmd.textAlign == aru::ui::TextAlign::Right) {
                        startPenX = std::round(cmd.bounds.right() - lineW);
                    }
                }
                float penX = startPenX;
                float penY = isSingleLine
                    ? std::round(cmd.bounds.y + (cmd.bounds.height - static_cast<float>(aru::editor::app::fontGlyphHeight)) * 0.5f)
                    : std::round(cmd.bounds.y);

                for (const char ch : text) {
                    if (ch == '\r') {
                        continue;
                    }
                    if (ch == '\n') {
                        penX = startPenX;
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
                        .textureIndex = fontTexIndex,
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
                ? ((cmd.resourceHandleId != 0u) ? static_cast<uint32_t>(cmd.resourceHandleId) : resources.viewportBindlessIndex)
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

    void stepBehaviorSimulation(
        aru::editor::EditorWorkspaceState& workspace,
        const aru::windowing::InputState&  input,
        aru::engine::BehaviorInputState&   inputLatch,
        float                              deltaSeconds
    ) noexcept {
        if (workspace.previewState != aru::editor::PreviewState::Previewing) {
            inputLatch.clear();
            return;
        }
        inputLatch.latchFromInputState(input);
        const uint32_t steps = workspace.stepClock.beginFrame(deltaSeconds);
        if (steps == 0u) {
            return;
        }
        for (uint32_t s = 0u; s < steps; ++s) {
            static_cast<void>(aru::engine::evaluateBehaviorStep(
                workspace.scene,
                inputLatch,
                workspace.stepClock.fixed_delta_seconds,
                static_cast<float>(workspace.stepClock.elapsed_seconds),
                workspace.justEnteredPreview
            ));
            workspace.justEnteredPreview = false;
            inputLatch.clearPressed();
        }
    }

    [[nodiscard]] const aru::render3d::GpuMesh* resolvePrimitiveMesh(
        const EditorGpuResources&      resources,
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

    [[nodiscard]] FrameOutcome renderEditorFrame(
        aru::graphics::Device&                  device,
        aru::graphics::Swapchain&               swapchain,
        const aru::graphics::Queue&             graphicsQueue,
        const aru::graphics::Queue&             presentQueue,
        const aru::graphics::TimelineSemaphore& frameTimeline,
        FrameSyncState&                         frameState,
        EditorGpuResources&                     resources,
        aru::editor::EditorWorkspaceState&      workspaceState,
        float                                   sceneTime,
        std::span<const GpuUiPrimitive>         uiPrimitives,
        uint32_t                                uiDrawCommandCount,
        bool&                                   needsRecreate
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
        static_cast<void>(device.collectDeferredDestructions());

        auto acquireResult = swapchain.acquireNextImage(*frameState.acquireSemaphores[slot]);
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

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.image_index);
        if (!renderFinishedResult.has_value()) {
            base::logError("Editor", "renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        const gfx::BinarySemaphore& renderFinished = renderFinishedResult.value().get();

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

        if (const auto resetResult = frameState.commandPools[slot]->reset(); !resetResult.has_value()) {
            base::logError("Editor", "CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::CommandBuffer& cmd = *frameState.commandBuffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Editor", "CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        // Pass 1: Render enabled RenderGraph scene passes into the offscreen viewport target.
        workspaceState.renderGraph.beginFrameStats();
        const gfx::Extent2D vpExt = resources.viewportExtent;

        if (const auto b1 = cmd.transitionImage(resources.viewportImage, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b1.has_value()) {
            base::logError("Editor", "Viewport transition Undefined -> ColorAttachment failed: {}", b1.error().format());
            return FrameOutcome::Failed;
        }

        if (workspaceState.viewportDimension == aru::editor::ViewportDimension::Mode3D) {
            const aru::renderer::RenderPassInfo* scene3dPass = workspaceState.renderGraph.findPass(workspaceState.scene3dPassId);
            const aru::renderer::RenderPassInfo* grid3dPass  = workspaceState.renderGraph.findPass(workspaceState.grid3dPassId);
            const aru::renderer::RenderPassInfo* gizmo3dPass = workspaceState.renderGraph.findPass(workspaceState.gizmo3dPassId);

            if (const auto bd = cmd.transitionImage(resources.viewportDepthImage, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment); !bd.has_value()) {
                base::logError("Editor", "Viewport depth transition Undefined -> DepthStencilAttachment failed: {}", bd.error().format());
                return FrameOutcome::Failed;
            }

            const gfx::ClearColor vpClear = (scene3dPass != nullptr)
                ? scene3dPass->clear_color
                : gfx::ClearColor{0.09f, 0.09f, 0.13f, 1.0f};
            if (const auto r1 = cmd.beginRendering(
                    resources.viewportImage,
                    gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = vpClear},
                    resources.viewportDepthImage,
                    gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = gfx::ClearDepthStencil{.depth = 1.0f, .stencil = 0u}}
                ); !r1.has_value()) {
                base::logError("Editor", "Offscreen 3D beginRendering failed: {}", r1.error().format());
                return FrameOutcome::Failed;
            }

            if (resources.renderer3dOwner) {
                aru::render3d::Camera3D vpCamera = workspaceState.camera3D;
                if (vpExt.width > 0u && vpExt.height > 0u) {
                    vpCamera.viewport_size = {static_cast<float>(vpExt.width), static_cast<float>(vpExt.height)};
                }

                aru::render3d::SceneLighting3D lighting{};
                for (const aru::engine::LightComponent& light : workspaceState.scene.lights().data()) {
                    if (light.enabled) {
                        lighting.light_direction = light.direction;
                        lighting.light_intensity = light.intensity;
                        lighting.sky_color       = light.sky_color;
                        lighting.ground_color    = light.ground_color;
                        break;
                    }
                }

                aru::render3d::Renderer3D& renderer3d = *resources.renderer3dOwner;
                renderer3d.begin(vpCamera, lighting);

                if (scene3dPass != nullptr && scene3dPass->enabled) {
                    for (const aru::engine::EntityId entity : workspaceState.scene.entities()) {
                        const aru::engine::MeshRendererComponent* mesh = workspaceState.scene.meshRenderers().get(entity);
                        if (mesh == nullptr || !mesh->visible || mesh->mesh_kind == aru::engine::PrimitiveMeshKind::None) {
                            continue;
                        }
                        const aru::render3d::GpuMesh* gpuMesh = resolvePrimitiveMesh(resources, mesh->mesh_kind);
                        if (gpuMesh == nullptr || !gpuMesh->isValid()) {
                            continue;
                        }
                        renderer3d.drawMesh(*gpuMesh, aru::render3d::MeshDrawDesc{
                            .model_matrix = workspaceState.scene.worldMatrix(entity),
                            .base_color   = mesh->color,
                            .rim_color    = mesh->rim_color,
                            .rim_power    = mesh->rim_power
                        });
                    }
                }

                renderer3d.end();
                if (const auto uploadRes = renderer3d.uploadFrameData(device, slot); !uploadRes.has_value()) {
                    base::logError("Editor", "Renderer3D::uploadFrameData failed: {}", uploadRes.error().format());
                    cmd.endRendering();
                    return FrameOutcome::Failed;
                }

                if (scene3dPass != nullptr && scene3dPass->enabled) {
                    const bool useWireframe = workspaceState.wireframePipeline && renderer3d.isWireframeSupported();
                    const auto meshDrawsRes = renderer3d.flushMeshes(device, cmd, slot, vpExt, useWireframe);
                    if (!meshDrawsRes.has_value()) {
                        base::logError("Editor", "Renderer3D::flushMeshes failed: {}", meshDrawsRes.error().format());
                        cmd.endRendering();
                        return FrameOutcome::Failed;
                    }
                    workspaceState.renderGraph.recordPassStats(workspaceState.scene3dPassId, meshDrawsRes.value(), renderer3d.queuedMeshCount());
                }

                if (grid3dPass != nullptr && grid3dPass->enabled) {
                    const auto gridDrawsRes = renderer3d.flushGrid(cmd, slot, vpExt);
                    if (!gridDrawsRes.has_value()) {
                        base::logError("Editor", "Renderer3D::flushGrid failed: {}", gridDrawsRes.error().format());
                        cmd.endRendering();
                        return FrameOutcome::Failed;
                    }
                    workspaceState.renderGraph.recordPassStats(workspaceState.grid3dPassId, gridDrawsRes.value(), 2u);
                }

                if (gizmo3dPass != nullptr && gizmo3dPass->enabled) {
                    const bool hasSelection = workspaceState.scene.isAlive(workspaceState.selectedEntity) &&
                        workspaceState.scene.transforms().has(workspaceState.selectedEntity);
                    const aru::render3d::Gizmo3DDesc gizmoDesc{
                        .origin            = hasSelection ? workspaceState.scene.worldPosition(workspaceState.selectedEntity) : aru::math::Vec3{0.0f, 0.0f, 0.0f},
                        .draw_world_gizmo  = hasSelection,
                        .draw_corner_triad = true,
                        .highlighted_axis  = (workspaceState.draggingGizmoAxis != 0u) ? workspaceState.draggingGizmoAxis : workspaceState.hoveredGizmoAxis
                    };
                    const auto gizmoDrawsRes = renderer3d.flushGizmo(cmd, slot, vpExt, gizmoDesc);
                    if (!gizmoDrawsRes.has_value()) {
                        base::logError("Editor", "Renderer3D::flushGizmo failed: {}", gizmoDrawsRes.error().format());
                        cmd.endRendering();
                        return FrameOutcome::Failed;
                    }
                    workspaceState.renderGraph.recordPassStats(workspaceState.gizmo3dPassId, gizmoDrawsRes.value(), 2u);
                }
            }

            cmd.endRendering();
        }
        else {
            const aru::renderer::RenderPassInfo* spritePass  = workspaceState.renderGraph.findPass(workspaceState.sprite2dPassId);
            const gfx::ClearColor                spriteClear = (spritePass != nullptr)
                ? spritePass->clear_color
                : gfx::ClearColor{0.06f, 0.08f, 0.12f, 1.0f};
            if (const auto r1 = cmd.beginRendering(resources.viewportImage, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = spriteClear}); !r1.has_value()) {
                base::logError("Editor", "Offscreen 2D beginRendering failed: {}", r1.error().format());
                return FrameOutcome::Failed;
            }

            if (spritePass != nullptr && spritePass->enabled && resources.spriteBatchOwner) {
                aru::render2d::Camera2D vpCamera = workspaceState.camera2D;
                if (vpExt.width > 0u && vpExt.height > 0u) {
                    vpCamera.viewport_size = {static_cast<float>(vpExt.width), static_cast<float>(vpExt.height)};
                }

                aru::render2d::SpriteBatch& spriteBatch = *resources.spriteBatchOwner;
                spriteBatch.begin(vpCamera);

                const uint32_t activeIconBindless = (workspaceState.spriteCanvas.useInViewport && resources.customSpriteTexture.isValid())
                    ? resources.customSpriteTexture.bindless_index
                    : resources.iconTexture.bindless_index;
                const uint32_t targetCount        = std::max(1u, workspaceState.spriteCountTarget);
                uint32_t       emittedSprites     = 0u;
                for (const aru::engine::EntityId entity : workspaceState.scene.entities()) {
                    const aru::engine::SpriteRendererComponent* sp = workspaceState.scene.spriteRenderers().get(entity);
                    if (sp == nullptr || !sp->visible) {
                        continue;
                    }
                    const aru::math::Vec3 worldP3 = workspaceState.scene.worldPosition(entity);
                    spriteBatch.drawSprite(aru::render2d::SpriteDesc{
                        .position               = {worldP3.x, worldP3.y},
                        .size                   = sp->size,
                        .origin                 = sp->origin,
                        .rotation_radians       = sp->use_icon_texture ? (sceneTime * 0.65f) : 0.0f,
                        .uv_min                 = {0.0f, 0.0f},
                        .uv_max                 = {1.0f, 1.0f},
                        .color                  = sp->color,
                        .bindless_texture_index = sp->use_icon_texture ? activeIconBindless : 0u,
                        .sort_layer             = sp->sort_layer
                    });
                    ++emittedSprites;
                }

                constexpr float twoPi      = 6.283185307f;
                const uint32_t  extraCount = (targetCount > emittedSprites) ? (targetCount - emittedSprites) : 0u;
                for (uint32_t idx = 0u; idx < extraCount; ++idx) {
                    const uint32_t        i       = emittedSprites + idx;
                    const float           t       = static_cast<float>(idx) / static_cast<float>(std::max(1u, extraCount));
                    const float           angle   = t * twoPi * 4.0f + sceneTime * (0.4f + 0.2f * t);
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
                        .position               = {std::cos(angle) * radius, std::sin(angle) * radius},
                        .size                   = {sSize, sSize},
                        .origin                 = {0.5f, 0.5f},
                        .rotation_radians       = -angle,
                        .uv_min                 = {0.0f, 0.0f},
                        .uv_max                 = {1.0f, 1.0f},
                        .color                  = tint,
                        .bindless_texture_index = useIcon ? activeIconBindless : 0u,
                        .sort_layer             = useIcon ? 1.0f : t * 0.9f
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
        }

        if (const auto b2 = cmd.transitionImage(resources.viewportImage, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly); !b2.has_value()) {
            base::logError("Editor", "Viewport transition ColorAttachment -> ShaderReadOnly failed: {}", b2.error().format());
            return FrameOutcome::Failed;
        }

        // Pass 2: Composite UI workspace onto the swapchain image.
        if (const auto b3 = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !b3.has_value()) {
            base::logError("Editor", "Swapchain transition Undefined -> ColorAttachment failed: {}", b3.error().format());
            return FrameOutcome::Failed;
        }

        const bool            swapIsSrgb = isSrgbSwapchainFormat(swapchain.format());
        const aru::ui::Color  clearSrc   = aru::editor::themeTokensForPreset(workspaceState.themePreset).bgCanvas;
        const gfx::ClearColor swapClear{
            .r = swapIsSrgb ? srgbChannelToLinear(clearSrc.r) : clearSrc.r,
            .g = swapIsSrgb ? srgbChannelToLinear(clearSrc.g) : clearSrc.g,
            .b = swapIsSrgb ? srgbChannelToLinear(clearSrc.b) : clearSrc.b,
            .a = 1.0f
        };
        if (const auto r2 = cmd.beginSwapchainRendering(swapchain, acquired.image_index, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = swapClear}); !r2.has_value()) {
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
                .viewportHeight    = static_cast<float>(swapExt.height),
                .outputIsSrgb      = swapIsSrgb ? 1u : 0u,
                .pad0              = 0u,
                .pad1              = 0u,
                .pad2              = 0u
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

        if (const auto b4 = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !b4.has_value()) {
            base::logError("Editor", "Swapchain transition ColorAttachment -> PresentSrc failed: {}", b4.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Editor", "CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const uint64_t signalValue = frameState.nextTimelineValue;
        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>    waitBinary{
            gfx::BinarySemaphoreOp{.semaphore = frameState.acquireSemaphores[slot].get(), .stage = gfx::PipelineStageFlag::ColorAttachmentOutput}
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{.semaphore = &renderFinished, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{.semaphore = &frameTimeline, .value = signalValue, .stage = gfx::PipelineStageFlag::AllCommands}
        };

        if (const auto submitResult = graphicsQueue.submit(gfx::QueueSubmitDesc{
                .command_buffers            = std::span{cmdBuffers},
                .wait_binary_semaphores     = std::span{waitBinary},
                .signal_binary_semaphores   = std::span{signalBinary},
                .signal_timeline_semaphores = std::span{signalTimeline}
            }); !submitResult.has_value()) {
            base::logError("Editor", "graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<const gfx::BinarySemaphore*, 1> presentWaits{&renderFinished};
        const auto presentResult = presentQueue.present(gfx::QueuePresentDesc{
            .swapchain       = &swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{presentWaits}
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
        const aru::graphics::Device&   device,
        const aru::graphics::Instance& instance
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
        if (memStats.allocation_count != 0u) {
            base::logError("Editor", "Memory allocation leak detected: allocationCount={}", memStats.allocation_count);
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
        auto  context_owner = std::move(contextResult.value());
        auto& context       = *context_owner;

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
        auto  window_owner = std::move(windowResult.value());
        auto& window       = *window_owner;

        const aru::editor_app::EditorFontSet fontSet = aru::editor_app::loadEditorFontSet();

        auto uiContextResult = uiNs::createUiContext(uiNs::darkDefaultTheme());
        if (!uiContextResult.has_value()) {
            base::logError("Editor", "Failed to create UI context: {}", uiContextResult.error().format());
            return 1;
        }
        uiNs::handle::UiContext ui{*uiContextResult.value()};
        applyFontMetrics(ui, fontSet);

        editor::EditorWorkspaceState workspace{};
        if (const auto initRes = editor::initEditorWorkspace(workspace); !initRes.has_value()) {
            base::logError("Editor", "Failed to initialize editor workspace: {}", initRes.error().format());
            return 1;
        }

        int exitCode = 0;
        {
            auto instanceResult = gfx::createInstance(gfx::InstanceDesc{.application_name = "Arunimesta Editor Smoke"});
            if (!instanceResult.has_value()) {
                base::logError("Editor", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }
            auto  instance_owner = std::move(instanceResult.value());
            auto& instance       = *instance_owner;

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Editor", "Failed to create surface: {}", surfaceResult.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surfaceResult.value());
            auto& surface       = *surface_owner;

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Editor", "Failed to select GPU adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::AdapterInfo& adapterInfo = adapterResult.value().get().info();

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapter_index = adapterInfo.adapter_index}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Editor", "Failed to create device: {}", deviceResult.error().format());
                return 1;
            }
            auto  device_owner = std::move(deviceResult.value());
            auto& device       = *device_owner;

            auto gfxQueueRes = device.graphicsQueue();
            auto prsQueueRes = device.presentQueue();
            if (!gfxQueueRes.has_value() || !prsQueueRes.has_value()) {
                base::logError("Editor", "Failed to acquire graphics/present queues");
                return 1;
            }
            const gfx::Queue& graphicsQueue = gfxQueueRes.value().get();
            const gfx::Queue& presentQueue  = prsQueueRes.value().get();

            gfx::SwapchainDesc swapDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapResult = device.createSwapchain(surface, swapDesc);
            if (!swapResult.has_value()) {
                base::logError("Editor", "Failed to create swapchain: {}", swapResult.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapResult.value());
            auto& swapchain       = *swapchain_owner;

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Editor", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timelineResult.value());
            auto& frameTimeline  = *timeline_owner;

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            EditorGpuResources resources{};
            if (!initEditorResources(device, swapchain.format(), swapchain.extent(), fontSet, workspace, resources)) {
                return 1;
            }
            base::logInfo("Editor", "Smoke icon texture status: hasIconTexture={}", workspace.hasIconTexture);

            std::vector<GpuUiPrimitive>     uiPrimitives{};
            aru::math::Rect                 lastViewportBounds{};
            editor::EditorFrameStats        stats{};
            aru::engine::BehaviorInputState previewInputLatch{};
            aru::engine::AssetRegistry      assetRegistry{};
            bool                            needsRecreate   = false;
            uint32_t                        framesCompleted = 0u;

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
                        swapDesc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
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
                    ui.feedEvents(context.events());
                    stepBehaviorSimulation(workspace, ui.input(), previewInputLatch, dt);
                    const float sceneTime = static_cast<float>(workspace.stepClock.elapsed_seconds);

                    if (resources.viewportExtent.width > 0u && resources.viewportExtent.height > 0u) {
                        const aru::math::Vec2 vpSize{static_cast<float>(resources.viewportExtent.width), static_cast<float>(resources.viewportExtent.height)};
                        workspace.camera2D.viewport_size = vpSize;
                        workspace.camera3D.viewport_size = vpSize;
                    }

                    const gfx::Extent2D swapExt = swapchain.extent();
                    stats.fps                = 60.0f;
                    stats.gpuDrawCalls       = workspace.renderGraph.totalDrawCalls();
                    stats.vramAllocatedBytes = device.memoryStats().allocated_bytes;
                    stats.allocationCount    = device.memoryStats().allocation_count;
                    stats.validationErrors   = instance.validationErrorCount();
                    stats.validationWarnings = instance.validationWarningCount();
                    stats.lastHint           = ui.refreshHint();

                    ui.beginFrame(aru::math::Rect{0.0f, 0.0f, static_cast<float>(swapExt.width), static_cast<float>(swapExt.height)}, dt);
                    const uint64_t customSpriteId = resources.customSpriteTexture.isValid()
                        ? static_cast<uint64_t>(resources.customSpriteTexture.bindless_index)
                        : 0ull;
                    const editor::EditorBuildResult built = editor::buildEditorWorkspace(ui, workspace, static_cast<uint64_t>(resources.viewportBindlessIndex), stats, customSpriteId);
                    if (built.themeChanged) {
                        applyFontMetrics(ui, fontSet);
                    }
                    if (workspace.previewState == editor::PreviewState::Previewing) {
                        ui.requestContinuousRefresh();
                    }
                    ui.endFrame();

                    if (!syncCustomSpriteTexture(device, workspace.spriteCanvas, resources)) {
                        return false;
                    }

                    lastViewportBounds = built.viewport.bounds;
                    const uint32_t uiCmdCount = static_cast<uint32_t>(ui.drawCommands().size());
                    stats.drawCommands        = uiCmdCount;
                    stats.layoutNodes         = ui.layoutNodeCount();

                    expandDrawCommands(ui, resources, fontSet, uiPrimitives);
                    const FrameOutcome outcome = renderEditorFrame(device, swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, resources, workspace, sceneTime, uiPrimitives, uiCmdCount, needsRecreate);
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
            const bool wireframeSupported = resources.renderer3dOwner && resources.renderer3dOwner->isWireframeSupported();

            if (workspace.viewportDimension != editor::ViewportDimension::Mode3D) {
                base::logError("Editor", "Expected default viewport dimension to be Mode3D");
                ok = false;
            }
            if (workspace.previewState != editor::PreviewState::Editing) {
                base::logError("Editor", "Expected default previewState to be Editing");
                ok = false;
            }

            // 2 frames in Creator mode (Editing — viewport must remain frozen)
            ok = ok && runFrames(2u);
            if (ok) {
                const aru::engine::EntityId            pyramid = workspace.scene.findEntityByName("Pyramid3D");
                const aru::engine::TransformComponent* pyrTr   = workspace.scene.transforms().get(pyramid);
                if (pyrTr == nullptr || pyrTr->rotation_euler.y != 0.0f) {
                    base::logError("Editor", "Expected Pyramid3D rotationEuler.y to remain 0.0f while Editing");
                    ok = false;
                }
            }

            // Preview / Pause / Stop auto-restore verification
            if (ok) {
                if (!editor::startPreview(workspace).has_value() || workspace.previewState != editor::PreviewState::Previewing) {
                    base::logError("Editor", "startPreview failed");
                    ok = false;
                }
                else {
                    ok = runFrames(4u);
                }
            }
            if (ok) {
                const aru::engine::EntityId            pyramid = workspace.scene.findEntityByName("Pyramid3D");
                const aru::engine::TransformComponent* pyrTr   = workspace.scene.transforms().get(pyramid);
                if (pyrTr == nullptr || pyrTr->rotation_euler.y <= 0.0f) {
                    base::logError("Editor", "Expected Pyramid3D to rotate during Preview");
                    ok = false;
                }
                else {
                    const float pausedRotY = pyrTr->rotation_euler.y;
                    editor::pausePreview(workspace);
                    if (workspace.previewState != editor::PreviewState::Paused) {
                        base::logError("Editor", "pausePreview did not transition to Paused");
                        ok = false;
                    }
                    else {
                        ok = runFrames(1u);
                    }
                    if (ok) {
                        const aru::engine::EntityId            pyrAfterPause = workspace.scene.findEntityByName("Pyramid3D");
                        const aru::engine::TransformComponent* trAfterPause  = workspace.scene.transforms().get(pyrAfterPause);
                        if (trAfterPause == nullptr || trAfterPause->rotation_euler.y != pausedRotY) {
                            base::logError("Editor", "Expected Pyramid3D rotationEuler.y to remain frozen while Paused");
                            ok = false;
                        }
                    }
                }
            }
            if (ok) {
                if (!editor::stopPreview(workspace).has_value() || workspace.previewState != editor::PreviewState::Editing) {
                    base::logError("Editor", "stopPreview failed");
                    ok = false;
                }
                else {
                    const aru::engine::EntityId            pyrRestored = workspace.scene.findEntityByName("Pyramid3D");
                    const aru::engine::TransformComponent* trRestored  = workspace.scene.transforms().get(pyrRestored);
                    if (trRestored == nullptr || trRestored->rotation_euler.y != 0.0f) {
                        base::logError("Editor", "Expected stopPreview to restore Pyramid3D rotationEuler.y to 0.0f");
                        ok = false;
                    }
                }
            }

            // Exercise BehaviorGraph Undo/Redo (addBehaviorNode, connectBehaviorNodes, removeBehaviorNode)
            if (ok) {
                const size_t initialNodeCount = workspace.scene.behaviorGraph().nodeCount();
                const size_t initialEdgeCount = workspace.scene.behaviorGraph().edgeCount();
                const auto   triggerRes       = editor::addBehaviorNode(workspace, aru::engine::BehaviorNodeKind::OnTick);
                const auto   actionRes        = editor::addBehaviorNode(workspace, aru::engine::BehaviorNodeKind::RotateEntity);
                if (!triggerRes.has_value() || !actionRes.has_value() ||
                    workspace.scene.behaviorGraph().nodeCount() != initialNodeCount + 2u) {
                    base::logError("Editor", "addBehaviorNode verification failed");
                    ok = false;
                }
                else {
                    const uint32_t trigId = triggerRes.value();
                    const uint32_t actId  = actionRes.value();
                    const auto     selfRes = editor::connectBehaviorNodes(workspace, trigId, trigId);
                    const auto     connRes = editor::connectBehaviorNodes(workspace, trigId, actId);
                    const auto     dupRes  = editor::connectBehaviorNodes(workspace, trigId, actId);
                    const auto     cycRes  = editor::connectBehaviorNodes(workspace, actId, trigId);
                    if (selfRes.has_value() || !connRes.has_value() || dupRes.has_value() || cycRes.has_value() ||
                        workspace.scene.behaviorGraph().edgeCount() != initialEdgeCount + 1u) {
                        base::logError("Editor", "connectBehaviorNodes validation failed");
                        ok = false;
                    }
                    else {
                        const auto rmRes   = editor::removeBehaviorNode(workspace, actId);
                        const auto undoRm  = workspace.commandHistory.undo();
                        const bool edgeOk  = (workspace.scene.behaviorGraph().edgeCount() == initialEdgeCount + 1u);
                        const auto undoCon = workspace.commandHistory.undo();
                        const auto undoAct = workspace.commandHistory.undo();
                        const auto undoTri = workspace.commandHistory.undo();
                        if (!rmRes.has_value() || !undoRm.has_value() || !undoRm.value() || !edgeOk ||
                            !undoCon.has_value() || !undoCon.value() ||
                            !undoAct.has_value() || !undoAct.value() ||
                            !undoTri.has_value() || !undoTri.value() ||
                            workspace.scene.behaviorGraph().nodeCount() != initialNodeCount ||
                            workspace.scene.behaviorGraph().edgeCount() != initialEdgeCount) {
                            base::logError("Editor", "BehaviorGraph undo/redo verification failed");
                            ok = false;
                        }
                    }
                }
            }

            // 2 frames in Builder mode (Mode3D)
            if (ok && !editor::setLayerMode(workspace, editor::EditorLayerMode::Builder).has_value()) {
                base::logError("Editor", "Failed to switch to Builder mode");
                ok = false;
            }
            ok = ok && runFrames(2u);

            // 2 frames in Systems mode (Mode3D) exercising theme toggle, undo/redo, target profile, and wireframe pipeline
            if (ok && !editor::setLayerMode(workspace, editor::EditorLayerMode::Systems).has_value()) {
                base::logError("Editor", "Failed to switch to Systems mode");
                ok = false;
            }
            if (ok) {
                const auto wireRes    = editor::setDarkTheme(workspace, false);
                const auto undoRes    = workspace.commandHistory.undo();
                const auto redoRes    = workspace.commandHistory.redo();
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
            if (ok && wireframeSupported) {
                if (!editor::setWireframe(workspace, true).has_value()) {
                    base::logError("Editor", "Failed to enable wireframe pipeline in smoke mode");
                    ok = false;
                }
            }
            ok = ok && runFrames(2u);

            // Toggle Grid3DPass OFF (1 frame), then Undo (1 frame)
            if (ok) {
                const auto  disableGridRes   = editor::setPassEnabled(workspace, workspace.grid3dPassId, false);
                const auto* gridAfterDisable = workspace.renderGraph.findPass(workspace.grid3dPassId);
                if (!disableGridRes.has_value() || gridAfterDisable == nullptr || gridAfterDisable->enabled || workspace.gridEnabled) {
                    base::logError("Editor", "Failed to disable Grid3DPass via setPassEnabled");
                    ok = false;
                }
                else {
                    ok = runFrames(1u);
                }
            }
            if (ok) {
                const auto  undoGridRes   = workspace.commandHistory.undo();
                const auto* gridAfterUndo = workspace.renderGraph.findPass(workspace.grid3dPassId);
                if (!undoGridRes.has_value() || !undoGridRes.value() || gridAfterUndo == nullptr || !gridAfterUndo->enabled || !workspace.gridEnabled) {
                    base::logError("Editor", "Failed to re-enable Grid3DPass via CommandHistory::undo");
                    ok = false;
                }
                else {
                    ok = runFrames(1u);
                }
            }

            // Verify ECS entity add, transform, undo/redo, viewport picking, and .arucsn save/load round-trip
            if (ok) {
                const size_t initialEntityCount = workspace.scene.entityCount();
                const auto   addRes             = editor::addPrimitiveEntity(workspace, aru::engine::PrimitiveMeshKind::Cube);
                if (!addRes.has_value() || workspace.scene.entityCount() != initialEntityCount + 1u || !workspace.scene.isAlive(workspace.selectedEntity)) {
                    base::logError("Editor", "addPrimitiveEntity(Cube) verification failed");
                    ok = false;
                }
                else {
                    const aru::engine::EntityId             addedEntity = workspace.selectedEntity;
                    const aru::engine::TransformComponent*  addedTr     = workspace.scene.transforms().get(addedEntity);
                    if (addedTr == nullptr) {
                        base::logError("Editor", "Added Cube entity missing TransformComponent");
                        ok = false;
                    }
                    else {
                        const aru::engine::TransformComponent oldTr = *addedTr;
                        aru::engine::TransformComponent       newTr = oldTr;
                        newTr.position.x += 2.25f;
                        const auto trRes     = editor::setEntityTransform(workspace, addedEntity, oldTr, newTr);
                        const auto undoTrRes = workspace.commandHistory.undo();
                        const auto redoTrRes = workspace.commandHistory.redo();
                        const auto undoAdRes = workspace.commandHistory.undo();
                        const auto undoAd2   = workspace.commandHistory.undo();
                        if (!trRes.has_value() || !undoTrRes.has_value() || !undoTrRes.value() ||
                            !redoTrRes.has_value() || !redoTrRes.value() ||
                            !undoAdRes.has_value() || !undoAdRes.value() ||
                            !undoAd2.has_value() || !undoAd2.value() ||
                            workspace.scene.entityCount() != initialEntityCount) {
                            base::logError("Editor", "ECS add/transform undo/redo verification failed");
                            ok = false;
                        }
                    }
                }
            }

            if (ok) {
                workspace.camera3D.viewport_size = {
                    static_cast<float>(std::max(1u, resources.viewportExtent.width)),
                    static_cast<float>(std::max(1u, resources.viewportExtent.height))
                };
                const aru::math::Vec2       centerPx{workspace.camera3D.viewport_size.x * 0.5f, workspace.camera3D.viewport_size.y * 0.5f};
                const aru::engine::EntityId picked = editor::pickEntity3D(workspace.scene, workspace.camera3D, centerPx);
                if (!picked.isValid()) {
                    base::logError("Editor", "pickEntity3D failed to hit an entity at viewport center");
                    ok = false;
                }
            }

            if (ok) {
                const char*       tempDir     = std::getenv("TEMP");
                const std::string tempPath    = std::string{(tempDir != nullptr && tempDir[0] != '\0') ? tempDir : "."} + "/aru_editor_smoke.arucsn";
                const size_t      savedCount  = workspace.scene.entityCount();
                const auto        saveRes     = editor::saveActiveScene(workspace, tempPath);
                const auto        loadRes     = saveRes.has_value() ? editor::loadActiveScene(workspace, tempPath) : saveRes;
                std::remove(tempPath.c_str());
                if (!saveRes.has_value() || !loadRes.has_value() || workspace.scene.entityCount() != savedCount) {
                    base::logError("Editor", "Scene .arucsn save/load round-trip failed");
                    ok = false;
                }
            }

            // Switch to Mode2D, set spriteCountTarget = 1024u, run 2 frames
            if (ok) {
                const auto dim2dRes = editor::setViewportDimension(workspace, editor::ViewportDimension::Mode2D);
                if (!dim2dRes.has_value() || workspace.viewportDimension != editor::ViewportDimension::Mode2D) {
                    base::logError("Editor", "Failed to switch viewport dimension to Mode2D");
                    ok = false;
                }
                else {
                    workspace.spriteCountTarget = 1024u;
                    ok                          = runFrames(2u);
                }
            }

            // Toggle Sprite2DPass OFF via CommandHistory (1 frame), then undo (1 frame)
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

            // Switch back to Mode3D, explicit swapchain recreate + 2 more frames
            if (ok) {
                const auto dim3dRes = editor::setViewportDimension(workspace, editor::ViewportDimension::Mode3D);
                if (!dim3dRes.has_value() || workspace.viewportDimension != editor::ViewportDimension::Mode3D) {
                    base::logError("Editor", "Failed to switch viewport dimension back to Mode3D");
                    ok = false;
                }
            }
            if (ok) {
                swapDesc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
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

            // Test SpritePixelCanvas paint + commitSpriteStroke Undo/Redo + GPU upload + PNG export
            bool spriteSmokeOk = false;
            if (ok) {
                const uint32_t              oldW      = workspace.spriteCanvas.width;
                const uint32_t              oldH      = workspace.spriteCanvas.height;
                const std::vector<uint32_t> oldPixels = workspace.spriteCanvas.pixels;
                const uint32_t              origPx    = workspace.spriteCanvas.getPixel(0u, 0u);
                const uint32_t              paintPx   = editor::packRgba8(255u, 0u, 255u, 255u);
                const bool                  wasMirror = workspace.spriteCanvas.mirrorX;
                workspace.spriteCanvas.mirrorX        = false;
                static_cast<void>(workspace.spriteCanvas.setPixel(0u, 0u, paintPx));
                const auto commitRes = editor::commitSpriteStroke(workspace, oldW, oldH, oldPixels);
                const bool syncOk1   = syncCustomSpriteTexture(device, workspace.spriteCanvas, resources);
                const auto undoSpr   = workspace.commandHistory.undo();
                const bool undoOk    = (workspace.spriteCanvas.getPixel(0u, 0u) == origPx);
                const auto redoSpr   = workspace.commandHistory.redo();
                const bool redoOk    = (workspace.spriteCanvas.getPixel(0u, 0u) == paintPx);

                const char*       tempDir     = std::getenv("TEMP");
                const std::string pngTempPath = std::string{(tempDir != nullptr && tempDir[0] != '\0') ? tempDir : "."} + "\\aru_smoke_sprite.png";
                const bool        pngWriteOk  = aru::editor_app::writeRgba8PngFile(
                    pngTempPath.c_str(),
                    workspace.spriteCanvas.width,
                    workspace.spriteCanvas.height,
                    workspace.spriteCanvas.pixels.data()
                );
                std::streampos pngSize = 0;
                if (pngWriteOk) {
                    std::ifstream checkFile{pngTempPath, std::ios::binary | std::ios::ate};
                    if (checkFile.is_open()) {
                        pngSize = checkFile.tellg();
                    }
                }
                std::remove(pngTempPath.c_str());

                const auto restoreSpr = workspace.commandHistory.undo();
                const bool syncOk2    = syncCustomSpriteTexture(device, workspace.spriteCanvas, resources);
                workspace.spriteCanvas.mirrorX = wasMirror;

                spriteSmokeOk = commitRes.has_value() && syncOk1 && syncOk2 &&
                    undoSpr.has_value() && undoSpr.value() && undoOk &&
                    redoSpr.has_value() && redoSpr.value() && redoOk &&
                    restoreSpr.has_value() && restoreSpr.value() &&
                    pngWriteOk && pngSize > 0;
                if (!spriteSmokeOk) {
                    base::logError("Editor", "Sprite Micro-Editor / PNG export smoke verification failed (pngWrite={}, pngSize={})", pngWriteOk, static_cast<int64_t>(pngSize));
                    ok = false;
                }
            }

            // Test setEntityMaterial Undo/Redo
            if (ok) {
                const aru::engine::EntityId               pyramid = workspace.scene.findEntityByName("Pyramid3D");
                const aru::engine::MeshRendererComponent* mesh    = workspace.scene.meshRenderers().get(pyramid);
                if (mesh == nullptr) {
                    base::logError("Editor", "Pyramid3D missing MeshRendererComponent for material smoke test");
                    ok = false;
                }
                else {
                    const aru::math::Vec4 oldColor    = mesh->color;
                    const aru::math::Vec4 oldRimColor = mesh->rim_color;
                    const float           oldRimPower = mesh->rim_power;
                    const aru::math::Vec4 newColor{0.96f, 0.74f, 0.22f, 1.0f};
                    constexpr float       newRimPower = 5.5f;

                    const auto matRes     = editor::setEntityMaterial(workspace, pyramid, oldColor, oldRimColor, oldRimPower, newColor, oldRimColor, newRimPower);
                    const bool appliedOk  = (mesh->color.x == newColor.x && mesh->rim_power == newRimPower);
                    const auto undoMat    = workspace.commandHistory.undo();
                    const bool undoMatOk  = (mesh->color.x == oldColor.x && mesh->rim_power == oldRimPower);
                    const auto redoMat    = workspace.commandHistory.redo();
                    const bool redoMatOk  = (mesh->color.x == newColor.x && mesh->rim_power == newRimPower);
                    const auto restoreMat = workspace.commandHistory.undo();
                    const bool restMatOk  = (mesh->color.x == oldColor.x && mesh->rim_power == oldRimPower);
                    if (!matRes.has_value() || !appliedOk ||
                        !undoMat.has_value() || !undoMat.value() || !undoMatOk ||
                        !redoMat.has_value() || !redoMat.value() || !redoMatOk ||
                        !restoreMat.has_value() || !restoreMat.value() || !restMatOk) {
                        base::logError("Editor", "setEntityMaterial undo/redo smoke verification failed");
                        ok = false;
                    }
                }
            }

            // Test live Shader Hot-Reload on mesh3d.slang (0) and sprite2d.slang (3)
            if (ok) {
                const uint64_t retireValue = (frameState.nextTimelineValue > 1u) ? (frameState.nextTimelineValue - 1u) : 0u;
                const bool     meshReload  = reloadEditorShaders(device, frameTimeline, retireValue, resources, workspace, assetRegistry, 0);
                const bool     sprReload   = reloadEditorShaders(device, frameTimeline, retireValue, resources, workspace, assetRegistry, 3);
                if (!meshReload || !sprReload ||
                    workspace.shaderStatuses[0].reloadCount < 1u ||
                    workspace.shaderStatuses[3].reloadCount < 1u) {
                    base::logError("Editor", "Live shader hot-reload smoke verification failed (mesh={}, sprite={})", meshReload, sprReload);
                    ok = false;
                }
                else {
                    ok = runFrames(2u);
                }
            }

            static_cast<void>(device.waitIdle());
            static_cast<void>(device.collectDeferredDestructions());
            if (device.pendingDestructionCount() != 0u) {
                base::logError("Editor", "Pending deferred destructions leaked: {}", device.pendingDestructionCount());
                ok = false;
            }
            destroyEditorResources(device, resources);

            if (!verifyCleanShutdown(device, instance)) {
                ok = false;
            }

            if (ok) {
                const gfx::MemoryStats finalStats = device.memoryStats();
                const bool             anyFontTtf = fontSet.body.isTtf || fontSet.heading.isTtf || fontSet.monoSmall.isTtf;
                base::logInfo(
                    "Editor",
                    "Phase 7C Editor smoke passed (gpu='{}', dimension={}, font={}, hasIconTexture={}, spriteExportOk={}, meshReloads={}, spriteReloads={}, entities={}, behaviorNodes={}, behaviorEdges={}, spriteCountTarget={}, frames={}, totalDrawCalls={}, wireframeSupported={}, images={}, samplers={}, pipelines={}, shaders={}, buffers={}, bindless={}, allocations={}, pendingDestructions={}, valErrors={}, valWarnings={})",
                    adapterInfo.name,
                    editor::viewportDimensionName(workspace.viewportDimension),
                    anyFontTtf ? "TTF" : "Bitmap8x16",
                    workspace.hasIconTexture,
                    spriteSmokeOk,
                    workspace.shaderStatuses[0].reloadCount,
                    workspace.shaderStatuses[3].reloadCount,
                    workspace.scene.entityCount(),
                    workspace.scene.behaviorGraph().nodeCount(),
                    workspace.scene.behaviorGraph().edgeCount(),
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
                    finalStats.allocation_count,
                    device.pendingDestructionCount(),
                    instance.validationErrorCount(),
                    instance.validationWarningCount()
                );
            }
            else {
                exitCode = 1;
            }
        }

        window.requestClose();
        window_owner.reset();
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
        auto  context_owner = std::move(contextResult.value());
        auto& context       = *context_owner;

        const base::Flags<win::WindowFlag> windowFlags = win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi}));
        const win::WindowDesc              winDesc{
            .title  = "Arunimesta Editor — Phase 7C",
            .extent = win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };
        auto windowResult = context.createWindow(winDesc);
        if (!windowResult.has_value()) {
            base::logError("Editor", "Failed to create editor window: {}", windowResult.error().format());
            return 1;
        }
        auto  window_owner = std::move(windowResult.value());
        auto& window       = *window_owner;
        applyEditorWindowIcon(window);

        const aru::editor_app::EditorFontSet fontSet = aru::editor_app::loadEditorFontSet();

        auto uiContextResult = uiNs::createUiContext(uiNs::darkDefaultTheme());
        if (!uiContextResult.has_value()) {
            base::logError("Editor", "Failed to create UI context: {}", uiContextResult.error().format());
            return 1;
        }
        uiNs::handle::UiContext ui{*uiContextResult.value()};
        applyFontMetrics(ui, fontSet);

        editor::EditorWorkspaceState workspace{};
        if (const auto initRes = editor::initEditorWorkspace(workspace); !initRes.has_value()) {
            base::logError("Editor", "Failed to initialize editor workspace: {}", initRes.error().format());
            return 1;
        }

        aru::editor_app::RuntimeProcessLauncher runtimeLauncher{};
        const char*                             tempEnv = std::getenv("TEMP");
        const std::string                       playTempScenePath = (tempEnv != nullptr && tempEnv[0] != '\0')
            ? (std::string{tempEnv} + "\\aru_editor_play.arucsn")
            : std::string{"aru_editor_play.arucsn"};
        #if defined(ARU_RUNTIME_EXECUTABLE)
        constexpr std::string_view runtimeExePath = ARU_RUNTIME_EXECUTABLE;
        #else
        constexpr std::string_view runtimeExePath = "aru_sandbox.exe";
        #endif

        int exitCode = 0;
        {
            auto instanceResult = gfx::createInstance(gfx::InstanceDesc{.application_name = "Arunimesta Editor"});
            if (!instanceResult.has_value()) {
                base::logError("Editor", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }
            auto  instance_owner = std::move(instanceResult.value());
            auto& instance       = *instance_owner;

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Editor", "Failed to create surface: {}", surfaceResult.error().format());
                return 1;
            }
            auto  surface_owner = std::move(surfaceResult.value());
            auto& surface       = *surface_owner;

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Editor", "Failed to select GPU adapter: {}", adapterResult.error().format());
                return 1;
            }
            const gfx::AdapterInfo& adapterInfo = adapterResult.value().get().info();

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapter_index = adapterInfo.adapter_index}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Editor", "Failed to create device: {}", deviceResult.error().format());
                return 1;
            }
            auto  device_owner = std::move(deviceResult.value());
            auto& device       = *device_owner;

            auto gfxQueueRes = device.graphicsQueue();
            auto prsQueueRes = device.presentQueue();
            if (!gfxQueueRes.has_value() || !prsQueueRes.has_value()) {
                base::logError("Editor", "Failed to acquire graphics/present queues");
                return 1;
            }
            const gfx::Queue& graphicsQueue = gfxQueueRes.value().get();
            const gfx::Queue& presentQueue  = prsQueueRes.value().get();

            gfx::SwapchainDesc swapDesc{
                .desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapResult = device.createSwapchain(surface, swapDesc);
            if (!swapResult.has_value()) {
                base::logError("Editor", "Failed to create swapchain: {}", swapResult.error().format());
                return 1;
            }
            auto  swapchain_owner = std::move(swapResult.value());
            auto& swapchain       = *swapchain_owner;

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Editor", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            auto  timeline_owner = std::move(timelineResult.value());
            auto& frameTimeline  = *timeline_owner;

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            EditorGpuResources resources{};
            if (!initEditorResources(device, swapchain.format(), swapchain.extent(), fontSet, workspace, resources)) {
                return 1;
            }

            base::logInfo("Editor", "Interactive editor ready (gpu='{}', hasIconTexture={}, validation={})", adapterInfo.name, workspace.hasIconTexture, instance.isValidationActive());

            std::vector<GpuUiPrimitive>     uiPrimitives{};
            aru::math::Rect                 lastViewportBounds{};
            editor::EditorFrameStats        stats{};
            aru::engine::BehaviorInputState previewInputLatch{};
            aru::engine::AssetRegistry      assetRegistry{};
            std::array<uint64_t, 5>         shaderTimestamps{};
            for (size_t i = 0u; i < kEditorShaderSpecs.size(); ++i) {
                shaderTimestamps[i] = aru::editor_app::queryFileTimestamp(shaderSourcePath(kEditorShaderSpecs[i].name));
            }
            auto                            lastShaderPoll = std::chrono::steady_clock::now();
            bool                            needsRecreate  = false;
            bool                            prevLeftDown   = false;
            auto                            lastTime       = std::chrono::steady_clock::now();

            while (!window.shouldClose()) {
                const auto frameStart = std::chrono::steady_clock::now();

                const uiNs::UiRefreshMode refreshMode        = ui.refreshMode();
                const bool                activelySimulating = (workspace.previewState == editor::PreviewState::Previewing) || (workspace.draggingGizmoAxis != 0u);
                if (refreshMode == uiNs::UiRefreshMode::Auto && !activelySimulating && ui.refreshHint() == uiNs::FrameRefreshHint::Idle) {
                    context.waitEvents(250u);
                }
                else {
                    context.pollEvents();
                }

                workspace.runtimeGameRunning = runtimeLauncher.pollRunning();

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
                    swapDesc.desired_extent = gfx::Extent2D{.width = winExt.width, .height = winExt.height};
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

                ui.feedEvents(context.events());
                stepBehaviorSimulation(workspace, ui.input(), previewInputLatch, deltaSeconds);
                const float sceneTime = static_cast<float>(workspace.stepClock.elapsed_seconds);

                const gfx::Extent2D swapExt = swapchain.extent();
                const gfx::MemoryStats memStats = device.memoryStats();
                stats.fps                = (rawDelta > 0.0001f) ? (1.0f / rawDelta) : 0.0f;
                stats.gpuDrawCalls       = workspace.renderGraph.totalDrawCalls();
                stats.vramAllocatedBytes = memStats.allocated_bytes;
                stats.allocationCount    = memStats.allocation_count;
                stats.validationErrors   = instance.validationErrorCount();
                stats.validationWarnings = instance.validationWarningCount();
                stats.lastHint           = ui.refreshHint();

                if (resources.viewportExtent.width > 0u && resources.viewportExtent.height > 0u) {
                    const aru::math::Vec2 vpSize{static_cast<float>(resources.viewportExtent.width), static_cast<float>(resources.viewportExtent.height)};
                    workspace.camera2D.viewport_size = vpSize;
                    workspace.camera3D.viewport_size = vpSize;
                }

                if (workspace.autoWatchShaders) {
                    const auto watchNow = std::chrono::steady_clock::now();
                    if (std::chrono::duration<float>(watchNow - lastShaderPoll).count() >= 0.5f) {
                        lastShaderPoll             = watchNow;
                        const uint64_t retireValue = (frameState.nextTimelineValue > 1u) ? (frameState.nextTimelineValue - 1u) : 0u;
                        for (size_t i = 0u; i < kEditorShaderSpecs.size(); ++i) {
                            const uint64_t currentTs = aru::editor_app::queryFileTimestamp(shaderSourcePath(kEditorShaderSpecs[i].name));
                            if (currentTs != 0u && currentTs != shaderTimestamps[i]) {
                                shaderTimestamps[i] = currentTs;
                                static_cast<void>(reloadEditorShaders(device, frameTimeline, retireValue, resources, workspace, assetRegistry, static_cast<int>(i)));
                            }
                        }
                    }
                }

                ui.beginFrame(aru::math::Rect{0.0f, 0.0f, static_cast<float>(swapExt.width), static_cast<float>(swapExt.height)}, deltaSeconds);
                const uint64_t customSpriteId = resources.customSpriteTexture.isValid()
                    ? static_cast<uint64_t>(resources.customSpriteTexture.bindless_index)
                    : 0ull;
                const editor::EditorBuildResult built = editor::buildEditorWorkspace(ui, workspace, static_cast<uint64_t>(resources.viewportBindlessIndex), stats, customSpriteId);
                {
                    const win::InputState& in           = ui.input();
                    const bool             leftDown     = in.isMouseButtonDown(win::MouseButton::Left);
                    const bool             leftPressed  = leftDown && !prevLeftDown;
                    const bool             leftReleased = !leftDown && prevLeftDown;

                    if (workspace.viewportDimension == editor::ViewportDimension::Mode3D && workspace.draggingGizmoAxis != 0u) {
                        aru::engine::TransformComponent* tr = workspace.scene.isAlive(workspace.selectedEntity)
                            ? workspace.scene.transforms().get(workspace.selectedEntity)
                            : nullptr;
                        if (tr == nullptr) {
                            workspace.draggingGizmoAxis = 0u;
                        }
                        else {
                            const auto                 axis    = static_cast<editor::GizmoAxis>(workspace.draggingGizmoAxis);
                            const aru::math::Vec3      axisDir = editor::gizmoAxisDirection(axis);
                            const aru::render3d::Ray3D ray     = workspace.camera3D.screenPointToRay(built.viewport.localMousePos);
                            const float                param   = editor::projectRayOntoAxis(ray, workspace.gizmoDragStartTransform.position, axisDir);
                            const float                deltaS  = param - workspace.gizmoDragStartParam;

                            if (workspace.activeTransformTool == 2u) {
                                tr->rotation_euler = workspace.gizmoDragStartTransform.rotation_euler + axisDir * (deltaS * 1.5f);
                            }
                            else if (workspace.activeTransformTool == 3u) {
                                const aru::math::Vec3& baseScale = workspace.gizmoDragStartTransform.scale;
                                tr->scale                        = {
                                    std::max(0.1f, baseScale.x + axisDir.x * deltaS),
                                    std::max(0.1f, baseScale.y + axisDir.y * deltaS),
                                    std::max(0.1f, baseScale.z + axisDir.z * deltaS)
                                };
                            }
                            else {
                                tr->position = workspace.gizmoDragStartTransform.position + axisDir * deltaS;
                            }

                            if (leftReleased) {
                                const aru::engine::TransformComponent finalTransform = *tr;
                                static_cast<void>(editor::setEntityTransform(workspace, workspace.selectedEntity, workspace.gizmoDragStartTransform, finalTransform));
                                workspace.draggingGizmoAxis = 0u;
                            }
                        }
                    }
                    else {
                        if (leftReleased) {
                            workspace.draggingGizmoAxis = 0u;
                        }
                        if (built.viewport.hovered) {
                            const float scrollY = in.scrollDeltaY();
                            if (workspace.viewportDimension == editor::ViewportDimension::Mode3D) {
                                const bool hasGizmoTarget = workspace.gizmoEnabled &&
                                    workspace.scene.isAlive(workspace.selectedEntity) &&
                                    workspace.scene.transforms().has(workspace.selectedEntity);
                                if (hasGizmoTarget) {
                                    const aru::math::Vec3 gizmoOrigin = workspace.scene.worldPosition(workspace.selectedEntity);
                                    workspace.hoveredGizmoAxis        = static_cast<uint32_t>(editor::hitTestGizmoAxis(workspace.camera3D, gizmoOrigin, built.viewport.localMousePos));
                                }
                                else {
                                    workspace.hoveredGizmoAxis = 0u;
                                }

                                if (leftPressed) {
                                    if (workspace.hoveredGizmoAxis != 0u) {
                                        if (const aru::engine::TransformComponent* tr = workspace.scene.transforms().get(workspace.selectedEntity)) {
                                            const auto axis                   = static_cast<editor::GizmoAxis>(workspace.hoveredGizmoAxis);
                                            workspace.draggingGizmoAxis       = workspace.hoveredGizmoAxis;
                                            workspace.gizmoDragStartTransform = *tr;
                                            workspace.gizmoDragStartParam     = editor::projectRayOntoAxis(
                                                workspace.camera3D.screenPointToRay(built.viewport.localMousePos),
                                                workspace.gizmoDragStartTransform.position,
                                                editor::gizmoAxisDirection(axis)
                                            );
                                        }
                                    }
                                    else {
                                        const aru::engine::EntityId picked = editor::pickEntity3D(workspace.scene, workspace.camera3D, built.viewport.localMousePos);
                                        if (picked.isValid()) {
                                            workspace.selectedEntity = picked;
                                        }
                                    }
                                }

                                if (scrollY != 0.0f) {
                                    workspace.camera3D.zoom((scrollY > 0.0f) ? 0.90f : 1.11f);
                                }
                                const float dx = static_cast<float>(in.mouseDeltaX());
                                const float dy = static_cast<float>(in.mouseDeltaY());
                                if (dx != 0.0f || dy != 0.0f) {
                                    if (in.isMouseButtonDown(win::MouseButton::Right)) {
                                        workspace.camera3D.orbit(-dx * 0.006f, -dy * 0.006f);
                                    }
                                    else if (in.isMouseButtonDown(win::MouseButton::Middle)) {
                                        const float panScale = workspace.camera3D.safeDistance() * 0.0018f;
                                        workspace.camera3D.pan(-dx * panScale, dy * panScale);
                                    }
                                }
                            }
                            else {
                                workspace.hoveredGizmoAxis = 0u;
                                if (leftPressed) {
                                    const aru::engine::EntityId picked = editor::pickEntity2D(workspace.scene, workspace.camera2D, built.viewport.localMousePos);
                                    if (picked.isValid()) {
                                        workspace.selectedEntity = picked;
                                    }
                                }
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
                        }
                        else {
                            workspace.hoveredGizmoAxis = 0u;
                        }
                    }

                    prevLeftDown = leftDown;
                }
                bool requestLaunchRuntime = built.requestLaunchRuntime;
                bool requestStopRuntime   = built.requestStopRuntime;
                bool themeChanged         = built.themeChanged;
                {
                    const win::InputState& in        = ui.input();
                    const bool             ctrlDown  = in.isKeyDown(win::KeyCode::LeftControl) || in.isKeyDown(win::KeyCode::RightControl);
                    const bool             shiftDown = in.isKeyDown(win::KeyCode::LeftShift) || in.isKeyDown(win::KeyCode::RightShift);

                    if (ctrlDown && !shiftDown && in.isKeyPressed(win::KeyCode::Z)) {
                        const bool prevDarkTheme = workspace.darkTheme;
                        if (const auto undoRes = workspace.commandHistory.undo(); !undoRes.has_value()) {
                            base::logWarn("Editor", "Ctrl+Z undo failed: {}", undoRes.error().format());
                        }
                        if (workspace.darkTheme != prevDarkTheme) {
                            ui.setTheme(workspace.darkTheme ? uiNs::darkDefaultTheme() : uiNs::wireframeNeutralTheme());
                            themeChanged = true;
                        }
                    }
                    else if ((ctrlDown && in.isKeyPressed(win::KeyCode::Y)) || (ctrlDown && shiftDown && in.isKeyPressed(win::KeyCode::Z))) {
                        const bool prevDarkTheme = workspace.darkTheme;
                        if (const auto redoRes = workspace.commandHistory.redo(); !redoRes.has_value()) {
                            base::logWarn("Editor", "Redo shortcut failed: {}", redoRes.error().format());
                        }
                        if (workspace.darkTheme != prevDarkTheme) {
                            ui.setTheme(workspace.darkTheme ? uiNs::darkDefaultTheme() : uiNs::wireframeNeutralTheme());
                            themeChanged = true;
                        }
                    }
                    else if (ctrlDown && in.isKeyPressed(win::KeyCode::S)) {
                        if (const auto saveRes = editor::saveActiveScene(workspace); !saveRes.has_value()) {
                            base::logError("Editor", "Ctrl+S failed to save active scene '{}': {}", workspace.activeScenePath, saveRes.error().format());
                            editor::pushEditorToast(workspace, "Save scene failed", true);
                        }
                        else {
                            editor::pushEditorToast(workspace, "Scene saved");
                        }
                    }
                    else if (ctrlDown && in.isKeyPressed(win::KeyCode::O) && !ui.wantsTextInput()) {
                        if (const auto loadRes = editor::loadActiveScene(workspace); !loadRes.has_value()) {
                            base::logError("Editor", "Ctrl+O failed to open active scene '{}': {}", workspace.activeScenePath, loadRes.error().format());
                            editor::pushEditorToast(workspace, "Open scene failed", true);
                        }
                        else {
                            editor::pushEditorToast(workspace, "Scene loaded");
                        }
                    }
                    else if (ctrlDown && in.isKeyPressed(win::KeyCode::N) && !ui.wantsTextInput()) {
                        aru::engine::seedDefaultShowcaseScene(workspace.scene);
                        workspace.sceneName  = "Default Showcase";
                        workspace.sceneDirty = false;
                        editor::pushEditorToast(workspace, "New scene created");
                    }

                    if (in.isKeyPressed(win::KeyCode::F5)) {
                        if (workspace.runtimeGameRunning) {
                            requestStopRuntime = true;
                        }
                        else {
                            requestLaunchRuntime = true;
                        }
                    }

                    const bool overlayOpen = workspace.commandPaletteOpen ||
                                             workspace.settingsPopoverOpen ||
                                             workspace.materialPickerOpen ||
                                             workspace.graphContextMenuOpen;
                    if (!ctrlDown && !ui.wantsTextInput() && !overlayOpen) {
                        if (in.isKeyPressed(win::KeyCode::Space)) {
                            if (workspace.previewState == editor::PreviewState::Previewing) {
                                editor::pausePreview(workspace);
                            }
                            else {
                                static_cast<void>(editor::startPreview(workspace));
                            }
                        }
                        else if (in.isKeyPressed(win::KeyCode::F)) {
                            editor::focusCameraOnSelectedEntity(workspace);
                        }
                        else if (in.isKeyPressed(win::KeyCode::G)) {
                            static_cast<void>(editor::setPassEnabled(workspace, workspace.grid3dPassId, !workspace.gridEnabled));
                        }
                        else if (workspace.previewState == editor::PreviewState::Editing) {
                            if (in.isKeyPressed(win::KeyCode::Q)) {
                                workspace.activeTransformTool = 0u;
                            }
                            else if (in.isKeyPressed(win::KeyCode::W)) {
                                workspace.activeTransformTool = 1u;
                            }
                            else if (in.isKeyPressed(win::KeyCode::E)) {
                                workspace.activeTransformTool = 2u;
                            }
                            else if (in.isKeyPressed(win::KeyCode::R)) {
                                workspace.activeTransformTool = 3u;
                            }
                            else if (in.isKeyPressed(win::KeyCode::Delete)) {
                                if (workspace.behaviorCanvasHovered && workspace.selectedBehaviorNodeId != 0u) {
                                    static_cast<void>(editor::removeBehaviorNode(workspace, workspace.selectedBehaviorNodeId));
                                    editor::pushEditorToast(workspace, "Node deleted (Ctrl+Z)");
                                }
                                else if (workspace.scene.isAlive(workspace.selectedEntity)) {
                                    if (const auto delRes = editor::deleteEntity(workspace, workspace.selectedEntity); !delRes.has_value()) {
                                        base::logError("Editor", "Delete shortcut failed to delete entity: {}", delRes.error().format());
                                    }
                                    else {
                                        editor::pushEditorToast(workspace, "Entity deleted (Ctrl+Z)");
                                    }
                                }
                            }
                        }
                    }
                }
                if (themeChanged) {
                    applyFontMetrics(ui, fontSet);
                }
                if (requestLaunchRuntime) {
                    const auto saveRes = aru::engine::saveSceneFile(workspace.scene, playTempScenePath, workspace.sceneName);
                    if (!saveRes.has_value()) {
                        base::logError("Editor", "Failed to save temporary play scene '{}': {}", playTempScenePath, saveRes.error().format());
                    }
                    else {
                        const auto launchRes = runtimeLauncher.launch(runtimeExePath, playTempScenePath);
                        if (!launchRes.has_value()) {
                            base::logError("Editor", "Failed to launch runtime '{}': {}", runtimeExePath, launchRes.error().format());
                        }
                        else {
                            base::logInfo("Editor", "Launched standalone runtime '{}' --scene '{}'", runtimeExePath, playTempScenePath);
                        }
                    }
                    workspace.runtimeGameRunning = runtimeLauncher.pollRunning();
                }
                if (requestStopRuntime) {
                    runtimeLauncher.stop();
                    std::remove(playTempScenePath.c_str());
                    workspace.runtimeGameRunning = false;
                    base::logInfo("Editor", "Stopped standalone runtime");
                }
                if (built.requestReloadShaders) {
                    const uint64_t retireValue = (frameState.nextTimelineValue > 1u) ? (frameState.nextTimelineValue - 1u) : 0u;
                    static_cast<void>(reloadEditorShaders(device, frameTimeline, retireValue, resources, workspace, assetRegistry, -1));
                    for (size_t i = 0u; i < kEditorShaderSpecs.size(); ++i) {
                        shaderTimestamps[i] = aru::editor_app::queryFileTimestamp(shaderSourcePath(kEditorShaderSpecs[i].name));
                    }
                    lastShaderPoll = std::chrono::steady_clock::now();
                }
                if (built.requestExportSpritePng) {
                    const bool exported = aru::editor_app::writeRgba8PngFile(
                        workspace.spriteExportPath.c_str(),
                        workspace.spriteCanvas.width,
                        workspace.spriteCanvas.height,
                        workspace.spriteCanvas.pixels.data()
                    );
                    if (exported) {
                        base::logInfo("Editor", "Exported custom sprite PNG -> '{}' ({}x{})", workspace.spriteExportPath, workspace.spriteCanvas.width, workspace.spriteCanvas.height);
                    }
                    else {
                        base::logError("Editor", "Failed to export custom sprite PNG -> '{}'", workspace.spriteExportPath);
                    }
                }
                if (built.requestExit) {
                    window.requestClose();
                }
                const bool stillSimulating = (workspace.previewState == editor::PreviewState::Previewing) || (workspace.draggingGizmoAxis != 0u);
                if (stillSimulating) {
                    ui.requestContinuousRefresh();
                }
                ui.endFrame();

                if (!syncCustomSpriteTexture(device, workspace.spriteCanvas, resources)) {
                    exitCode = 1;
                    break;
                }

                lastViewportBounds        = built.viewport.bounds;
                const uint32_t uiCmdCount = static_cast<uint32_t>(ui.drawCommands().size());
                stats.drawCommands        = uiCmdCount;
                stats.layoutNodes         = ui.layoutNodeCount();

                expandDrawCommands(ui, resources, fontSet, uiPrimitives);
                const FrameOutcome outcome = renderEditorFrame(device, swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, resources, workspace, sceneTime, uiPrimitives, uiCmdCount, needsRecreate);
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
            static_cast<void>(device.collectDeferredDestructions());
            destroyEditorResources(device, resources);

            if (!verifyCleanShutdown(device, instance)) {
                exitCode = 1;
            }
        }

        runtimeLauncher.stop();
        std::remove(playTempScenePath.c_str());
        window_owner.reset();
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
