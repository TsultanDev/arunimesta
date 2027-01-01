#include "test_harness.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

import aru;

namespace {
    namespace base     = aru::base;
    namespace math     = aru::math;
    namespace win      = aru::windowing;
    namespace gfx      = aru::graphics;
    namespace renderer = aru::renderer;
    namespace render2d = aru::render2d;
    namespace render3d = aru::render3d;

    [[nodiscard]] bool approxEq(float a, float b, float eps = 1e-3f) noexcept {
        return std::fabs(a - b) <= eps;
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

    [[nodiscard]] std::vector<std::byte> readBinaryFile(std::string_view path) {
        std::ifstream file{std::string{path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return {};
        }

        const std::streampos endPos = file.tellg();
        if (endPos <= 0) {
            return {};
        }

        const auto             fileSize = static_cast<size_t>(endPos);
        std::vector<std::byte> bytes(fileSize);
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(fileSize))) {
            return {};
        }

        return bytes;
    }

    [[nodiscard]] std::vector<uint32_t> loadShaderSpirv(std::string_view fileName) {
#if defined(ARU_SHADERS_DIR)
        std::vector<uint32_t> words = readSpirvFile(std::string{ARU_SHADERS_DIR} + "/" + std::string{fileName});
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile(std::string{"shaders/"} + std::string{fileName});
    }

    [[nodiscard]] std::vector<uint32_t> loadSprite2dSpirv() {
        return loadShaderSpirv("sprite2d.spv");
    }

    [[nodiscard]] std::string iconAssetPath() {
#if defined(ARU_ASSETS_DIR)
        return std::string{ARU_ASSETS_DIR "/icon.png"};
#else
        return std::string{"assets/icon.png"};
#endif
    }
}

static_assert(!std::is_polymorphic_v<renderer::RenderGraph>);
static_assert(!std::is_polymorphic_v<renderer::RenderPassInfo>);
static_assert(!std::is_polymorphic_v<render2d::Camera2D>);
static_assert(!std::is_polymorphic_v<render2d::SpriteDesc>);
static_assert(!std::is_polymorphic_v<render2d::Texture2D>);
static_assert(!std::is_polymorphic_v<render2d::SpriteBatch>);
static_assert(!std::is_polymorphic_v<render2d::handle::SpriteBatch>);

static_assert(base::PinnedDataClass<render2d::SpriteBatch>);
static_assert(std::is_trivially_copyable_v<render2d::Camera2D>);

static_assert(!std::is_polymorphic_v<render3d::Camera3D>);
static_assert(!std::is_polymorphic_v<render3d::Vertex3D>);
static_assert(!std::is_polymorphic_v<render3d::MeshData>);
static_assert(!std::is_polymorphic_v<render3d::GpuMesh>);
static_assert(!std::is_polymorphic_v<render3d::Renderer3D>);
static_assert(!std::is_polymorphic_v<render3d::handle::Renderer3D>);

static_assert(std::is_trivially_copyable_v<render3d::Ray3D>);
static_assert(std::is_trivially_copyable_v<render3d::Camera3D>);
static_assert(sizeof(render3d::Vertex3D) == 48u);
static_assert(std::is_trivially_copyable_v<render3d::Vertex3D>);
static_assert(base::PinnedDataClass<render3d::Renderer3D>);

