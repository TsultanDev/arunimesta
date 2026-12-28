#include "test_harness.hpp"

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

    [[nodiscard]] std::vector<uint32_t> loadSprite2dSpirv() {
#if defined(ARU_SHADERS_DIR)
        std::vector<uint32_t> words = readSpirvFile(ARU_SHADERS_DIR "/sprite2d.spv");
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile("shaders/sprite2d.spv");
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

    win::ContextOwner    ctxOwner = std::move(ctxResult.value());
    win::handle::Context ctx{*ctxOwner};

    auto winResult = ctx.createWindow(win::WindowDesc{
        .title  = "ArunimestaRendererTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(winResult.has_value());
    if (!winResult.has_value()) {
        return;
    }
    win::handle::Window window = winResult.value();

    // Inner scope guarantees InstanceOwner is destroyed BEFORE ContextOwner.
    {
        auto instResult = gfx::createInstance(gfx::InstanceDesc{
            .applicationName         = "ArunimestaRendererTests",
            .validation              = gfx::ValidationMode::Enabled,
            .requireValidation       = false,
            .enableSurfaceExtensions = true
        });
        ARU_EXPECT(instResult.has_value());
        if (!instResult.has_value()) {
            return;
        }
        gfx::InstanceOwner    instOwner = std::move(instResult.value());
        gfx::handle::Instance inst{*instOwner};

        auto surfaceResult = inst.createSurface(window.nativeSurfaceHandle());
        ARU_EXPECT(surfaceResult.has_value());
        if (!surfaceResult.has_value()) {
            return;
        }
        gfx::handle::Surface surface = surfaceResult.value();

        const auto adapterResult = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapterResult.has_value());
        if (!adapterResult.has_value()) {
            return;
        }

        auto deviceResult = inst.createDevice(gfx::DeviceDesc{
            .adapterIndex                  = adapterResult->info().adapterIndex,
            .enableApi14IfSupported        = true,
            .requestDedicatedTransferQueue = true,
            .requestDedicatedComputeQueue  = true
        }, &surface);
        ARU_EXPECT(deviceResult.has_value());
        if (!deviceResult.has_value()) {
            return;
        }
        gfx::handle::Device device = deviceResult.value();

        const auto gfxQueueResult = device.graphicsQueue();
        ARU_EXPECT(gfxQueueResult.has_value());
        if (!gfxQueueResult.has_value()) {
            return;
        }
        gfx::handle::Queue graphicsQueue = gfxQueueResult.value();

        const auto samplerResult = device.createSampler(gfx::SamplerDesc{
            .minFilter = gfx::FilterMode::Linear,
            .magFilter = gfx::FilterMode::Linear,
            .addressU  = gfx::AddressMode::ClampToEdge,
            .addressV  = gfx::AddressMode::ClampToEdge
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
        ARU_EXPECT(iconTexture.bindlessIndex != gfx::invalidBindlessIndex);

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
            if (poolRes.has_value()) {
                static_cast<void>(device.destroyCommandPool(poolRes->id()));
            }
            if (semRes.has_value()) {
                static_cast<void>(device.destroyTimelineSemaphore(semRes->id()));
            }
            static_cast<void>(device.destroyImage(offscreenTarget));
            spriteBatch.destroy(device);
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }

        gfx::handle::CommandPool       cmdPool  = poolRes.value();
        gfx::handle::TimelineSemaphore timeline = semRes.value();
        auto                           cmdRes   = cmdPool.allocateCommandBuffer();
        ARU_EXPECT(cmdRes.has_value());
        if (!cmdRes.has_value()) {
            static_cast<void>(device.destroyCommandPool(cmdPool.id()));
            static_cast<void>(device.destroyTimelineSemaphore(timeline.id()));
            static_cast<void>(device.destroyImage(offscreenTarget));
            spriteBatch.destroy(device);
            render2d::destroyTexture2D(device, iconTexture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        gfx::handle::CommandBuffer cmd = cmdRes.value();

        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(offscreenTarget, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(cmd.beginRendering(offscreenTarget, gfx::ColorAttachmentDesc{
            .loadOp     = gfx::LoadOp::Clear,
            .storeOp    = gfx::StoreOp::Store,
            .clearColor = {0.05f, 0.06f, 0.09f, 1.0f}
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

        const std::array<gfx::handle::CommandBuffer, 1> cmdBuffers{cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>   signalOps{
            gfx::TimelineSemaphoreOp{
                .semaphore = timeline,
                .value     = 1u,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
            .commandBuffers           = std::span{cmdBuffers},
            .signalTimelineSemaphores = std::span{signalOps}
        }).has_value());
        ARU_EXPECT(timeline.wait(1u).has_value());
        ARU_EXPECT(device.waitIdle().has_value());

        spriteBatch.destroy(device);
        render2d::destroyTexture2D(device, iconTexture);
        static_cast<void>(device.destroySampler(sampler));
        static_cast<void>(device.destroyImage(offscreenTarget));
        static_cast<void>(device.destroyCommandPool(cmdPool.id()));
        static_cast<void>(device.destroyTimelineSemaphore(timeline.id()));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.memoryStats().allocationCount, uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

int main() {
    return aru::test::runAllTests();
}
