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

static_assert(base::PinnedObject<render2d::SpriteBatch>);
static_assert(std::is_trivially_copyable_v<render2d::Camera2D>);

static_assert(!std::is_polymorphic_v<render3d::Camera3D>);
static_assert(!std::is_polymorphic_v<render3d::Vertex3D>);
static_assert(!std::is_polymorphic_v<render3d::MeshData>);
static_assert(!std::is_polymorphic_v<render3d::GpuMesh>);
static_assert(!std::is_polymorphic_v<render3d::Renderer3D>);

static_assert(std::is_trivially_copyable_v<render3d::Ray3D>);
static_assert(std::is_trivially_copyable_v<render3d::Camera3D>);
static_assert(sizeof(render3d::Vertex3D) == 48u);
static_assert(std::is_trivially_copyable_v<render3d::Vertex3D>);
static_assert(base::PinnedObject<render3d::Renderer3D>);

ARU_TEST("renderer.RenderGraph lifecycle and pass stats") {
    auto graph = renderer::RenderGraph{};
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    ARU_EXPECT(graph.findPass(renderer::invalid_render_pass_id) == nullptr);
    ARU_EXPECT(graph.findPass(999u) == nullptr);
    ARU_EXPECT(graph.findPassByName("Missing") == nullptr);
    ARU_EXPECT(!graph.setPassEnabled(renderer::invalid_render_pass_id, false));
    ARU_EXPECT(!graph.setPassClearColor(renderer::invalid_render_pass_id, gfx::ClearColor{0.0f, 0.0f, 0.0f, 1.0f}));
    ARU_EXPECT(!graph.recordPassStats(renderer::invalid_render_pass_id, 1u, 1u));

    const auto p2d = graph.addPass(renderer::RenderPassDesc{
        .name        = "Sprite2DPass",
        .kind        = renderer::RenderPassKind::Scene2D,
        .enabled     = true,
        .vulkan_only = false,
        .clear_color = {0.1f, 0.2f, 0.3f, 1.0f}
    });
    const auto p_tri = graph.addPass(renderer::RenderPassDesc{
        .name        = "TrianglePass",
        .kind        = renderer::RenderPassKind::Custom,
        .enabled     = true,
        .vulkan_only = true,
        .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}
    });
    const auto p_ui = graph.addPass(renderer::RenderPassDesc{
        .name        = "UiComposite",
        .kind        = renderer::RenderPassKind::UiOverlay,
        .enabled     = true,
        .vulkan_only = false,
        .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}
    });

    ARU_EXPECT(p2d != renderer::invalid_render_pass_id);
    ARU_EXPECT(p_tri != renderer::invalid_render_pass_id);
    ARU_EXPECT(p_ui != renderer::invalid_render_pass_id);
    ARU_EXPECT(p2d != p_tri && p_tri != p_ui);
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(3u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(3u));

    const auto* found_by_id   = graph.findPass(p_tri);
    const auto* found_by_name = graph.findPassByName("Sprite2DPass");
    ARU_EXPECT(found_by_id != nullptr && found_by_id->name == "TrianglePass" && found_by_id->vulkan_only);
    ARU_EXPECT(found_by_name != nullptr && found_by_name->id == p2d && found_by_name->kind == renderer::RenderPassKind::Scene2D);

    ARU_EXPECT(graph.setPassClearColor(p2d, gfx::ClearColor{0.4f, 0.5f, 0.6f, 0.9f}));
    found_by_id = graph.findPass(p2d);
    ARU_EXPECT(found_by_id != nullptr);
    if (found_by_id != nullptr) {
        ARU_EXPECT(approxEq(found_by_id->clear_color.r, 0.4f));
        ARU_EXPECT(approxEq(found_by_id->clear_color.g, 0.5f));
        ARU_EXPECT(approxEq(found_by_id->clear_color.b, 0.6f));
        ARU_EXPECT(approxEq(found_by_id->clear_color.a, 0.9f));
    }

    ARU_EXPECT(graph.recordPassStats(p2d, 1u, 1024u));
    ARU_EXPECT(graph.recordPassStats(p_tri, 3u, 9u));
    ARU_EXPECT(graph.recordPassStats(p_ui, 2u, 250u));
    ARU_EXPECT(!graph.recordPassStats(999u, 5u, 5u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{6u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{1283u});

    // Disabled passes must be excluded from enabledPassCount, totalDrawCalls, and totalPrimitives.
    ARU_EXPECT(graph.setPassEnabled(p_tri, false));
    ARU_EXPECT(!graph.setPassEnabled(999u, false));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(2u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{3u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{1274u});

    graph.beginFrameStats();
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    const auto* p_tri_after_reset = graph.findPass(p_tri);
    ARU_EXPECT(p_tri_after_reset != nullptr && !p_tri_after_reset->enabled);
    ARU_EXPECT(p_tri_after_reset != nullptr && p_tri_after_reset->draw_calls == 0u && p_tri_after_reset->primitives == 0u);

    graph.clear();
    ARU_EXPECT_EQ(graph.passCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.enabledPassCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(graph.totalDrawCalls(), uint32_t{0u});
    ARU_EXPECT_EQ(graph.totalPrimitives(), uint32_t{0u});
    ARU_EXPECT(graph.findPass(p2d) == nullptr);
}

ARU_TEST("renderer.Camera2D ortho, screenToWorld, worldToScreen, pan, and zoomAt") {
    auto cam = render2d::Camera2D{
        .position         = {125.5f, -64.25f},
        .rotation_radians = 0.63f,
        .zoom             = 2.25f,
        .viewport_size    = {1280.0f, 720.0f}
    };

    // Exact round-trip: screenToWorld(worldToScreen(p)) and worldToScreen(screenToWorld(s)).
    const auto world_sample = math::Vec2{310.75f, 92.5f};
    const auto to_screen    = cam.worldToScreen(world_sample);
    const auto back_world   = cam.screenToWorld(to_screen);
    ARU_EXPECT(approxEq(back_world.x, world_sample.x));
    ARU_EXPECT(approxEq(back_world.y, world_sample.y));

    const auto screen_sample = math::Vec2{213.0f, 541.0f};
    const auto to_world      = cam.screenToWorld(screen_sample);
    const auto back_screen   = cam.worldToScreen(to_world);
    ARU_EXPECT(approxEq(back_screen.x, screen_sample.x));
    ARU_EXPECT(approxEq(back_screen.y, screen_sample.y));

    // Vulkan NDC Y-down check for projectionMatrix(): +halfH -> -1.0 (top), -halfH -> +1.0 (bottom).
    const auto half_h     = cam.viewport_size.y * 0.5f;
    const auto proj       = cam.projectionMatrix();
    const auto top_ndc    = proj * math::Vec4{0.0f, half_h, 0.0f, 1.0f};
    const auto bottom_ndc = proj * math::Vec4{0.0f, -half_h, 0.0f, 1.0f};
    ARU_EXPECT(approxEq(top_ndc.y, -1.0f));
    ARU_EXPECT(approxEq(bottom_ndc.y, 1.0f));

    // pan() adds directly in world space.
    const auto pos_before_pan = cam.position;
    const auto world_delta    = math::Vec2{15.0f, -22.5f};
    cam.pan(world_delta);
    ARU_EXPECT(approxEq(cam.position.x, pos_before_pan.x + world_delta.x));
    ARU_EXPECT(approxEq(cam.position.y, pos_before_pan.y + world_delta.y));

    // panByScreenDelta() under rotation + zoom keeps the grabbed world point under the moved cursor.
    const auto drag_start_screen = math::Vec2{400.0f, 300.0f};
    const auto screen_drag_delta = math::Vec2{120.0f, -75.0f};
    const auto grabbed_world     = cam.screenToWorld(drag_start_screen);
    cam.panByScreenDelta(screen_drag_delta);
    const auto world_under_cursor = cam.screenToWorld(drag_start_screen + screen_drag_delta);
    ARU_EXPECT(approxEq(world_under_cursor.x, grabbed_world.x));
    ARU_EXPECT(approxEq(world_under_cursor.y, grabbed_world.y));

    // zoomAt() preserves the world coordinate at the anchor point.
    const auto anchor_screen       = math::Vec2{920.0f, 180.0f};
    const auto anchor_world_before = cam.screenToWorld(anchor_screen);
    cam.zoomAt(1.8f, anchor_screen);
    const auto anchor_world_after = cam.screenToWorld(anchor_screen);
    ARU_EXPECT(approxEq(cam.zoom, 2.25f * 1.8f));
    ARU_EXPECT(approxEq(anchor_world_after.x, anchor_world_before.x));
    ARU_EXPECT(approxEq(anchor_world_after.y, anchor_world_before.y));

    // Negative, zero, NaN, and Inf factors are ignored safely.
    const auto saved_zoom = cam.zoom;
    const auto saved_pos  = cam.position;
    cam.zoomAt(-3.0f, anchor_screen);
    cam.zoomAt(0.0f, anchor_screen);
    cam.zoomAt(std::numeric_limits<float>::quiet_NaN(), anchor_screen);
    cam.zoomAt(std::numeric_limits<float>::infinity(), anchor_screen);
    ARU_EXPECT(approxEq(cam.zoom, saved_zoom));
    ARU_EXPECT(approxEq(cam.position.x, saved_pos.x));
    ARU_EXPECT(approxEq(cam.position.y, saved_pos.y));

    // zoomAt() clamps safely at 0.05f while preserving anchor point.
    const auto clamp_anchor_before = cam.screenToWorld(anchor_screen);
    cam.zoomAt(0.001f, anchor_screen);
    const auto clamp_anchor_after = cam.screenToWorld(anchor_screen);
    ARU_EXPECT(approxEq(cam.zoom, 0.05f));
    ARU_EXPECT(approxEq(cam.safeZoom(), 0.05f));
    ARU_EXPECT(approxEq(clamp_anchor_after.x, clamp_anchor_before.x));
    ARU_EXPECT(approxEq(clamp_anchor_after.y, clamp_anchor_before.y));
}

ARU_TEST("renderer.Texture2D stb_image decode and procedural fallback") {
    const auto icon_path = iconAssetPath();
    const auto decoded   = render2d::decodeImageFile(icon_path);
    ARU_EXPECT(decoded.has_value());
    if (decoded.has_value()) {
        ARU_EXPECT(decoded->width > 0u);
        ARU_EXPECT(decoded->height > 0u);
        const auto expected_bytes = static_cast<size_t>(decoded->width) * static_cast<size_t>(decoded->height) * 4u;
        ARU_EXPECT_EQ(decoded->rgba8_pixels.size(), expected_bytes);
    }

    const auto icon_bytes = readBinaryFile(icon_path);
    ARU_EXPECT(!icon_bytes.empty());
    if (!icon_bytes.empty()) {
        const auto decoded_mem = render2d::decodeImageMemory(icon_bytes);
        ARU_EXPECT(decoded_mem.has_value());
        if (decoded_mem.has_value() && decoded.has_value()) {
            ARU_EXPECT_EQ(decoded_mem->width, decoded->width);
            ARU_EXPECT_EQ(decoded_mem->height, decoded->height);
            ARU_EXPECT_EQ(decoded_mem->rgba8_pixels.size(), decoded->rgba8_pixels.size());
        }
    }

    const auto empty_path = render2d::decodeImageFile("");
    ARU_EXPECT(!empty_path.has_value());
    if (!empty_path.has_value()) {
        ARU_EXPECT_EQ(empty_path.error().code, base::ErrorCode::InvalidArgument);
    }

    const auto empty_mem = render2d::decodeImageMemory(std::span<const std::byte>{});
    ARU_EXPECT(!empty_mem.has_value());
    if (!empty_mem.has_value()) {
        ARU_EXPECT_EQ(empty_mem.error().code, base::ErrorCode::InvalidArgument);
    }

    const auto missing_path = render2d::decodeImageFile(icon_path + ".nonexistent_qa_file.png");
    ARU_EXPECT(!missing_path.has_value());
    if (!missing_path.has_value()) {
        ARU_EXPECT_EQ(missing_path.error().code, base::ErrorCode::IoFailure);
    }

    const std::array<std::byte, 12> corrupt_bytes{
        std::byte{0xDE}, std::byte{0xAD}, std::byte{0xBE}, std::byte{0xEF},
        std::byte{0x01}, std::byte{0x02}, std::byte{0x03}, std::byte{0x04},
        std::byte{0xFF}, std::byte{0xAA}, std::byte{0x55}, std::byte{0x11}
    };
    const auto corrupt_mem = render2d::decodeImageMemory(corrupt_bytes);
    ARU_EXPECT(!corrupt_mem.has_value());
    if (!corrupt_mem.has_value()) {
        ARU_EXPECT_EQ(corrupt_mem.error().code, base::ErrorCode::IoFailure);
    }

    const auto checker = render2d::makeCheckerboardImage(64u, 64u, 8u);
    ARU_EXPECT_EQ(checker.width, 64u);
    ARU_EXPECT_EQ(checker.height, 64u);
    ARU_EXPECT_EQ(checker.rgba8_pixels.size(), static_cast<size_t>(64u * 64u * 4u));
    ARU_EXPECT(checker.rgba8_pixels[0] != checker.rgba8_pixels[8u * 4u]);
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
        auto bad_size_img = render2d::DecodedImage{};
        bad_size_img.width  = 4u;
        bad_size_img.height = 4u;
        bad_size_img.rgba8_pixels.resize(12u);
        const auto bad_size_res = render2d::createTexture2D(device, sampler, bad_size_img);
        ARU_EXPECT(!bad_size_res.has_value());
        if (!bad_size_res.has_value()) {
            ARU_EXPECT_EQ(bad_size_res.error().code, base::ErrorCode::InvalidArgument);
        }

        // Error path: invalid sampler handle -> InvalidHandle.
        const auto valid_img   = render2d::makeCheckerboardImage(8u, 8u, 2u);
        const auto bad_samp_res = render2d::createTexture2D(device, gfx::SamplerHandle{}, valid_img);
        ARU_EXPECT(!bad_samp_res.has_value());
        if (!bad_samp_res.has_value()) {
            ARU_EXPECT_EQ(bad_samp_res.error().code, base::ErrorCode::InvalidHandle);
        }

        auto icon_result = render2d::loadTexture2D(device, sampler, iconAssetPath());
        ARU_EXPECT(icon_result.has_value());
        if (!icon_result.has_value()) {
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        auto icon_texture = icon_result.value();
        ARU_EXPECT(icon_texture.isValid());
        ARU_EXPECT(icon_texture.bindless_index != gfx::invalid_bindless_index);

        // Start with capacity 256 so submitting 1024 sprites forces dynamic buffer growth.
        auto batch_result = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
            .color_format            = gfx::Format::R8G8B8A8Unorm,
            .shader_spirv_words      = std::span{spirvWords},
            .max_frames_in_flight    = 1u,
            .initial_sprite_capacity = 256u
        });
        ARU_EXPECT(batch_result.has_value());
        if (!batch_result.has_value()) {
            render2d::destroyTexture2D(device, icon_texture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        auto  batch_owner  = std::move(batch_result.value());
        auto& sprite_batch = *batch_owner;

        constexpr auto target_extent = gfx::Extent2D{256u, 256u};
        const auto     target_usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled;
        const auto     target_res    = device.createImage(gfx::ImageDesc{
            .extent = target_extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = target_usage
        });
        ARU_EXPECT(target_res.has_value());
        if (!target_res.has_value()) {
            sprite_batch.destroy(device);
            render2d::destroyTexture2D(device, icon_texture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        auto offscreen_target = target_res.value();

        auto pool_res = device.createCommandPool();
        auto sem_res  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(pool_res.has_value() && sem_res.has_value());
        if (!pool_res.has_value() || !sem_res.has_value()) {
            if (sem_res.has_value()) {
                sem_res->reset();
            }
            if (pool_res.has_value()) {
                pool_res->reset();
            }
            static_cast<void>(device.destroyImage(offscreen_target));
            sprite_batch.destroy(device);
            render2d::destroyTexture2D(device, icon_texture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }

        auto  pool_owner = std::move(pool_res.value());
        auto& cmd_pool   = *pool_owner;
        auto  sem_owner  = std::move(sem_res.value());
        auto& timeline   = *sem_owner;
        auto  cmd_res    = cmd_pool.allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (!cmd_res.has_value()) {
            sem_owner.reset();
            pool_owner.reset();
            static_cast<void>(device.destroyImage(offscreen_target));
            sprite_batch.destroy(device);
            render2d::destroyTexture2D(device, icon_texture);
            static_cast<void>(device.destroySampler(sampler));
            return;
        }
        auto  cmd_owner = std::move(cmd_res.value());
        auto& cmd       = *cmd_owner;

        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(offscreen_target, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(cmd.beginRendering(offscreen_target, gfx::ColorAttachmentDesc{
            .load_op     = gfx::LoadOp::Clear,
            .store_op    = gfx::StoreOp::Store,
            .clear_color = {0.05f, 0.06f, 0.09f, 1.0f}
        }).has_value());

        auto cam = render2d::Camera2D{};
        cam.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};

        // Flush with 0 sprites returns 0 draw calls.
        sprite_batch.begin(cam);
        sprite_batch.end();
        const auto zero_sprite_flush = sprite_batch.flush(device, cmd, 0u, target_extent);
        ARU_EXPECT(zero_sprite_flush.has_value());
        if (zero_sprite_flush.has_value()) {
            ARU_EXPECT_EQ(zero_sprite_flush.value(), uint32_t{0u});
        }

        // Submit 1,024 sprites with mixed sort_layer and mixed textured/untextured indices.
        constexpr auto sprite_total = uint32_t{1024u};
        sprite_batch.begin(cam);
        for (auto i = uint32_t{0u}; i < sprite_total; ++i) {
            const auto x           = -120.0f + static_cast<float>(i % 32u) * 7.5f;
            const auto y           = -120.0f + static_cast<float>(i / 32u) * 7.5f;
            const auto is_textured = (i & 1u) == 0u;
            sprite_batch.drawSprite(render2d::SpriteDesc{
                .position               = {x, y},
                .size                   = {6.0f, 6.0f},
                .origin                 = {0.5f, 0.5f},
                .rotation_radians       = static_cast<float>(i % 16u) * 0.1f,
                .uv_min                 = {0.0f, 0.0f},
                .uv_max                 = {1.0f, 1.0f},
                .color                  = {1.0f, is_textured ? 1.0f : 0.6f, is_textured ? 1.0f : 0.3f, 1.0f},
                .bindless_texture_index = is_textured ? icon_texture.bindless_index : 0u,
                .sort_layer             = static_cast<float>((sprite_total - i) % 8u)
            });
        }
        sprite_batch.end();

        // Flush with Extent2D{0, 0} returns 0 draw calls without failing.
        const auto zero_extent_flush = sprite_batch.flush(device, cmd, 0u, gfx::Extent2D{0u, 0u});
        ARU_EXPECT(zero_extent_flush.has_value());
        if (zero_extent_flush.has_value()) {
            ARU_EXPECT_EQ(zero_extent_flush.value(), uint32_t{0u});
        }

        // Actual flush: all 1,024 sprites must be emitted in 1 GPU draw call.
        const auto flush_res = sprite_batch.flush(device, cmd, 0u, target_extent);
        cmd.endRendering();
        ARU_EXPECT(flush_res.has_value());
        if (flush_res.has_value()) {
            ARU_EXPECT_EQ(flush_res.value(), uint32_t{1u});
        }
        ARU_EXPECT_EQ(sprite_batch.spriteCount(), sprite_total);
        ARU_EXPECT_EQ(sprite_batch.lastDrawCallCount(), uint32_t{1u});

        ARU_EXPECT(cmd.transitionImage(offscreen_target, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());
        ARU_EXPECT(cmd.end().has_value());

        const std::array<const gfx::CommandBuffer*, 1> cmd_buffers{&cmd};
        const std::array<gfx::TimelineSemaphoreOp, 1>  signal_ops{
            gfx::TimelineSemaphoreOp{
                .semaphore = &timeline,
                .value     = 1u,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmd_buffers},
            .signal_timeline_semaphores = std::span{signal_ops}
        }).has_value());
        ARU_EXPECT(timeline.wait(1u).has_value());
        ARU_EXPECT(device.waitIdle().has_value());

        sprite_batch.destroy(device);
        render2d::destroyTexture2D(device, icon_texture);
        static_cast<void>(device.destroySampler(sampler));
        static_cast<void>(device.destroyImage(offscreen_target));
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
    auto cam = render3d::Camera3D{};
    cam.viewport_size = {1600.0f, 900.0f};

    // Basis vectors: unit length and mutually orthogonal
    const auto fwd   = cam.forward();
    const auto right = cam.right();
    const auto up    = cam.up();
    ARU_EXPECT(approxEq(math::length(fwd), 1.0f));
    ARU_EXPECT(approxEq(math::length(right), 1.0f));
    ARU_EXPECT(approxEq(math::length(up), 1.0f));
    ARU_EXPECT(approxEq(math::dot(fwd, right), 0.0f));
    ARU_EXPECT(approxEq(math::dot(fwd, up), 0.0f));
    ARU_EXPECT(approxEq(math::dot(right, up), 0.0f));

    // Distance between position() and target equals safeDistance()
    ARU_EXPECT(approxEq(math::length(cam.position() - cam.target), cam.safeDistance()));

    // Vulkan NDC projection check: [0, 1] depth and Y-flip (+Y view -> -Y NDC)
    const auto proj      = cam.projectionMatrix();
    const auto near_clip = proj * math::Vec4{0.0f, 0.0f, -cam.near_plane, 1.0f};
    const auto far_clip  = proj * math::Vec4{0.0f, 0.0f, -cam.far_plane, 1.0f};
    const auto up_clip   = proj * math::Vec4{0.0f, 1.0f, -5.0f, 1.0f};
    ARU_EXPECT(near_clip.w > 0.0f && far_clip.w > 0.0f && up_clip.w > 0.0f);
    ARU_EXPECT(approxEq(near_clip.z / near_clip.w, 0.0f));
    ARU_EXPECT(approxEq(far_clip.z / far_clip.w, 1.0f));
    ARU_EXPECT((up_clip.y / up_clip.w) < 0.0f);

    // orbit() clamps pitch_radians within [-1.48f, 1.48f]
    const auto yaw_before = cam.yaw_radians;
    cam.orbit(0.25f, 10.0f);
    ARU_EXPECT(approxEq(cam.yaw_radians, yaw_before + 0.25f));
    ARU_EXPECT(approxEq(cam.pitch_radians, 1.48f));
    cam.orbit(-0.50f, -20.0f);
    ARU_EXPECT(approxEq(cam.yaw_radians, yaw_before - 0.25f));
    ARU_EXPECT(approxEq(cam.pitch_radians, -1.48f));

    // pan() shifts target along right and up
    const auto target_before   = cam.target;
    const auto right_before    = cam.right();
    const auto up_before       = cam.up();
    cam.pan(2.5f, -1.5f);
    const auto expected_target = target_before + right_before * 2.5f + up_before * (-1.5f);
    ARU_EXPECT(approxEq(cam.target.x, expected_target.x));
    ARU_EXPECT(approxEq(cam.target.y, expected_target.y));
    ARU_EXPECT(approxEq(cam.target.z, expected_target.z));

    // zoom() ignores non-positive/NaN/Inf and clamps within [0.8f, 80.0f]
    const auto saved_dist = cam.distance;
    cam.zoom(0.0f);
    cam.zoom(-2.0f);
    cam.zoom(std::numeric_limits<float>::quiet_NaN());
    cam.zoom(std::numeric_limits<float>::infinity());
    ARU_EXPECT(approxEq(cam.distance, saved_dist));

    cam.zoom(0.001f);
    ARU_EXPECT(approxEq(cam.distance, 0.8f));
    cam.zoom(1000.0f);
    ARU_EXPECT(approxEq(cam.distance, 80.0f));

    // reset() restores default orbit parameters while preserving viewport_size
    cam.reset();
    ARU_EXPECT(approxEq(cam.distance, 5.8f));
    ARU_EXPECT(approxEq(cam.yaw_radians, 0.62f));
    ARU_EXPECT(approxEq(cam.pitch_radians, 0.40f));
    ARU_EXPECT(approxEq(cam.target.x, 0.0f));
    ARU_EXPECT(approxEq(cam.target.y, 0.5f));
    ARU_EXPECT(approxEq(cam.target.z, 0.0f));
    ARU_EXPECT(approxEq(cam.viewport_size.x, 1600.0f));
    ARU_EXPECT(approxEq(cam.viewport_size.y, 900.0f));
}

ARU_TEST("renderer.Camera3D screenPointToRay") {
    auto cam = render3d::Camera3D{};
    cam.viewport_size = {1280.0f, 720.0f};

    const auto expected_origin = cam.position();
    const auto fwd             = cam.forward();
    const auto right           = cam.right();
    const auto up              = cam.up();

    // Center pixel ray matches camera position and forward direction.
    const auto center_ray = cam.screenPointToRay({640.0f, 360.0f});
    ARU_EXPECT(approxEq(center_ray.origin.x, expected_origin.x));
    ARU_EXPECT(approxEq(center_ray.origin.y, expected_origin.y));
    ARU_EXPECT(approxEq(center_ray.origin.z, expected_origin.z));
    ARU_EXPECT(approxEq(math::length(center_ray.direction), 1.0f));
    ARU_EXPECT(approxEq(center_ray.direction.x, fwd.x));
    ARU_EXPECT(approxEq(center_ray.direction.y, fwd.y));
    ARU_EXPECT(approxEq(center_ray.direction.z, fwd.z));

    // Corner rays are unit length and match expected NDC quadrants (Y-up relative to forward).
    const auto top_left     = cam.screenPointToRay({0.0f, 0.0f});
    const auto bottom_right = cam.screenPointToRay({1280.0f, 720.0f});
    ARU_EXPECT(approxEq(math::length(top_left.direction), 1.0f));
    ARU_EXPECT(approxEq(math::length(bottom_right.direction), 1.0f));
    ARU_EXPECT(math::dot(top_left.direction, right) < 0.0f);
    ARU_EXPECT(math::dot(top_left.direction, up) > 0.0f);
    ARU_EXPECT(math::dot(top_left.direction, fwd) > 0.0f);
    ARU_EXPECT(math::dot(bottom_right.direction, right) > 0.0f);
    ARU_EXPECT(math::dot(bottom_right.direction, up) < 0.0f);
    ARU_EXPECT(math::dot(bottom_right.direction, fwd) > 0.0f);

    // Zero viewport_size does not produce NaN or Inf.
    cam.viewport_size = {0.0f, 0.0f};
    const auto zero_vp_ray = cam.screenPointToRay({0.0f, 0.0f});
    ARU_EXPECT(std::isfinite(zero_vp_ray.origin.x) && std::isfinite(zero_vp_ray.origin.y) && std::isfinite(zero_vp_ray.origin.z));
    ARU_EXPECT(std::isfinite(zero_vp_ray.direction.x) && std::isfinite(zero_vp_ray.direction.y) && std::isfinite(zero_vp_ray.direction.z));
    ARU_EXPECT(approxEq(math::length(zero_vp_ray.direction), 1.0f));
}

ARU_TEST("renderer.Procedural 3D meshes winding, indices, and normals") {
    constexpr auto pyramid_height = 1.6f;
    const auto     validate_mesh  = [&aruTestCtx](const render3d::MeshData& mesh) {
        ARU_EXPECT(!mesh.vertices.empty());
        ARU_EXPECT(!mesh.indices.empty());
        ARU_EXPECT_EQ(mesh.indices.size() % static_cast<size_t>(3u), static_cast<size_t>(0u));
        for (const auto idx : mesh.indices) {
            ARU_EXPECT(idx < static_cast<uint32_t>(mesh.vertices.size()));
        }
        for (const auto& v : mesh.vertices) {
            const auto n_len = math::length(math::Vec3{v.normal_v.x, v.normal_v.y, v.normal_v.z});
            ARU_EXPECT(approxEq(n_len, 1.0f, 1e-3f));
        }
    };

    const auto pyramid = render3d::makePyramidMesh(1.4f, pyramid_height);
    const auto cube    = render3d::makeCubeMesh(1.0f);
    const auto plane   = render3d::makePlaneMesh();
    const auto sphere  = render3d::makeUvSphereMesh();

    validate_mesh(pyramid);
    validate_mesh(cube);
    validate_mesh(plane);
    validate_mesh(sphere);

    auto pyr_min_y = std::numeric_limits<float>::infinity();
    auto pyr_max_y = -std::numeric_limits<float>::infinity();
    for (const auto& v : pyramid.vertices) {
        pyr_min_y = std::min(pyr_min_y, v.pos_u.y);
        pyr_max_y = std::max(pyr_max_y, v.pos_u.y);
    }
    ARU_EXPECT(approxEq(pyr_min_y, 0.0f));
    ARU_EXPECT(approxEq(pyr_max_y, pyramid_height));

    auto cube_min_y = std::numeric_limits<float>::infinity();
    auto cube_max_y = -std::numeric_limits<float>::infinity();
    for (const auto& v : cube.vertices) {
        cube_min_y = std::min(cube_min_y, v.pos_u.y);
        cube_max_y = std::max(cube_max_y, v.pos_u.y);
    }
    ARU_EXPECT(approxEq(cube_min_y, -0.5f));
    ARU_EXPECT(approxEq(cube_max_y, 0.5f));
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

        auto renderer_res = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
            .color_format          = gfx::Format::R8G8B8A8Unorm,
            .depth_format          = gfx::Format::D32Sfloat,
            .mesh_spirv_words      = std::span{meshSpirv},
            .grid_spirv_words      = std::span{gridSpirv},
            .gizmo_spirv_words     = std::span{gizmoSpirv},
            .max_frames_in_flight  = 1u,
            .initial_draw_capacity = 2u
        });
        ARU_EXPECT(renderer_res.has_value());
        if (!renderer_res.has_value()) {
            static_cast<void>(device.destroyImage(depthTarget));
            static_cast<void>(device.destroyImage(colorTarget));
            return;
        }
        auto  renderer_owner = std::move(renderer_res.value());
        auto& renderer3d     = *renderer_owner;

        auto pyramid_res = render3d::uploadMesh(device, render3d::makePyramidMesh());
        auto cube_res    = render3d::uploadMesh(device, render3d::makeCubeMesh());
        auto sphere_res  = render3d::uploadMesh(device, render3d::makeUvSphereMesh());
        ARU_EXPECT(pyramid_res.has_value() && cube_res.has_value() && sphere_res.has_value());
        if (!pyramid_res.has_value() || !cube_res.has_value() || !sphere_res.has_value()) {
            if (pyramid_res.has_value()) {
                render3d::destroyMesh(device, pyramid_res.value());
            }
            if (cube_res.has_value()) {
                render3d::destroyMesh(device, cube_res.value());
            }
            if (sphere_res.has_value()) {
                render3d::destroyMesh(device, sphere_res.value());
            }
            renderer3d.destroy(device);
            static_cast<void>(device.destroyImage(depthTarget));
            static_cast<void>(device.destroyImage(colorTarget));
            return;
        }
        auto pyramid_mesh = pyramid_res.value();
        auto cube_mesh    = cube_res.value();
        auto sphere_mesh  = sphere_res.value();

        auto pool_res = device.createCommandPool();
        auto sem_res  = device.createTimelineSemaphore(0u);
        ARU_EXPECT(pool_res.has_value() && sem_res.has_value());
        if (pool_res.has_value() && sem_res.has_value()) {
            auto  pool_owner = std::move(pool_res.value());
            auto& cmd_pool   = *pool_owner;
            auto  sem_owner  = std::move(sem_res.value());
            auto& timeline   = *sem_owner;
            auto  cmd_res    = cmd_pool.allocateCommandBuffer();
            ARU_EXPECT(cmd_res.has_value());
            if (cmd_res.has_value()) {
                auto  cmd_owner = std::move(cmd_res.value());
                auto& cmd       = *cmd_owner;
                auto  cam       = render3d::Camera3D{};
                cam.viewport_size = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};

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
                renderer3d.drawMesh(pyramid_mesh, render3d::MeshDrawDesc{.model_matrix = math::Mat4::translate({0.0f, 0.0f, 0.0f})});
                renderer3d.drawMesh(cube_mesh, render3d::MeshDrawDesc{.model_matrix = math::Mat4::translate({0.0f, -0.5f, 0.0f})});
                renderer3d.drawMesh(sphere_mesh, render3d::MeshDrawDesc{.model_matrix = math::Mat4::translate({2.0f, 0.5f, 0.0f})});
                renderer3d.end();
                ARU_EXPECT_EQ(renderer3d.queuedMeshCount(), uint32_t{3u});
                ARU_EXPECT(renderer3d.uploadFrameData(device, 0u).has_value());

                const auto zero_extent_meshes = renderer3d.flushMeshes(device, cmd, 0u, gfx::Extent2D{0u, 0u}, false);
                const auto zero_extent_grid   = renderer3d.flushGrid(cmd, 0u, gfx::Extent2D{0u, 0u});
                const auto zero_extent_gizmo  = renderer3d.flushGizmo(cmd, 0u, gfx::Extent2D{0u, 0u});
                ARU_EXPECT(zero_extent_meshes.has_value() && zero_extent_meshes.value() == 0u);
                ARU_EXPECT(zero_extent_grid.has_value() && zero_extent_grid.value() == 0u);
                ARU_EXPECT(zero_extent_gizmo.has_value() && zero_extent_gizmo.value() == 0u);

                const auto solid_draws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                ARU_EXPECT(solid_draws.has_value());
                if (solid_draws.has_value()) {
                    ARU_EXPECT_EQ(solid_draws.value(), uint32_t{3u});
                }
                ARU_EXPECT_EQ(renderer3d.lastMeshDrawCalls(), uint32_t{3u});

                if (renderer3d.isWireframeSupported()) {
                    const auto wire_draws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, true);
                    ARU_EXPECT(wire_draws.has_value());
                    if (wire_draws.has_value()) {
                        ARU_EXPECT_EQ(wire_draws.value(), uint32_t{3u});
                    }
                }

                const auto grid_draws = renderer3d.flushGrid(cmd, 0u, targetExtent);
                ARU_EXPECT(grid_draws.has_value());
                if (grid_draws.has_value()) {
                    ARU_EXPECT(grid_draws.value() > 0u);
                }

                const auto gizmo_draws = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                ARU_EXPECT(gizmo_draws.has_value());
                if (gizmo_draws.has_value()) {
                    ARU_EXPECT(gizmo_draws.value() > 0u);
                }

                // Pass B: Empty mesh queue (Scene3DPass disabled / empty) while Grid + Gizmo still flush cleanly.
                renderer3d.begin(cam);
                renderer3d.end();
                ARU_EXPECT_EQ(renderer3d.queuedMeshCount(), uint32_t{0u});
                ARU_EXPECT(renderer3d.uploadFrameData(device, 0u).has_value());

                const auto empty_mesh_draws = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                ARU_EXPECT(empty_mesh_draws.has_value() && empty_mesh_draws.value() == 0u);
                const auto grid_draws_2  = renderer3d.flushGrid(cmd, 0u, targetExtent);
                const auto gizmo_draws_2 = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                ARU_EXPECT(grid_draws_2.has_value() && grid_draws_2.value() > 0u);
                ARU_EXPECT(gizmo_draws_2.has_value() && gizmo_draws_2.value() > 0u);

                cmd.endRendering();
                ARU_EXPECT(cmd.transitionImage(colorTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value());
                ARU_EXPECT(cmd.end().has_value());

                const std::array<const gfx::CommandBuffer*, 1> cmd_buffers{&cmd};
                const std::array<gfx::TimelineSemaphoreOp, 1>  signal_ops{
                    gfx::TimelineSemaphoreOp{
                        .semaphore = &timeline,
                        .value     = 1u,
                        .stage     = gfx::PipelineStageFlag::AllCommands
                    }
                };
                ARU_EXPECT(graphicsQueue.submit(gfx::QueueSubmitDesc{
                    .command_buffers            = std::span{cmd_buffers},
                    .signal_timeline_semaphores = std::span{signal_ops}
                }).has_value());
                ARU_EXPECT(timeline.wait(1u).has_value());
                ARU_EXPECT(device.waitIdle().has_value());
                cmd_owner.reset();
            }

            pool_owner.reset();
            sem_owner.reset();
        }

        render3d::destroyMesh(device, sphere_mesh);
        render3d::destroyMesh(device, cube_mesh);
        render3d::destroyMesh(device, pyramid_mesh);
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
            auto batch_res = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
                .color_format            = gfx::Format::R8G8B8A8Unorm,
                .shader_spirv_words      = std::span{spriteSpirv},
                .max_frames_in_flight    = 1u,
                .initial_sprite_capacity = 16u
            });
            ARU_EXPECT(batch_res.has_value());
            if (batch_res.has_value()) {
                auto       batch_owner        = std::move(batch_res.value());
                auto&      sprite_batch       = *batch_owner;
                const auto baseline_pipelines = device.pipelineCount();
                ARU_EXPECT_EQ(baseline_pipelines, static_cast<size_t>(1u));

                const auto render_sprite_frame = [&](uint64_t signal_value) -> bool {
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

                    auto cam = render2d::Camera2D{};
                    cam.viewport_size = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};
                    sprite_batch.begin(cam);
                    sprite_batch.drawSprite(render2d::SpriteDesc{
                        .position               = {0.0f, 0.0f},
                        .size                   = {16.0f, 16.0f},
                        .color                  = {1.0f, 0.6f, 0.2f, 1.0f},
                        .bindless_texture_index = 0u
                    });
                    sprite_batch.end();
                    const auto flush_res = sprite_batch.flush(device, cmd, 0u, targetExtent);
                    cmd.endRendering();
                    if (!flush_res.has_value() || flush_res.value() != 1u) {
                        return false;
                    }
                    if (!cmd.transitionImage(colorTarget, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ShaderReadOnly).has_value()) {
                        return false;
                    }
                    if (!cmd.end().has_value()) {
                        return false;
                    }
                    return submitAndWait(signal_value);
                };

                // Empty & corrupt SPIR-V must fail cleanly without touching the live pipeline.
                const auto empty_res = sprite_batch.reloadPipeline(device, std::span<const uint32_t>{}, timeline, 1u);
                ARU_EXPECT(!empty_res.has_value());
                if (!empty_res.has_value()) {
                    ARU_EXPECT_EQ(empty_res.error().code, base::ErrorCode::InvalidArgument);
                }
                const auto corrupt_res = sprite_batch.reloadPipeline(device, std::span{corruptSpirv}, timeline, 1u);
                ARU_EXPECT(!corrupt_res.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), baseline_pipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

                // Old pipeline stays alive and still renders cleanly.
                ARU_EXPECT(render_sprite_frame(1u));

                // Valid reload defers old pipeline onto timeline value 2.
                const auto reload_ok = sprite_batch.reloadPipeline(device, std::span{spriteSpirv}, timeline, 2u);
                ARU_EXPECT(reload_ok.has_value());
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));

                // Render 1 frame using reloaded pipeline, signal timeline value 2, wait, and drain.
                ARU_EXPECT(render_sprite_frame(2u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), baseline_pipelines);

                ARU_EXPECT(device.waitIdle().has_value());
                sprite_batch.destroy(device);
                ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
            }
        }

        // 2. Renderer3D::reloadPipelines()
        {
            auto renderer_res = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
                .color_format          = gfx::Format::R8G8B8A8Unorm,
                .depth_format          = gfx::Format::D32Sfloat,
                .mesh_spirv_words      = std::span{meshSpirv},
                .grid_spirv_words      = std::span{gridSpirv},
                .gizmo_spirv_words     = std::span{gizmoSpirv},
                .max_frames_in_flight  = 1u,
                .initial_draw_capacity = 4u
            });
            auto pyramid_res = render3d::uploadMesh(device, render3d::makePyramidMesh());
            ARU_EXPECT(renderer_res.has_value() && pyramid_res.has_value());
            if (renderer_res.has_value() && pyramid_res.has_value()) {
                auto  renderer_owner = std::move(renderer_res.value());
                auto& renderer3d     = *renderer_owner;
                auto  pyramid_mesh   = pyramid_res.value();

                const auto initial_wireframe = renderer3d.isWireframeSupported();
                const auto mesh_pipe_count   = initial_wireframe ? static_cast<size_t>(2u) : static_cast<size_t>(1u);
                const auto full_pipe_count   = mesh_pipe_count + static_cast<size_t>(2u);
                const auto base_pipelines    = device.pipelineCount();
                ARU_EXPECT_EQ(base_pipelines, full_pipe_count);

                const auto render_3d_frame = [&](uint64_t signal_value) -> bool {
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

                    auto cam = render3d::Camera3D{};
                    cam.viewport_size = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};
                    renderer3d.begin(cam);
                    renderer3d.drawMesh(pyramid_mesh, render3d::MeshDrawDesc{});
                    renderer3d.end();
                    if (!renderer3d.uploadFrameData(device, 0u).has_value()) {
                        cmd.endRendering();
                        return false;
                    }

                    const auto solid_res = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, false);
                    auto       ok        = solid_res.has_value() && solid_res.value() == 1u;
                    if (ok && renderer3d.isWireframeSupported()) {
                        const auto wire_res = renderer3d.flushMeshes(device, cmd, 0u, targetExtent, true);
                        ok                  = wire_res.has_value() && wire_res.value() == 1u;
                    }
                    const auto grid_res  = renderer3d.flushGrid(cmd, 0u, targetExtent);
                    const auto gizmo_res = renderer3d.flushGizmo(cmd, 0u, targetExtent);
                    ok                   = ok && grid_res.has_value() && grid_res.value() > 0u && gizmo_res.has_value() && gizmo_res.value() > 0u;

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
                    return submitAndWait(signal_value);
                };

                // Empty reload descriptor is a no-op returning success.
                const auto noop_res = renderer3d.reloadPipelines(device, render3d::Renderer3DReloadDesc{}, timeline, 3u);
                ARU_EXPECT(noop_res.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), base_pipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));

                // Valid mesh + corrupt grid fails cleanly and destroys uncommitted new mesh pipelines.
                const auto partial_fail_res = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{
                        .mesh_spirv_words = std::span{meshSpirv},
                        .grid_spirv_words = std::span{corruptSpirv}
                    },
                    timeline,
                    3u
                );
                ARU_EXPECT(!partial_fail_res.has_value());
                ARU_EXPECT_EQ(device.pipelineCount(), base_pipelines);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initial_wireframe);

                // All old pipelines remain alive and still render cleanly.
                ARU_EXPECT(render_3d_frame(3u));

                // Partial reload (mesh only).
                const auto partial_ok = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{.mesh_spirv_words = std::span{meshSpirv}},
                    timeline,
                    4u
                );
                ARU_EXPECT(partial_ok.has_value());
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initial_wireframe);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), mesh_pipe_count);
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(0u));
                ARU_EXPECT(render_3d_frame(4u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), mesh_pipe_count);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), base_pipelines);

                // Full reload (mesh + grid + gizmo).
                const auto full_ok = renderer3d.reloadPipelines(
                    device,
                    render3d::Renderer3DReloadDesc{
                        .mesh_spirv_words  = std::span{meshSpirv},
                        .grid_spirv_words  = std::span{gridSpirv},
                        .gizmo_spirv_words = std::span{gizmoSpirv}
                    },
                    timeline,
                    5u
                );
                ARU_EXPECT(full_ok.has_value());
                ARU_EXPECT_EQ(renderer3d.isWireframeSupported(), initial_wireframe);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), full_pipe_count);
                ARU_EXPECT(render_3d_frame(5u));
                ARU_EXPECT_EQ(device.collectDeferredDestructions(), full_pipe_count);
                ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(0u));
                ARU_EXPECT_EQ(device.pipelineCount(), base_pipelines);

                ARU_EXPECT(device.waitIdle().has_value());
                render3d::destroyMesh(device, pyramid_mesh);
                renderer3d.destroy(device);
            }
            else {
                if (pyramid_res.has_value()) {
                    render3d::destroyMesh(device, pyramid_res.value());
                }
                if (renderer_res.has_value()) {
                    renderer_res.value()->destroy(device);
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