ARU_TEST("renderer.RenderGraph lifecycle and pass stats") {
    renderer::RenderGraph graph{};
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    ARU_EXPECT(graph.findPass(renderer::invalidRenderPassId) == nullptr);
    ARU_EXPECT(graph.findPass(999u) == nullptr);
    ARU_EXPECT(graph.findPassByName("Missing") == nullptr);
    ARU_EXPECT(!graph.setPassEnabled(renderer::invalidRenderPassId, false));
    ARU_EXPECT(!graph.setPassClearColor(renderer::invalidRenderPassId, gfx::ClearColor{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(!graph.recordPassStats(renderer::invalidRenderPassId, 1u, 1u));

    const renderer::RenderPassId p2d = graph.addPass(renderer::RenderPassDesc{
        .name       = "Sprite2DPass",
        .kind       = renderer::RenderPassKind::Scene2D,
        .enabled    = true,
        .vulkanOnly = false,
        .clearColor = {0.1f, 0.2f, 0.3f, 1.0f}
    });
    const renderer::RenderPassId pTri = graph.addPass(renderer::RenderPassDesc{
        .name       = "TrianglePass",
        .kind       = renderer::RenderPassKind::Custom,
        .enabled    = true,
        .vulkanOnly = true,
        .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}
    });
    const renderer::RenderPassId pUi = graph.addPass(renderer::RenderPassDesc{
        .name       = "UiComposite",
        .kind       = renderer::RenderPassKind::UiOverlay,
        .enabled    = true,
        .vulkanOnly = false,
        .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}
    });

    ARU_EXPECT(p2d != renderer::invalidRenderPassId);
    ARU_EXPECT(pTri != renderer::invalidRenderPassId);
    ARU_EXPECT(pUi != renderer::invalidRenderPassId);
    ARU_EXPECT(p2d != pTri && pTri != pUi);
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(3u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(3u));

    const renderer::RenderPassInfo* foundById   = graph.findPass(pTri);
    const renderer::RenderPassInfo* foundByName = graph.findPassByName("Sprite2DPass");
    ARU_EXPECT(foundById != nullptr && foundById->name == "TrianglePass" && foundById->vulkanOnly);
    ARU_EXPECT(foundByName != nullptr && foundByName->id == p2d && foundByName->kind == renderer::RenderPassKind::Scene2D);

    ARU_EXPECT(graph.setPassClearColor(p2d, gfx::ClearColor{0.4f, 0.5f, 0.6f, 0.9f}));
    foundById = graph.findPass(p2d);
    ARU_EXPECT(foundById != nullptr);
    if (foundById != nullptr) {
        ARU_EXPECT(approxEq(foundById->clearColor.r, 0.4f));
        ARU_EXPECT(approxEq(foundById->clearColor.g, 0.5f));
        ARU_EXPECT(approxEq(foundById->clearColor.b, 0.6f));
        ARU_EXPECT(approxEq(foundById->clearColor.a, 0.9f));
    }

    ARU_EXPECT(graph.recordPassStats(p2d, 1u, 1024u));
    ARU_EXPECT(graph.recordPassStats(pTri, 3u, 9u));
    ARU_EXPECT(graph.recordPassStats(pUi, 2u, 250u));
    ARU_EXPECT(!graph.recordPassStats(999u, 5u, 5u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{6u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{1283u});

    // Disabled passes must be excluded from enabledPassCount, totalDrawCalls, and totalPrimitives.
    ARU_EXPECT(graph.setPassEnabled(pTri, false));
    ARU_EXPECT(!graph.setPassEnabled(999u, false));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{3u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{1274u});

    graph.beginFrameStats();
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    const renderer::RenderPassInfo* pTriAfterReset = graph.findPass(pTri);
    ARU_EXPECT(pTriAfterReset != nullptr && !pTriAfterReset->enabled);
    ARU_EXPECT(pTriAfterReset != nullptr && pTriAfterReset->drawCalls == 0u && pTriAfterReset->primitives == 0u);

    graph.clear();
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    ARU_EXPECT(graph.findPass(p2d) == nullptr);
}

ARU_TEST("renderer.Camera2D ortho, screenToWorld, worldToScreen, pan, and zoomAt") {
    render2d::Camera2D cam{
        .position        = {125.5f, -64.25f},
        .rotationRadians = 0.63f,
        .zoom            = 2.25f,
        .viewportSize    = {1280.0f, 720.0f}
    };

    // Exact round-trip: screenToWorld(worldToScreen(p)) and worldToScreen(screenToWorld(s)).
    const math::Vec2 worldSample{310.75f, 92.5f};
    const math::Vec2 toScreen  = cam.worldToScreen(worldSample);
    const math::Vec2 backWorld = cam.screenToWorld(toScreen);
    ARU_EXPECT(approxEq(backWorld.x, worldSample.x));
    ARU_EXPECT(approxEq(backWorld.y, worldSample.y));

    const math::Vec2 screenSample{213.0f, 541.0f};
    const math::Vec2 toWorld    = cam.screenToWorld(screenSample);
    const math::Vec2 backScreen = cam.worldToScreen(toWorld);
    ARU_EXPECT(approxEq(backScreen.x, screenSample.x));
    ARU_EXPECT(approxEq(backScreen.y, screenSample.y));

    // Vulkan NDC Y-down check for projectionMatrix(): +halfH -> -1.0 (top), -halfH -> +1.0 (bottom).
    const float      halfH     = cam.viewportSize.y * 0.5f;
    const math::Mat4 proj      = cam.projectionMatrix();
    const math::Vec4 topNdc    = proj * math::Vec4{0.0f, halfH, 0.0f, 1.0f};
    const math::Vec4 bottomNdc = proj * math::Vec4{0.0f, -halfH, 0.0f, 1.0f};
    ARU_EXPECT(approxEq(topNdc.y, -1.0f));
    ARU_EXPECT(approxEq(bottomNdc.y, 1.0f));

    // pan() adds directly in world space.
    const math::Vec2 posBeforePan = cam.position;
    const math::Vec2 worldDelta{15.0f, -22.5f};
    cam.pan(worldDelta);
    ARU_EXPECT(approxEq(cam.position.x, posBeforePan.x + worldDelta.x));
    ARU_EXPECT(approxEq(cam.position.y, posBeforePan.y + worldDelta.y));

    // panByScreenDelta() under rotation + zoom keeps the grabbed world point under the moved cursor.
    const math::Vec2 dragStartScreen{400.0f, 300.0f};
    const math::Vec2 screenDragDelta{120.0f, -75.0f};
    const math::Vec2 grabbedWorld = cam.screenToWorld(dragStartScreen);
    cam.panByScreenDelta(screenDragDelta);
    const math::Vec2 worldUnderCursor = cam.screenToWorld(dragStartScreen + screenDragDelta);
    ARU_EXPECT(approxEq(worldUnderCursor.x, grabbedWorld.x));
    ARU_EXPECT(approxEq(worldUnderCursor.y, grabbedWorld.y));

    // zoomAt() preserves the world coordinate at the anchor point.
    const math::Vec2 anchorScreen{920.0f, 180.0f};
    const math::Vec2 anchorWorldBefore = cam.screenToWorld(anchorScreen);
    cam.zoomAt(1.8f, anchorScreen);
    const math::Vec2 anchorWorldAfter = cam.screenToWorld(anchorScreen);
    ARU_EXPECT(approxEq(cam.zoom, 2.25f * 1.8f));
    ARU_EXPECT(approxEq(anchorWorldAfter.x, anchorWorldBefore.x));
    ARU_EXPECT(approxEq(anchorWorldAfter.y, anchorWorldBefore.y));

    // Negative, zero, NaN, and Inf factors are ignored safely.
    const float      savedZoom = cam.zoom;
    const math::Vec2 savedPos  = cam.position;
    cam.zoomAt(-3.0f, anchorScreen);
    cam.zoomAt(0.0f, anchorScreen);
    cam.zoomAt(std::numeric_limits<float>::quiet_NaN(), anchorScreen);
    cam.zoomAt(std::numeric_limits<float>::infinity(), anchorScreen);
    ARU_EXPECT(approxEq(cam.zoom, savedZoom));
    ARU_EXPECT(approxEq(cam.position.x, savedPos.x));
    ARU_EXPECT(approxEq(cam.position.y, savedPos.y));

    // zoomAt() clamps safely at 0.05f while preserving anchor point.
    const math::Vec2 clampAnchorBefore = cam.screenToWorld(anchorScreen);
    cam.zoomAt(0.001f, anchorScreen);
    const math::Vec2 clampAnchorAfter = cam.screenToWorld(anchorScreen);
    ARU_EXPECT(approxEq(cam.zoom, 0.05f));
    ARU_EXPECT(approxEq(cam.safeZoom(), 0.05f));
    ARU_EXPECT(approxEq(clampAnchorAfter.x, clampAnchorBefore.x));
    ARU_EXPECT(approxEq(clampAnchorAfter.y, clampAnchorBefore.y));
}

ARU_TEST("renderer.Texture2D stb_image decode and procedural fallback") {
    const std::string iconPath = iconAssetPath();
    const auto        decoded  = render2d::decodeImageFile(iconPath);
    ARU_EXPECT(decoded.has_value());
    if (decoded.has_value()) {
        ARU_EXPECT(decoded->width > 0u);
        ARU_EXPECT(decoded->height > 0u);
        const size_t expectedBytes = static_cast<size_t>(decoded->width) * static_cast<size_t>(decoded->height) * 4u;
        ARU_EXPECT_EQ(decoded->rgba8Pixels.size(), expectedBytes);
    }

    const std::vector<std::byte> iconBytes = readBinaryFile(iconPath);
    ARU_EXPECT(!iconBytes.empty());
    if (!iconBytes.empty()) {
        const auto decodedMem = render2d::decodeImageMemory(iconBytes);
        ARU_EXPECT(decodedMem.has_value());
        if (decodedMem.has_value() && decoded.has_value()) {
            ARU_EXPECT_EQ(decodedMem->width, decoded->width);
            ARU_EXPECT_EQ(decodedMem->height, decoded->height);
            ARU_EXPECT_EQ(decodedMem->rgba8Pixels.size(), decoded->rgba8Pixels.size());
        }
    }

    const auto emptyPath = render2d::decodeImageFile("");
    ARU_EXPECT(!emptyPath.has_value());
    if (!emptyPath.has_value()) {
        ARU_EXPECT_EQ(emptyPath.error().code, base::ErrorCode::InvalidArgument);
    }

    const auto emptyMem = render2d::decodeImageMemory(std::span<const std::byte>{});
    ARU_EXPECT(!emptyMem.has_value());
    if (!emptyMem.has_value()) {
        ARU_EXPECT_EQ(emptyMem.error().code, base::ErrorCode::InvalidArgument);
    }

    const auto missingPath = render2d::decodeImageFile(iconPath + ".nonexistent_qa_file.png");
    ARU_EXPECT(!missingPath.has_value());
    if (!missingPath.has_value()) {
        ARU_EXPECT_EQ(missingPath.error().code, base::ErrorCode::IoFailure);
    }

    const std::array<std::byte, 12> corruptBytes{
        std::byte{0xDE}, std::byte{0xAD}, std::byte{0xBE}, std::byte{0xEF},
        std::byte{0x01}, std::byte{0x02}, std::byte{0x03}, std::byte{0x04},
        std::byte{0xFF}, std::byte{0xAA}, std::byte{0x55}, std::byte{0x11}
    };
    const auto corruptMem = render2d::decodeImageMemory(corruptBytes);
    ARU_EXPECT(!corruptMem.has_value());
    if (!corruptMem.has_value()) {
        ARU_EXPECT_EQ(corruptMem.error().code, base::ErrorCode::IoFailure);
    }

    const render2d::DecodedImage checker = render2d::makeCheckerboardImage(64u, 64u, 8u);
    ARU_EXPECT_EQ(checker.width, 64u);
    ARU_EXPECT_EQ(checker.height, 64u);
    ARU_EXPECT_EQ(checker.rgba8Pixels.size(), static_cast<size_t>(64u * 64u * 4u));
    ARU_EXPECT(checker.rgba8Pixels[0] != checker.rgba8Pixels[8u * 4u]);
}

ARU_TEST("renderer.SpriteBatch 1024 sprites in 1 GPU draw call") {
    const std::vector<uint32_t> spirvWords = loadSprite2dSpirv();
    ARU_EXPECT(!spirvWords.empty());
    if (spirvWords.empty()) {
        return;
    }

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaRendererTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        auto instResult = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaRendererTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }
        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        auto deviceResult = inst.createDevice(gfx::DeviceDesc{
            .adapter_index                    = adapterResult->get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        }, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (!gfxQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();

        const auto samplerResult = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        ARU_EXPECT(samplerResult.has_value());
        if (!samplerResult.has_value()) {
            return;
        }
        gfx::SamplerHandle sampler = samplerResult.value();

        // Error path: mismatched pixel byte size -> InvalidArgument.
        render2d::DecodedImage badSizeImg{};
        badSizeImg.width  = 4u;
        badSizeImg.height = 4u;
        badSizeImg.rgba8Pixels.resize(12u);
        const auto badSizeRes = render2d::createTexture2D(device, sampler, badSizeImg);
        ARU_EXPECT(!badSizeRes.has_value());
        if (!badSizeRes.has_value()) {
            ARU_EXPECT_EQ(badSizeRes.error().code, base::ErrorCode::InvalidArgument);
        }

        // Error path: invalid sampler handle -> InvalidHandle.
        const render2d::DecodedImage validImg    = render2d::makeCheckerboardImage(8u, 8u, 2u);
        const auto                   badSampRes  = render2d::createTexture2D(device, gfx::SamplerHandle{}, validImg);
        ARU_EXPECT(!badSampRes.has_value());
        if (!badSampRes.has_value()) {
            ARU_EXPECT_EQ(badSampRes.error().code, base::ErrorCode::InvalidHandle);
        }

        auto iconResult = render2d::loadTexture2D(device, sampler, iconAssetPath());
        ARU_EXPECT(iconResult.has_value());
        if (!iconResult.has_value()) {
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        render2d::Texture2D iconTexture = iconResult.value();
        ARU_EXPECT(iconTexture.isValid());
        ARU_EXPECT(iconTexture.bindlessIndex != gfx::invalid_bindless_index);

        // Start with capacity 256 so submitting 1024 sprites forces dynamic buffer growth.
        auto batchResult = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
            .colorFormat           = gfx::Format::R8G8B8A8Unorm,
            .shaderSpirvWords      = std::span{spirvWords},
            .maxFramesInFlight     = 1u,
            .initialSpriteCapacity = 256u
        });
        ARU_EXPECT(batchResult.has_value());
        if (!batchResult.has_value()) {
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        render2d::SpriteBatchOwner    batchOwner = std::move(batchResult.value());
        render2d::handle::SpriteBatch spriteBatch{*batchOwner};

        constexpr gfx::Extent2D                targetExtent{256u, 256u};
        const base::Flags<gfx::ImageUsageFlag> targetUsage = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto                             targetRes   = device.createImage(gfx::ImageDesc{
            .extent = targetExtent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = targetUsage
        });
        ARU_EXPECT(targetRes.has_value());
        if (!targetRes.has_value()) {
            spriteBatch.destroy(device);
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        gfx::ImageHandle offscreenTarget = targetRes.value();

        auto poolRes = device.createCommandPool();
        auto semRes  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(poolRes.has_value() && semRes.has_value());
        if (!poolRes.has_value() || !semRes.has_value()) {
            if (semRes.has_value()) {
                semRes->reset();
            }
            if (poolRes.has_value()) {
                poolRes->reset();
            }
            static_cast<void>(device.destroyImage(offscreenTarget));
            spriteBatch.destroy(device);
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }

        auto  pool_owner = std::move(poolRes.value());
        auto& cmdPool    = *pool_owner;
        auto  sem_owner  = std::move(semRes.value());
        auto& timeline   = *sem_owner;
        auto  cmdRes     = cmdPool.allocateCommandBuffer();
        ARU_EXPECT(cmdRes.has_value());
        if (!cmdRes.has_value()) {
            sem_owner.reset();
            pool_owner.reset();
            static_cast<void>(device.destroyImage(offscreenTarget));
            spriteBatch.destroy(device);
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        auto  cmd_owner = std::move(cmdRes.value());
        auto& cmd       = *cmd_owner;

        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(offscreenTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(cmd.beginRendering(offscreenTarget, gfx::ColorAttachmentDesc{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::Store,
            .clear_color = {0.05f, 0.06f, 0.09f, 1.0f}
        }).has_value());

        render2d::Camera2D cam{};
        cam.viewportSize = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};

        // Flush with 0 sprites returns 0 draw calls.
        spriteBatch.begin(cam);
        spriteBatch.end();
        const auto zeroSpriteFlush = spriteBatch.flush(device, cmd, 0u, targetExtent);
        ARU_EXPECT(zeroSpriteFlush.has_value());
        if (zeroSpriteFlush.has_value()) {
            ARU_EXPECT_EQ(zeroSpriteFlush.value(), uint32_t{0u});
        }

        // Submit 1,024 sprites with mixed sortLayer and mixed textured/untextured indices.
        constexpr uint32_t spriteTotal = 1024u;
        spriteBatch.begin(cam);
        for (uint32_t i = 0u; i < spriteTotal; ++i) {
            const float x          = -120.0f + static_cast<float>(i % 32u) * 7.5f;
            const float y          = -120.0f + static_cast<float>(i / 32u) * 7.5f;
            const bool  isTextured = (i & 1u) == 0u;
            spriteBatch.drawSprite(render2d::SpriteDesc{
                .position             = {x, y},
                .size                 = {6.0f, 6.0f},
                .origin               = {0.5f, 0.5f},
                .rotationRadians      = static_cast<float>(i % 16u) * 0.1f,
                .uvMin                = {0.0f, 0.0f},
                .uvMax                = {1.0f, 1.0f},
                .color                = {1.0f, isTextured ? 1.0f : 0.6f, isTextured ? 1.0f : 0.3f, 1.0f},
                .bindlessTextureIndex = isTextured ? iconTexture.bindlessIndex : 0u,
                .sortLayer            = static_cast<float>((spriteTotal - i) % 8u)
            });
        }
        spriteBatch.end();

        // Flush with Extent2D{0, 0} returns 0 draw calls without failing.
        const auto zeroExtentFlush = spriteBatch.flush(device, cmd, 0u, gfx::Extent2D{0u, 0u});
        ARU_EXPECT(zeroExtentFlush.has_value());
        if (zeroExtentFlush.has_value()) {
            ARU_EXPECT_EQ(zeroExtentFlush.value(), uint32_t{0u});
        }

        // Actual flush: all 1,024 sprites must be emitted in 1 GPU draw call.
        const auto flushRes = spriteBatch.flush(device, cmd, 0u, targetExtent);
        cmd.endRendering();
        ARU_EXPECT(flushRes.has_value());
        if (flushRes.has_value()) {
            ARU_EXPECT_EQ(flushRes.value(), uint32_t{1u});
        }
        ARU_EXPECT_EQ(spriteBatch.spriteCount(), spriteTotal);
        ARU_EXPECT_EQ(spriteBatch.lastDrawCallCount(), uint32_t{1u});

        ARU_EXPECT(cmd.transitionImage(offscreenTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());
        ARU_EXPECT(cmd.end().has_value());

        const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>  signalOps{
            gfx::TimelineSemaphoreOp{
                .semaphore = &timeline,
                .value     = 1u,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmdBuffers},
            .signal_timeline_semaphores = std::span{signalOps}
        }).has_value());
        ARU_EXPECT(timeline.wait(1u).has_value());
        ARU_EXPECT(device.waitIdle().has_value());

        spriteBatch.destroy(device);
        render2d::destroyTexture2D(device, iconTexture);
        static_cast<void>(device.destroySampler(sampler));
        static_cast<void>(device.destroyImage(offscreenTarget));
        cmd_owner.reset();
        pool_owner.reset();
        sem_owner.reset();

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("renderer.Camera3D orbit, pan, zoom, and Vulkan NDC projection") {
    render3d::Camera3D cam{};
    cam.viewportSize = {1600.0f, 900.0f};

    // Basis vectors: unit length and mutually orthogonal
    const math::Vec3 fwd   = cam.forward();
    const math::Vec3 right = cam.right();
    const math::Vec3 up    = cam.up();
    ARU_EXPECT(approxEq(math::length(fwd), 1.0f));
    ARU_EXPECT(approxEq(math::length(right), 1.0f));
    ARU_EXPECT(approxEq(math::length(up), 1.0f));
    ARU_EXPECT(approxEq(math::dot(fwd, right), 0.0f));
    ARU_EXPECT(approxEq(math::dot(fwd, up), 0.0f));
    ARU_EXPECT(approxEq(math::dot(right, up), 0.0f));

    // Distance between position() and target equals safeDistance()
    ARU_EXPECT(approxEq(math::length(cam.position() - cam.target), cam.safeDistance()));

    // Vulkan NDC projection check: [0, 1] depth and Y-flip (+Y view -> -Y NDC)
    const math::Mat4 proj     = cam.projectionMatrix();
    const math::Vec4 nearClip = proj * math::Vec4{0.0f, 0.0f, -cam.nearPlane, 1.0f};
    const math::Vec4 farClip  = proj * math::Vec4{0.0f, 0.0f, -cam.farPlane, 1.0f};
    const math::Vec4 upClip   = proj * math::Vec4{0.0f, 1.0f, -5.0f, 1.0f};
    ARU_EXPECT(nearClip.w > 0.0f && farClip.w > 0.0f && upClip.w > 0.0f);
    ARU_EXPECT(approxEq(nearClip.z / nearClip.w, 0.0f));
    ARU_EXPECT(approxEq(farClip.z / farClip.w, 1.0f));
    ARU_EXPECT((upClip.y / upClip.w) < 0.0f);

    // orbit() clamps pitchRadians within [-1.48f, 1.48f]
    const float yawBefore = cam.yawRadians;
    cam.orbit(0.25f, 10.0f);
    ARU_EXPECT(approxEq(cam.yawRadians, yawBefore + 0.25f));
    ARU_EXPECT(approxEq(cam.pitchRadians, 1.48f));
    cam.orbit(-0.50f, -20.0f);
    ARU_EXPECT(approxEq(cam.yawRadians, yawBefore - 0.25f));
    ARU_EXPECT(approxEq(cam.pitchRadians, -1.48f));

    // pan() shifts target along right and up
    const math::Vec3 targetBefore = cam.target;
    const math::Vec3 rightBefore  = cam.right();
    const math::Vec3 upBefore     = cam.up();
    cam.pan(2.5f, -1.5f);
    const math::Vec3 expectedTarget = targetBefore + rightBefore * 2.5f + upBefore * (-1.5f);
    ARU_EXPECT(approxEq(cam.target.x, expectedTarget.x));
    ARU_EXPECT(approxEq(cam.target.y, expectedTarget.y));
    ARU_EXPECT(approxEq(cam.target.z, expectedTarget.z));

    // zoom() ignores non-positive/NaN/Inf and clamps within [0.8f, 80.0f]
    const float savedDist = cam.distance;
    cam.zoom(0.0f);
    cam.zoom(-2.0f);
    cam.zoom(std::numeric_limits<float>::quiet_NaN());
    cam.zoom(std::numeric_limits<float>::infinity());
    ARU_EXPECT(approxEq(cam.distance, savedDist));

    cam.zoom(0.001f);
    ARU_EXPECT(approxEq(cam.distance, 0.8f));
    cam.zoom(1000.0f);
    ARU_EXPECT(approxEq(cam.distance, 80.0f));

    // reset() restores default orbit parameters while preserving viewportSize
    cam.reset();
    ARU_EXPECT(approxEq(cam.distance, 5.8f));
    ARU_EXPECT(approxEq(cam.yawRadians, 0.62f));
    ARU_EXPECT(approxEq(cam.pitchRadians, 0.40f));
    ARU_EXPECT(approxEq(cam.target.x, 0.0f));
    ARU_EXPECT(approxEq(cam.target.y, 0.5f));
    ARU_EXPECT(approxEq(cam.target.z, 0.0f));
    ARU_EXPECT(approxEq(cam.viewportSize.x, 1600.0f));
    ARU_EXPECT(approxEq(cam.viewportSize.y, 900.0f));
}

ARU_TEST("renderer.Camera3D screenPointToRay") {
    render3d::Camera3D cam{};
    cam.viewportSize = {1280.0f, 720.0f};

    const math::Vec3 expectedOrigin = cam.position();
    const math::Vec3 fwd            = cam.forward();
    const math::Vec3 right          = cam.right();
    const math::Vec3 up             = cam.up();

    // Center pixel ray matches camera position and forward direction.
    const render3d::Ray3D centerRay = cam.screenPointToRay({640.0f, 360.0f});
    ARU_EXPECT(approxEq(centerRay.origin.x, expectedOrigin.x));
    ARU_EXPECT(approxEq(centerRay.origin.y, expectedOrigin.y));
    ARU_EXPECT(approxEq(centerRay.origin.z, expectedOrigin.z));
    ARU_EXPECT(approxEq(math::length(centerRay.direction), 1.0f));
    ARU_EXPECT(approxEq(centerRay.direction.x, fwd.x));
    ARU_EXPECT(approxEq(centerRay.direction.y, fwd.y));
    ARU_EXPECT(approxEq(centerRay.direction.z, fwd.z));

    // Corner rays are unit length and match expected NDC quadrants (Y-up relative to forward).
    const render3d::Ray3D topLeft     = cam.screenPointToRay({0.0f, 0.0f});
    const render3d::Ray3D bottomRight = cam.screenPointToRay({1280.0f, 720.0f});
    ARU_EXPECT(approxEq(math::length(topLeft.direction), 1.0f));
    ARU_EXPECT(approxEq(math::length(bottomRight.direction), 1.0f));
    ARU_EXPECT(math::dot(topLeft.direction, right) < 0.0f);
    ARU_EXPECT(math::dot(topLeft.direction, up) > 0.0f);
    ARU_EXPECT(math::dot(topLeft.direction, fwd) > 0.0f);
    ARU_EXPECT(math::dot(bottomRight.direction, right) > 0.0f);
    ARU_EXPECT(math::dot(bottomRight.direction, up) < 0.0f);
    ARU_EXPECT(math::dot(bottomRight.direction, fwd) > 0.0f);

    // Zero viewportSize does not produce NaN or Inf.
    cam.viewportSize = {0.0f, 0.0f};
    const render3d::Ray3D zeroVpRay = cam.screenPointToRay({0.0f, 0.0f});
    ARU_EXPECT(std::isfinite(zeroVpRay.origin.x) && std::isfinite(zeroVpRay.origin.y) && std::isfinite(zeroVpRay.origin.z));
    ARU_EXPECT(std::isfinite(zeroVpRay.direction.x) && std::isfinite(zeroVpRay.direction.y) && std::isfinite(zeroVpRay.direction.z));
    ARU_EXPECT(approxEq(math::length(zeroVpRay.direction), 1.0f));
}

ARU_TEST("renderer.Procedural 3D meshes winding, indices, and normals") {
    constexpr float pyramidHeight = 1.6f;
    const auto      validateMesh  = [&aruTestCtx](const render3d::MeshData& mesh) {
        ARU_EXPECT(!mesh.vertices.empty());
        ARU_EXPECT(!mesh.indices.empty());
        ARU_EXPECT_EQ(mesh.indices.size() % static_cast<size_t>(3u), static_cast<size_t>(0u));
        for (const uint32_t idx : mesh.indices) {
            ARU_EXPECT(idx < static_cast<uint32_t>(mesh.vertices.size()));
        }
        for (const render3d::Vertex3D& v : mesh.vertices) {
            const float nLen = math::length(math::Vec3{v.normalV.x, v.normalV.y, v.normalV.z});
            ARU_EXPECT(approxEq(nLen, 1.0f, 1e-3f));
        }
    };

    const render3d::MeshData pyramid = render3d::makePyramidMesh(1.4f, pyramidHeight);
    const render3d::MeshData cube    = render3d::makeCubeMesh(1.0f);
    const render3d::MeshData plane   = render3d::makePlaneMesh();
    const render3d::MeshData sphere  = render3d::makeUvSphereMesh();

    validateMesh(pyramid);
    validateMesh(cube);
    validateMesh(plane);
    validateMesh(sphere);

    float pyrMinY = std::numeric_limits<float>::infinity();
    float pyrMaxY = -std::numeric_limits<float>::infinity();
    for (const render3d::Vertex3D& v : pyramid.vertices) {
        pyrMinY = std::min(pyrMinY, v.posU.y);
        pyrMaxY = std::max(pyrMaxY, v.posU.y);
    }
    ARU_EXPECT(approxEq(pyrMinY, 0.0f));
    ARU_EXPECT(approxEq(pyrMaxY, pyramidHeight));

    float cubeMinY = std::numeric_limits<float>::infinity();
    float cubeMaxY = -std::numeric_limits<float>::infinity();
    for (const render3d::Vertex3D& v : cube.vertices) {
        cubeMinY = std::min(cubeMinY, v.posU.y);
        cubeMaxY = std::max(cubeMaxY, v.posU.y);
    }
    ARU_EXPECT(approxEq(cubeMinY, -0.5f));
    ARU_EXPECT(approxEq(cubeMaxY, 0.5f));
}

ARU_TEST("renderer.Renderer3D meshes, grid, gizmo with D32Sfloat depth buffer") {
    const std::vector<uint32_t> meshSpirv  = loadShaderSpirv("mesh3d.spv");
    const std::vector<uint32_t> gridSpirv  = loadShaderSpirv("grid3d.spv");
    const std::vector<uint32_t> gizmoSpirv = loadShaderSpirv("gizmo3d.spv");
    ARU_EXPECT(!meshSpirv.empty());
    ARU_EXPECT(!gridSpirv.empty());
    ARU_EXPECT(!gizmoSpirv.empty());
    if (meshSpirv.empty() || gridSpirv.empty() || gizmoSpirv.empty()) {
        return;
    }

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaRenderer3DTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        auto instResult = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaRenderer3DTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }
        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        auto deviceResult = inst.createDevice(gfx::DeviceDesc{
            .adapter_index                    = adapterResult->get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        }, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (!gfxQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();

        constexpr gfx::Extent2D targetExtent{256u, 256u};
        const auto              colorRes = device.createImage(gfx::ImageDesc{
            .extent = targetExtent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
        });
        const auto depthRes = device.createImage(gfx::ImageDesc{
            .extent = targetExtent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        ARU_EXPECT(colorRes.has_value() && depthRes.has_value());
        if (!colorRes.has_value() || !depthRes.has_value()) {
            if (colorRes.has_value()) {
                static_cast<void>(device.destroyImage(colorRes.value()));
            }
            if (depthRes.has_value()) {
                static_cast<void>(device.destroyImage(depthRes.value()));
            }
            return;
        }
        const gfx::ImageHandle colorTarget = colorRes.value();
        const gfx::ImageHandle depthTarget = depthRes.value();

        auto rendererRes = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
            .colorFormat         = gfx::Format::R8G8B8A8Unorm,
            .depthFormat         = gfx::Format::D32Sfloat,
            .meshSpirvWords      = std::span{meshSpirv},
            .gridSpirvWords      = std::span{gridSpirv},
            .gizmoSpirvWords     = std::span{gizmoSpirv},
            .maxFramesInFlight   = 1u,
            .initialDrawCapacity = 2u
        });
        ARU_EXPECT(rendererRes.has_value());
        if (!rendererRes.has_value()) {
            static_cast<void>(device.destroyImage(depthTarget));
            static_cast<void>(device.destroyImage(colorTarget));
            return;
        }
        render3d::Renderer3DOwner    rendererOwner = std::move(rendererRes.value());
        render3d::handle::Renderer3D renderer3d{*rendererOwner};

        auto pyramidRes = render3d::uploadMesh(device, render3d::makePyramidMesh());
        auto cubeRes    = render3d::uploadMesh(device, render3d::makeCubeMesh());
        auto sphereRes  = render3d::uploadMesh(device, render3d::makeUvSphereMesh());
        ARU_EXPECT(pyramidRes.has_value() && cubeRes.has_value() && sphereRes.has_value());
        if (!pyramidRes.has_value() || !cubeRes.has_value() || !sphereRes.has_value()) {
            if (pyramidRes.has_value()) {
                render3d::destroyMesh(device, pyramidRes.value());
            }
            if (cubeRes.has_value()) {
                render3d::destroyMesh(device, cubeRes.value());
            }
            if (sphereRes.has_value()) {
                render3d::destroyMesh(device, sphereRes.value());
            }
            renderer3d.destroy(device);
            static_cast<void>(device.destroyImage(depthTarget));
            static_cast<void>(device.destroyImage(colorTarget));
            return;
        }
        render3d::GpuMesh pyramidMesh = pyramidRes.value();
        render3d::GpuMesh cubeMesh    = cubeRes.value();
        render3d::GpuMesh sphereMesh  = sphereRes.value();

        auto poolRes = device.createCommandPool();
        auto semRes  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(poolRes.has_value() && semRes.has_value());
        if (poolRes.has_value() && semRes.has_value()) {
            auto  pool_owner = std::move(poolRes.value());
            auto& cmdPool    = *pool_owner;
            auto  sem_owner  = std::move(semRes.value());
            auto& timeline   = *sem_owner;
            auto  cmdRes     = cmdPool.allocateCommandBuffer();
            ARU_EXPECT(cmdRes.has_value());
            if (cmdRes.has_value()) {
                auto               cmd_owner = std::move(cmdRes.value());
                auto&              cmd       = *cmd_owner;
                render3d::Camera3D cam{};
                cam.viewportSize = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};

                ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
                ARU_EXPECT(cmd.transitionImage(colorTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
                ARU_EXPECT(cmd.transitionImage(depthTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
                ARU_EXPECT(cmd.beginRendering(
                    colorTarget,
                    gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.09f, 0.09f, 0.13f, 1.0f}},
                    depthTarget,
                    gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
                ).has_value());

                // Pass A: 3 meshes (forces draw buffer growth from capacity 2 -> >= 3), solid + optional wireframe, plus grid & gizmo.
                renderer3d.begin(cam);
                renderer3d.drawMesh(pyramidMesh, render3d::MeshDrawDesc{.modelMatrix = math::Mat4::translate({0.0f, 0.0f, 0.0f})});
                renderer3d.drawMesh(cubeMesh, render3d::MeshDrawDesc{.modelMatrix = math::Mat4::translate({0.0f, -0.5f, 0.0f})});
                renderer3d.drawMesh(sphereMesh, render3d::MeshDrawDesc{.modelMatrix = math::Mat4::translate({2.0f, 0.5f, 0.0f})});
                renderer3d.end();
                ARU_EXPECT_EQ(renderer3d.queuedMeshCount(), uint32_t{3u});
                ARU_EXPECT(renderer3d.uploadFrameData(device, 0u).has_value());

                const auto zeroExtentMeshes = renderer3d.flushMeshes(device, cmd, 0u, gfx::Extent2D{0u, 0u}, false);
                const auto zeroExtentGrid   = renderer3d.flushGrid(cmd, 0u, gfx::Extent2D{0u, 0u});
                const auto zeroExtentGizmo  = renderer3d.flushGizmo(cmd, 0u, gfx::Extent2D{0u, 0u});
                ARU_EXPECT(zeroExtentMeshes.has_value() && zeroExtentMeshes.value() == 0u);
                ARU_EXPECT(zeroExtentGrid.has_value() && zeroExtentGrid.value() == 0u);
                ARU_EXPECT(zeroExtentGizmo.has_value() && zeroExtentGizmo.value() == 0u);

                const auto solidDraws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                ARU_EXPECT(solidDraws.has_value());
                if (solidDraws.has_value()) {
                    ARU_EXPECT_EQ(solidDraws.value(), uint32_t{3u});
                }
                ARU_EXPECT_EQ(renderer3d.lastMeshDrawCalls(), uint32_t{3u});

                if (renderer3d.isWireframeSupported()) {
                    const auto wireDraws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, true);
                    ARU_EXPECT(wireDraws.has_value());
                    if (wireDraws.has_value()) {
                        ARU_EXPECT_EQ(wireDraws.value(), uint32_t{3u});
                    }
                }

                const auto gridDraws = renderer3d.flushGrid(cmd, 0u, targetExtent);
                ARU_EXPECT(gridDraws.has_value());
                if (gridDraws.has_value()) {
                    ARU_EXPECT(gridDraws.value() > 0u);
                }

                const auto gizmoDraws = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                ARU_EXPECT(gizmoDraws.has_value());
                if (gizmoDraws.has_value()) {
                    ARU_EXPECT(gizmoDraws.value() > 0u);
                }

                // Pass B: Empty mesh queue (Scene3DPass disabled / empty) while Grid + Gizmo still flush cleanly.
                renderer3d.begin(cam);
                renderer3d.end();
                ARU_EXPECT_EQ(renderer3d.queuedMeshCount(), uint32_t{0u});
                ARU_EXPECT(renderer3d.uploadFrameData(device, 0u).has_value());

                const auto emptyMeshDraws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                ARU_EXPECT(emptyMeshDraws.has_value() && emptyMeshDraws.value() == 0u);
                const auto gridDraws2 = renderer3d.flushGrid(cmd, 0u, targetExtent);
                const auto gizmoDraws2 = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                ARU_EXPECT(gridDraws2.has_value() && gridDraws2.value() > 0u);
                ARU_EXPECT(gizmoDraws2.has_value() && gizmoDraws2.value() > 0u);

                cmd.endRendering();
                ARU_EXPECT(cmd.transitionImage(colorTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
                const std::array<gfx::TimelineSemaphoreOp, 1>  signalOps{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = &timeline,
                        .value     = 1u,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
                    .command_buffers            = std::span{cmdBuffers},
                    .signal_timeline_semaphores = std::span{signalOps}
                }).has_value());
                ARU_EXPECT(timeline.wait(1u).has_value());
                ARU_EXPECT(device.waitIdle().has_value());
                cmd_owner.reset();
            }

            pool_owner.reset();
            sem_owner.reset();
        }

        render3d::destroyMesh(device, sphereMesh);
        render3d::destroyMesh(device, cubeMesh);
        render3d::destroyMesh(device, pyramidMesh);
        renderer3d.destroy(device);
        static_cast<void>(device.destroyImage(depthTarget));
        static_cast<void>(device.destroyImage(colorTarget));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("renderer.Pipeline hot-reload and deferred destruction") {
    const std::vector<uint32_t> spriteSpirv = loadSprite2dSpirv();
    const std::vector<uint32_t> meshSpirv   = loadShaderSpirv("mesh3d.spv");
    const std::vector<uint32_t> gridSpirv   = loadShaderSpirv("grid3d.spv");
    const std::vector<uint32_t> gizmoSpirv  = loadShaderSpirv("gizmo3d.spv");
    ARU_EXPECT(!spriteSpirv.empty());
    ARU_EXPECT(!meshSpirv.empty());
    ARU_EXPECT(!gridSpirv.empty());
    ARU_EXPECT(!gizmoSpirv.empty());
    if (spriteSpirv.empty() || meshSpirv.empty() || gridSpirv.empty() || gizmoSpirv.empty()) {
        return;
    }

    auto ctxResult = win::createContext();
    ARU_EXPECT(ctxResult.has_value());
    if (!ctxResult.has_value()) {
        return;
    }

    auto  ctx_owner = std::move(ctxResult.value());
    auto& ctx       = *ctx_owner;

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaHotReloadTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    auto  win_owner = std::move(winResult.value());
    auto& window    = *win_owner;

    // Inner scope guarantees InstanceHandle is destroyed BEFORE ContextHandle.
    {
        auto instResult = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaHotReloadTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }
        auto  inst_owner = std::move(instResult.value());
        auto& inst       = *inst_owner;

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        auto  surface_owner = std::move(surfaceResult.value());
        auto& surface       = *surface_owner;

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        auto deviceResult = inst.createDevice(gfx::DeviceDesc{
            .adapter_index                    = adapterResult->get().info().adapter_index,
            .enable_api_14_if_supported       = true,
            .request_dedicated_transfer_queue = true,
            .request_dedicated_compute_queue  = true
        }, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        auto  device_owner = std::move(deviceResult.value());
        auto& device       = *device_owner;

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (!gfxQueueResult.has_value()) {
            return;
        }
        const gfx::Queue& graphicsQueue = gfxQueueResult.value().get();

        constexpr gfx::Extent2D targetExtent{128u, 128u};
        const auto              colorRes = device.createImage(gfx::ImageDesc{
            .extent = targetExtent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
        });
        const auto depthRes = device.createImage(gfx::ImageDesc{
            .extent = targetExtent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        auto poolRes = device.createCommandPool();
        auto semRes  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(colorRes.has_value() && depthRes.has_value() && poolRes.has_value() && semRes.has_value());
        if (!colorRes.has_value() || !depthRes.has_value() || !poolRes.has_value() || !semRes.has_value()) {
            if (semRes.has_value()) {
                semRes->reset();
            }
            if (poolRes.has_value()) {
                poolRes->reset();
            }
            if (depthRes.has_value()) {
                static_cast<void>(device.destroyImage(depthRes.value()));
            }
            if (colorRes.has_value()) {
                static_cast<void>(device.destroyImage(colorRes.value()));
            }
            return;
        }

        const gfx::ImageHandle colorTarget = colorRes.value();
        const gfx::ImageHandle depthTarget = depthRes.value();
        auto                   pool_owner  = std::move(poolRes.value());
        auto&                  cmdPool     = *pool_owner;
        auto                   sem_owner   = std::move(semRes.value());
        auto&                  timeline    = *sem_owner;
        auto                   cmdRes      = cmdPool.allocateCommandBuffer();
        ARU_EXPECT(cmdRes.has_value());
        if (!cmdRes.has_value()) {
            sem_owner.reset();
            pool_owner.reset();
            static_cast<void>(device.destroyImage(depthTarget));
            static_cast<void>(device.destroyImage(colorTarget));
            return;
        }
        auto  cmd_owner = std::move(cmdRes.value());
        auto& cmd       = *cmd_owner;

        const auto submitAndWait = [&](uint64_t signalValue) -> bool {
            const std::array<const gfx::CommandBuffer*, 1> cmdBuffers{&cmd};
            const std::array<gfx::TimelineSemaphoreOp, 1>  signalOps{
                gfx::TimelineSemaphoreOp{
                    .semaphore = &timeline,
                    .value     = signalValue,
                    .stage     = gfx::PipelineStageFlag::AllCommands
                }
            };
            const auto submitRes = graphicsQueue.submit(gfx::QueueSubmitDesc{
                .command_buffers            = std::span{cmdBuffers},
                .signal_timeline_semaphores = std::span{signalOps}
            });
            if (!submitRes.has_value()) {
                return false;
            }
            return timeline.wait(signalValue).has_value();
        };

        const std::array<uint32_t, 4> corruptSpirv{0xDEADBEEFu, 1u, 2u, 3u};

        // 1. SpriteBatch::reloadPipeline()
        {
            auto batchRes = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
                .colorFormat           = gfx::Format::R8G8B8A8Unorm,
                .shaderSpirvWords      = std::span{spriteSpirv},
                .maxFramesInFlight     = 1u,
                .initialSpriteCapacity = 16u
            });
            ARU_EXPECT(batchRes.has_value());
            if (batchRes.has_value()) {
                render2d::SpriteBatchOwner    batchOwner = std::move(batchRes.value());
                render2d::handle::SpriteBatch spriteBatch{*batchOwner};
                const size_t                  baselinePipelines = device.pipelineCount();
                ARU_EXPECT_EQ(baselinePipelines, static_cast<size_t>(1u));

                const auto renderSpriteFrame = [&](uint64_t signalValue) -> bool {
                    if (!cmdPool.reset().has_value() || !cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value()) {
                        return false;
                    }
                    if (!cmd.transitionImage(colorTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value()) {
                        return false;
                    }
                    if (!cmd.beginRendering(colorTarget, gfx::ColorAttachmentDesc{
                            .load_op     = gfx::LoadOp::Clear,
                            .store_op    = gfx::StoreOp::Store,
                            .clear_color = {0.05f, 0.06f, 0.09f, 1.0f}
                        }).has_value()) {
                        return false;
                    }

                    render2d::Camera2D cam{};
                    cam.viewportSize = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};
                    spriteBatch.begin(cam);
                    spriteBatch.drawSprite(render2d::SpriteDesc{
                        .position             = {0.0f, 0.0f},
                        .size                 = {16.0f, 16.0f},
                        .color                = {1.0f, 0.6f, 0.2f, 1.0f},
                        .bindlessTextureIndex = 0u
                    });
                    spriteBatch.end();
                    const auto flushRes = spriteBatch.flush(device, cmd, 0u, targetExtent);
                    cmd.endRendering();
                    if (!flushRes.has_value() || flushRes.value() != 1u) {
                        return false;
                    }
                    if (!cmd.transitionImage(colorTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value()) {
                        return false;
                    }
                    if (!cmd.end().has_value()) {
                        return false;
                    }
                    return submitAndWait(signalValue);
                };

                // Empty & corrupt SPIR-V must fail cleanly without touching the live pipeline.
                const auto emptyRes = spriteBatch.reloadPipeline(device, std::span<const uint32_t>{}, timeline, 1u);
                ARU_EXPECT(!emptyRes.has_value());
                if (!emptyRes.has_value()) {
                    ARU_EXPECT_EQ(emptyRes.error().code, base::ErrorCode::InvalidArgument);
                }
                const auto corruptRes = spriteBatch.reloadPipeline(device, std::span{corruptSpirv}, timeline, 1u);
                ARU_EXPECT(!corruptRes.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), baselinePipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

                // Old pipeline stays alive and still renders cleanly.
                ARU_EXPECT(renderSpriteFrame(1u));

                // Valid reload defers old pipeline onto timeline value 2.
                const auto reloadOk = spriteBatch.reloadPipeline(device, std::span{spriteSpirv}, timeline, 2u);
                ARU_EXPECT(reloadOk.has_value());
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));

                // Render 1 frame using reloaded pipeline, signal timeline value 2, wait, and drain.
                ARU_EXPECT(renderSpriteFrame(2u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), baselinePipelines);

                ARU_EXPECT(device.waitIdle().has_value());
                spriteBatch.destroy(device);
                ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
            }
        }

        // 2. Renderer3D::reloadPipelines()
        {
            auto rendererRes = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
                .colorFormat         = gfx::Format::R8G8B8A8Unorm,
                .depthFormat         = gfx::Format::D32Sfloat,
                .meshSpirvWords      = std::span{meshSpirv},
                .gridSpirvWords      = std::span{gridSpirv},
                .gizmoSpirvWords     = std::span{gizmoSpirv},
                .maxFramesInFlight   = 1u,
                .initialDrawCapacity = 4u
            });
            auto pyramidRes = render3d::uploadMesh(device, render3d::makePyramidMesh());
            ARU_EXPECT(rendererRes.has_value() && pyramidRes.has_value());
            if (rendererRes.has_value() && pyramidRes.has_value()) {
                render3d::Renderer3DOwner    rendererOwner = std::move(rendererRes.value());
                render3d::handle::Renderer3D renderer3d{*rendererOwner};
                render3d::GpuMesh            pyramidMesh = pyramidRes.value();

                const bool   initialWireframe = renderer3d.isWireframeSupported();
                const size_t meshPipeCount    = initialWireframe ? static_cast<size_t>(2u) : static_cast<size_t>(1u);
                const size_t fullPipeCount    = meshPipeCount + static_cast<size_t>(2u);
                const size_t basePipelines    = device.pipelineCount();
                ARU_EXPECT_EQ(basePipelines, fullPipeCount);

                const auto render3dFrame = [&](uint64_t signalValue) -> bool {
                    if (!cmdPool.reset().has_value() || !cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value()) {
                        return false;
                    }
                    if (!cmd.transitionImage(colorTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value()) {
                        return false;
                    }
                    if (!cmd.transitionImage(depthTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value()) {
                        return false;
                    }
                    if (!cmd.beginRendering(
                            colorTarget,
                            gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.09f, 0.09f, 0.13f, 1.0f}},
                            depthTarget,
                            gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
                        ).has_value()) {
                        return false;
                    }

                    render3d::Camera3D cam{};
                    cam.viewportSize = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};
                    renderer3d.begin(cam);
                    renderer3d.drawMesh(pyramidMesh, render3d::MeshDrawDesc{});
                    renderer3d.end();
                    if (!renderer3d.uploadFrameData(device, 0u).has_value()) {
                        cmd.endRendering();
                        return false;
                    }

                    const auto solidRes = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                    bool       ok       = solidRes.has_value() && solidRes.value() == 1u;
                    if (ok && renderer3d.isWireframeSupported()) {
                        const auto wireRes = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, true);
                        ok                 = wireRes.has_value() && wireRes.value() == 1u;
                    }
                    const auto gridRes  = renderer3d.flushGrid(cmd, 0u, targetExtent);
                    const auto gizmoRes = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                    ok                  = ok && gridRes.has_value() && gridRes.value() > 0u && gizmoRes.has_value() && gizmoRes.value() > 0u;

                    cmd.endRendering();
                    if (!ok) {
                        return false;
                    }
                    if (!cmd.transitionImage(colorTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value()) {
                        return false;
                    }
                    if (!cmd.end().has_value()) {
                        return false;
                    }
                    return submitAndWait(signalValue);
                };

                // Empty reload descriptor is a no-op returning success.
                const auto noopRes = renderer3d.reloadPipelines(device, render3d::Renderer3DReloadDesc{}, timeline, 3u);
                ARU_EXPECT(noopRes.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), basePipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

                // Valid mesh + corrupt grid fails cleanly and destroys uncommitted new mesh pipelines.
                const auto partialFailRes = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{
                        .meshSpirvWords = std::span{meshSpirv},
                        .gridSpirvWords = std::span{corruptSpirv}
                    },
                    timeline,
                    3u
                );
                ARU_EXPECT(!partialFailRes.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), basePipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initialWireframe);

                // All old pipelines remain alive and still render cleanly.
                ARU_EXPECT(render3dFrame(3u));

                // Partial reload (mesh only).
                const auto partialOk = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{.meshSpirvWords = std::span{meshSpirv}},
                    timeline,
                    4u
                );
                ARU_EXPECT(partialOk.has_value());
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initialWireframe);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), meshPipeCount);
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
                ARU_EXPECT(render3dFrame(4u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), meshPipeCount);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), basePipelines);

                // Full reload (mesh + grid + gizmo).
                const auto fullOk = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{
                        .meshSpirvWords  = std::span{meshSpirv},
                        .gridSpirvWords  = std::span{gridSpirv},
                        .gizmoSpirvWords = std::span{gizmoSpirv}
                    },
                    timeline,
                    5u
                );
                ARU_EXPECT(fullOk.has_value());
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initialWireframe);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), fullPipeCount);
                ARU_EXPECT(render3dFrame(5u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), fullPipeCount);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), basePipelines);

                ARU_EXPECT(device.waitIdle().has_value());
                render3d::destroyMesh(device, pyramidMesh);
                renderer3d.destroy(device);
            }
            else {
                if (pyramidRes.has_value()) {
                    render3d::destroyMesh(device, pyramidRes.value());
                }
                if (rendererRes.has_value()) {
                    render3d::handle::Renderer3D{*rendererRes.value()}.destroy(device);
                }
            }
        }

        cmd_owner.reset();
        pool_owner.reset();
        sem_owner.reset();
        static_cast<void>(device.destroyImage(depthTarget));
        static_cast<void>(device.destroyImage(colorTarget));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocation_count, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

int main() {
    return aru::test::runAllTests();
}
