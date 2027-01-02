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

ARU_TEST("renderer.Renderer3D shadow mapping, 2 point lights, and shadow reload") {
    const auto mesh_spirv   = loadShaderSpirv("mesh3d.spv");
    const auto shadow_spirv = loadShaderSpirv("shadow3d.spv");
    const auto grid_spirv   = loadShaderSpirv("grid3d.spv");
    const auto gizmo_spirv  = loadShaderSpirv("gizmo3d.spv");
    ARU_EXPECT(!mesh_spirv.empty() && !shadow_spirv.empty() && !grid_spirv.empty() && !gizmo_spirv.empty());
    if (mesh_spirv.empty() || shadow_spirv.empty() || grid_spirv.empty() || gizmo_spirv.empty()) {
        return;
    }

    auto ctx_res = win::createContext();
    ARU_EXPECT(ctx_res.has_value());
    if (!ctx_res.has_value()) {
        return;
    }
    auto ctx_owner = std::move(*ctx_res);

    auto win_res = ctx_owner->createWindow(win::WindowDesc{
        .title  = "ArunimestaShadow3DTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(win_res.has_value());
    if (!win_res.has_value()) {
        return;
    }
    auto win_owner = std::move(*win_res);

    {
        auto inst_res = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaShadow3DTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(*inst_res);
        auto& inst       = *inst_owner;

        auto surface_res = inst.createSurface(win_owner->nativeSurfaceHandle());
        ARU_EXPECT(surface_res.has_value());
        if (!surface_res.has_value()) {
            return;
        }
        auto  surface_owner = std::move(*surface_res);
        auto& surface       = *surface_owner;

        auto adapter_res = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        ARU_EXPECT(adapter_res.has_value());
        if (!adapter_res.has_value()) {
            return;
        }
        auto device_res = inst.createDevice(gfx::DeviceDesc{
            .adapter_index = adapter_res->get().info().adapter_index
        }, &surface);
        ARU_EXPECT(device_res.has_value());
        if (!device_res.has_value()) {
            return;
        }
        auto  device_owner = std::move(*device_res);
        auto& device       = *device_owner;

        auto gfx_q_res = device.graphicsQueue();
        ARU_EXPECT(gfx_q_res.has_value());
        if (!gfx_q_res.has_value()) {
            return;
        }
        const auto& gfx_queue = gfx_q_res->get();

        constexpr auto target_extent = gfx::Extent2D{128u, 128u};
        const auto color_res = device.createImage(gfx::ImageDesc{
            .extent = target_extent,
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
        });
        const auto depth_res = device.createImage(gfx::ImageDesc{
            .extent = target_extent,
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        auto pool_res = device.createCommandPool();
        auto sem_res  = device.createTimelineSemaphore(0u);
        auto cube_res = render3d::uploadMesh(device, render3d::makeCubeMesh());
        auto plane_res = render3d::uploadMesh(device, render3d::makePlaneMesh());
        auto renderer_res = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
            .color_format          = gfx::Format::R8G8B8A8Unorm,
            .depth_format          = gfx::Format::D32Sfloat,
            .mesh_spirv_words      = std::span{mesh_spirv},
            .grid_spirv_words      = std::span{grid_spirv},
            .gizmo_spirv_words     = std::span{gizmo_spirv},
            .max_frames_in_flight  = 1u,
            .initial_draw_capacity = 8u,
            .shadow_spirv_words    = std::span{shadow_spirv},
            .shadow_map_resolution = 512u
        });
        ARU_EXPECT(color_res.has_value() && depth_res.has_value() && pool_res.has_value() &&
                   sem_res.has_value() && cube_res.has_value() && plane_res.has_value() && renderer_res.has_value());
        if (!color_res.has_value() || !depth_res.has_value() || !pool_res.has_value() ||
            !sem_res.has_value() || !cube_res.has_value() || !plane_res.has_value() || !renderer_res.has_value()) {
            return;
        }

        const auto color_target = *color_res;
        const auto depth_target = *depth_res;
        auto       pool_owner   = std::move(*pool_res);
        auto       sem_owner    = std::move(*sem_res);
        auto       cube_mesh    = *cube_res;
        auto       plane_mesh   = *plane_res;
        auto       r_owner      = std::move(*renderer_res);
        auto&      renderer3d   = *r_owner;

        ARU_EXPECT(renderer3d.isShadowMapSupported());
        ARU_EXPECT_EQ(render3d::max_point_lights, uint32_t{2u});

        auto cmd_res = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;

            const auto run_frame = [&](uint64_t signal_value, bool shadow_enabled) -> bool {
                if (!cmd.reset().has_value() || !cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value()) {
                    return false;
                }
                auto cam          = render3d::Camera3D{};
                cam.viewport_size = {128.0f, 128.0f};
                auto lighting     = render3d::SceneLighting3D{};
                lighting.shadow.enabled    = shadow_enabled;
                lighting.point_light_count = 2u;
                lighting.point_lights[0]   = render3d::PointLight3D{.position = {0.0f, 2.0f, 0.0f}, .radius = 8.0f, .color = {0.2f, 0.9f, 1.0f}, .intensity = 3.0f};
                lighting.point_lights[1]   = render3d::PointLight3D{.position = {2.0f, 1.5f, 1.0f}, .radius = 7.0f, .color = {1.0f, 0.3f, 0.2f}, .intensity = 2.5f};

                renderer3d.begin(cam, lighting);
                renderer3d.drawMesh(plane_mesh, render3d::MeshDrawDesc{});
                renderer3d.drawMesh(cube_mesh, render3d::MeshDrawDesc{.model_matrix = math::Mat4::translate({0.0f, 0.5f, 0.0f})});
                renderer3d.end();
                if (!renderer3d.uploadFrameData(device, 0u).has_value()) {
                    return false;
                }

                const auto shadow_res = renderer3d.flushShadowMap(device, cmd, 0u);
                if (!shadow_res.has_value()) {
                    return false;
                }
                if (shadow_enabled && shadow_res.value() != 2u) {
                    return false;
                }
                if (!shadow_enabled && shadow_res.value() != 0u) {
                    return false;
                }

                if (!cmd.transitionImage(color_target, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value() ||
                    !cmd.transitionImage(depth_target, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value()) {
                    return false;
                }
                if (!cmd.beginRendering(
                        color_target,
                        gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.1f, 0.1f, 0.15f, 1.0f}},
                        depth_target,
                        gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
                    ).has_value()) {
                    return false;
                }
                const auto mesh_res = renderer3d.flushMeshes(device, cmd, 0u, target_extent, false);
                cmd.endRendering();
                if (!mesh_res.has_value() || mesh_res.value() != 2u) {
                    return false;
                }
                if (!cmd.end().has_value()) {
                    return false;
                }

                const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
                const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                    gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = signal_value, .stage = gfx::PipelineStageFlag::AllCommands}
                };
                return gfx_queue.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value() &&
                       sem_owner->wait(signal_value).has_value();
            };

            ARU_EXPECT(run_frame(1u, true));
            ARU_EXPECT_EQ(renderer3d.lastShadowDrawCalls(), uint32_t{2u});
            ARU_EXPECT(run_frame(2u, false));
            ARU_EXPECT_EQ(renderer3d.lastShadowDrawCalls(), uint32_t{0u});

            // Reload shadow pipeline cleanly.
            const auto reload_res = renderer3d.reloadPipelines(
                device,
                render3d::Renderer3DReloadDesc{.shadow_spirv_words = std::span{shadow_spirv}},
                *sem_owner,
                3u
            );
            ARU_EXPECT(reload_res.has_value());
            ARU_EXPECT_EQ(device.pendingDestructionCount(), static_cast<size_t>(1u));
            ARU_EXPECT(run_frame(3u, true));
            ARU_EXPECT_EQ(device.collectDeferredDestructions(), static_cast<size_t>(1u));
            cmd_owner.reset();
        }

        ARU_EXPECT(device.waitIdle().has_value());
        render3d::destroyMesh(device, plane_mesh);
        render3d::destroyMesh(device, cube_mesh);
        renderer3d.destroy(device);
        sem_owner.reset();
        pool_owner.reset();
        static_cast<void>(device.destroyImage(depth_target));
        static_cast<void>(device.destroyImage(color_target));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("renderer.Textured 3D materials and native glTF 2.0 GLB loader") {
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

    // Build a valid minimal GLB with 1 triangle, POSITION, NORMAL, TEXCOORD_0, indices, node translation, and material.
    auto bin_chunk = std::vector<std::byte>{};
    // 3 positions (36B, offset 0)
    append_f32(bin_chunk, -0.5f); append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f);
    append_f32(bin_chunk,  0.5f); append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f);
    append_f32(bin_chunk,  0.0f); append_f32(bin_chunk, 1.0f); append_f32(bin_chunk, 0.0f);
    // 3 normals (36B, offset 36)
    append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 1.0f);
    append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 1.0f);
    append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 1.0f);
    // 3 UVs (24B, offset 72)
    append_f32(bin_chunk, 0.0f); append_f32(bin_chunk, 0.0f);
    append_f32(bin_chunk, 1.0f); append_f32(bin_chunk, 0.0f);
    append_f32(bin_chunk, 0.5f); append_f32(bin_chunk, 1.0f);
    // 3 uint16 indices (6B, offset 96) + 2B padding -> 104B
    append_u16(bin_chunk, 0u);
    append_u16(bin_chunk, 1u);
    append_u16(bin_chunk, 2u);
    while ((bin_chunk.size() % 4u) != 0u) {
        bin_chunk.push_back(std::byte{0u});
    }

    auto json_str = std::string{
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
        R"("nodes":[{"name":"TriNode","mesh":0,"translation":[2.0,3.0,-1.0]}],)"
        R"("materials":[{"name":"Gold","pbrMetallicRoughness":{"baseColorFactor":[0.9,0.75,0.2,1.0],"roughnessFactor":0.3,"metallicFactor":0.8}}],)"
        R"("meshes":[{"name":"TriMesh","primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"indices":3,"material":0}]}],)"
        R"("buffers":[{"byteLength":104}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":24},{"buffer":0,"byteOffset":96,"byteLength":6}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}]})"
    };
    while ((json_str.size() % 4u) != 0u) {
        json_str.push_back(' ');
    }

    auto glb = std::vector<std::byte>{};
    const auto total_len = static_cast<uint32_t>(12u + 8u + json_str.size() + 8u + bin_chunk.size());
    append_le32(glb, 0x46546C67u);
    append_le32(glb, 2u);
    append_le32(glb, total_len);
    append_le32(glb, static_cast<uint32_t>(json_str.size()));
    append_le32(glb, 0x4E4F534Au);
    for (const auto ch : json_str) {
        glb.push_back(static_cast<std::byte>(ch));
    }
    append_le32(glb, static_cast<uint32_t>(bin_chunk.size()));
    append_le32(glb, 0x004E4942u);
    glb.insert(glb.end(), bin_chunk.begin(), bin_chunk.end());

    const auto parsed_res = render3d::loadGlbMemory(glb);
    ARU_EXPECT(parsed_res.has_value());
    if (!parsed_res.has_value()) {
        return;
    }
    const auto& asset = *parsed_res;
    ARU_EXPECT_EQ(asset.primitives.size(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(asset.materials.size(), static_cast<size_t>(1u));
    ARU_EXPECT_EQ(asset.primitives[0].mesh.vertices.size(), static_cast<size_t>(3u));
    ARU_EXPECT_EQ(asset.primitives[0].mesh.indices.size(), static_cast<size_t>(3u));
    ARU_EXPECT(approxEq(asset.primitives[0].node_matrix[3].x, 2.0f));
    ARU_EXPECT(approxEq(asset.primitives[0].node_matrix[3].y, 3.0f));
    ARU_EXPECT(approxEq(asset.primitives[0].node_matrix[3].z, -1.0f));
    ARU_EXPECT(approxEq(asset.materials[0].roughness_factor, 0.3f));
    ARU_EXPECT(approxEq(asset.materials[0].metallic_factor, 0.8f));

    // Malformed GLB guards.
    const auto short_buf = std::array<std::byte, 8>{};
    ARU_EXPECT(!render3d::loadGlbMemory(short_buf).has_value());
    auto bad_magic = glb;
    bad_magic[0] = std::byte{'X'};
    ARU_EXPECT(!render3d::loadGlbMemory(bad_magic).has_value());
    auto bad_ver = glb;
    bad_ver[4] = std::byte{1u};
    ARU_EXPECT(!render3d::loadGlbMemory(bad_ver).has_value());
    ARU_EXPECT(!render3d::loadGltfFile("").has_value());
    ARU_EXPECT(!render3d::loadGltfFile("nonexistent_model_phase8b.glb").has_value());

    // GPU upload + textured draw with albedo/normal/roughness maps + shadow + 2 point lights.
    const auto mesh_spirv   = loadShaderSpirv("mesh3d.spv");
    const auto shadow_spirv = loadShaderSpirv("shadow3d.spv");
    const auto grid_spirv   = loadShaderSpirv("grid3d.spv");
    const auto gizmo_spirv  = loadShaderSpirv("gizmo3d.spv");
    ARU_EXPECT(!mesh_spirv.empty() && !shadow_spirv.empty() && !grid_spirv.empty() && !gizmo_spirv.empty());
    if (mesh_spirv.empty() || shadow_spirv.empty() || grid_spirv.empty() || gizmo_spirv.empty()) {
        return;
    }

    auto ctx_res = win::createContext();
    ARU_EXPECT(ctx_res.has_value());
    if (!ctx_res.has_value()) {
        return;
    }
    auto ctx_owner = std::move(*ctx_res);
    auto win_res   = ctx_owner->createWindow(win::WindowDesc{
        .title  = "ArunimestaGltfTexturedTestHidden",
        .extent = win::WindowExtent{256u, 256u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    });
    ARU_EXPECT(win_res.has_value());
    if (!win_res.has_value()) {
        return;
    }
    auto win_owner = std::move(*win_res);

    {
        auto inst_res = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "ArunimestaGltfTexturedTests",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(*inst_res);
        auto& inst       = *inst_owner;

        auto surface_res = inst.createSurface(win_owner->nativeSurfaceHandle());
        ARU_EXPECT(surface_res.has_value());
        if (!surface_res.has_value()) {
            return;
        }
        auto surface_owner = std::move(*surface_res);

        auto adapter_res = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, surface_owner.get());
        ARU_EXPECT(adapter_res.has_value());
        if (!adapter_res.has_value()) {
            return;
        }

        auto device_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adapter_res->get().info().adapter_index}, surface_owner.get());
        ARU_EXPECT(device_res.has_value());
        if (!device_res.has_value()) {
            return;
        }
        auto  device_owner = std::move(*device_res);
        auto& device       = *device_owner;
        auto  gfx_q_res    = device.graphicsQueue();
        ARU_EXPECT(gfx_q_res.has_value());
        if (!gfx_q_res.has_value()) {
            return;
        }
        const auto& gfx_q = gfx_q_res->get();

        auto sampler_res = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Linear,
            .mag_filter = gfx::FilterMode::Linear,
            .address_u  = gfx::AddressMode::Repeat,
            .address_v  = gfx::AddressMode::Repeat
        });
        auto color_res = device.createImage(gfx::ImageDesc{
            .extent = {128u, 128u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
        });
        auto depth_res = device.createImage(gfx::ImageDesc{
            .extent = {128u, 128u},
            .format = gfx::Format::D32Sfloat,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
        });
        auto pool_res     = device.createCommandPool();
        auto sem_res      = device.createTimelineSemaphore(0u);
        auto renderer_res = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
            .color_format          = gfx::Format::R8G8B8A8Unorm,
            .depth_format          = gfx::Format::D32Sfloat,
            .mesh_spirv_words      = std::span{mesh_spirv},
            .grid_spirv_words      = std::span{grid_spirv},
            .gizmo_spirv_words     = std::span{gizmo_spirv},
            .max_frames_in_flight  = 1u,
            .initial_draw_capacity = 8u,
            .shadow_spirv_words    = std::span{shadow_spirv},
            .shadow_map_resolution = 512u
        });
        ARU_EXPECT(sampler_res.has_value() && color_res.has_value() && depth_res.has_value() && pool_res.has_value() && sem_res.has_value() && renderer_res.has_value());
        if (!sampler_res.has_value() || !color_res.has_value() || !depth_res.has_value() || !pool_res.has_value() || !sem_res.has_value() || !renderer_res.has_value()) {
            return;
        }

        auto gpu_gltf_res = render3d::uploadGltfAsset(device, *sampler_res, asset);
        auto albedo_res   = render2d::createTexture2D(device, *sampler_res, render2d::makeCheckerboardImage(16u, 16u, 4u));
        auto flat_img     = render2d::DecodedImage{.width = 4u, .height = 4u, .rgba8_pixels = std::vector<std::byte>(4u * 4u * 4u, std::byte{128u})};
        for (auto p = size_t{0u}; p < flat_img.rgba8_pixels.size(); p += 4u) {
            flat_img.rgba8_pixels[p + 2u] = std::byte{255u};
            flat_img.rgba8_pixels[p + 3u] = std::byte{255u};
        }
        auto normal_res = render2d::createTexture2D(device, *sampler_res, flat_img);
        auto mr_res     = render2d::createTexture2D(device, *sampler_res, flat_img);
        ARU_EXPECT(gpu_gltf_res.has_value() && albedo_res.has_value() && normal_res.has_value() && mr_res.has_value());

        auto       gpu_gltf    = std::move(*gpu_gltf_res);
        auto       albedo_tex  = *albedo_res;
        auto       normal_tex  = *normal_res;
        auto       mr_tex      = *mr_res;
        auto       pool_owner  = std::move(*pool_res);
        auto       sem_owner   = std::move(*sem_res);
        auto       r_owner     = std::move(*renderer_res);
        auto&      renderer3d  = *r_owner;
        auto       cmd_res     = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value() && gpu_gltf.isValid());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());

            auto cam          = render3d::Camera3D{};
            cam.viewport_size = {128.0f, 128.0f};
            auto lighting     = render3d::SceneLighting3D{};
            lighting.point_light_count = 2u;
            lighting.point_lights[0]   = render3d::PointLight3D{.position = {2.0f, 4.0f, 0.5f}, .radius = 8.0f, .color = {0.2f, 0.9f, 1.0f}, .intensity = 3.0f};
            lighting.point_lights[1]   = render3d::PointLight3D{.position = {0.0f, 2.0f, 1.0f}, .radius = 7.0f, .color = {1.0f, 0.4f, 0.2f}, .intensity = 2.5f};

            renderer3d.begin(cam, lighting);
            renderer3d.drawMesh(gpu_gltf.primitives[0].mesh, render3d::MeshDrawDesc{
                .model_matrix            = gpu_gltf.primitives[0].node_matrix,
                .base_color              = gpu_gltf.materials[0].base_color_factor,
                .albedo_texture_index    = albedo_tex.bindless_index,
                .normal_texture_index    = normal_tex.bindless_index,
                .roughness_texture_index = mr_tex.bindless_index,
                .roughness               = 0.45f,
                .metallic                = 0.6f,
                .normal_strength         = 1.0f,
                .uv_scale                = 2.0f
            });
            renderer3d.end();
            ARU_EXPECT(renderer3d.uploadFrameData(device, 0u).has_value());
            ARU_EXPECT(renderer3d.flushShadowMap(device, cmd, 0u).has_value());
            ARU_EXPECT(cmd.transitionImage(*color_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
            ARU_EXPECT(cmd.transitionImage(*depth_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
            ARU_EXPECT(cmd.beginRendering(
                *color_res,
                gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.1f, 0.1f, 0.14f, 1.0f}},
                *depth_res,
                gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
            ).has_value());
            const auto draw_res = renderer3d.flushMeshes(device, cmd, 0u, {128u, 128u}, false);
            cmd.endRendering();
            ARU_EXPECT(draw_res.has_value() && draw_res.value() == 1u);
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }

        ARU_EXPECT(device.waitIdle().has_value());
        render3d::destroyGltfAsset(device, gpu_gltf);
        render2d::destroyTexture2D(device, mr_tex);
        render2d::destroyTexture2D(device, normal_tex);
        render2d::destroyTexture2D(device, albedo_tex);
        renderer3d.destroy(device);
        sem_owner.reset();
        pool_owner.reset();
        static_cast<void>(device.destroyImage(*depth_res));
        static_cast<void>(device.destroyImage(*color_res));
        static_cast<void>(device.destroySampler(*sampler_res));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }
}

ARU_TEST("renderer.SpriteAtlasGrid and SpriteAnimator") {
        // Guard zero columns/rows and NaN inset.
        const auto safe_atlas = render2d::SpriteAtlasGrid{.columns = 0u, .rows = 0u, .inset_uv = std::numeric_limits<float>::quiet_NaN()};
        ARU_EXPECT_EQ(safe_atlas.frameCount(), uint32_t{1u});
        const auto safe_uv = safe_atlas.frameUv(99u, false, false);
        ARU_EXPECT(approxEq(safe_uv.uv_min.x, 0.0f) && approxEq(safe_uv.uv_min.y, 0.0f));
        ARU_EXPECT(approxEq(safe_uv.uv_max.x, 1.0f) && approxEq(safe_uv.uv_max.y, 1.0f));

        // 4x2 atlas cell UV, inset clamping, and flips.
        const auto atlas = render2d::SpriteAtlasGrid{.columns = 4u, .rows = 2u, .inset_uv = 0.01f};
        ARU_EXPECT_EQ(atlas.frameCount(), uint32_t{8u});
        const auto f5 = atlas.frameUv(5u, false, false); // col=1, row=1
        ARU_EXPECT(approxEq(f5.uv_min.x, 0.26f) && approxEq(f5.uv_max.x, 0.49f));
        ARU_EXPECT(approxEq(f5.uv_min.y, 0.51f) && approxEq(f5.uv_max.y, 0.99f));

        const auto f5_flip = atlas.frameUv(5u, true, true);
        ARU_EXPECT(approxEq(f5_flip.uv_min.x, f5.uv_max.x) && approxEq(f5_flip.uv_max.x, f5.uv_min.x));
        ARU_EXPECT(approxEq(f5_flip.uv_min.y, f5.uv_max.y) && approxEq(f5_flip.uv_max.y, f5.uv_min.y));

        const auto clamped_last = atlas.frameUv(999u);
        const auto last_exact   = atlas.frameUv(7u);
        ARU_EXPECT(approxEq(clamped_last.uv_min.x, last_exact.uv_min.x) && approxEq(clamped_last.uv_min.y, last_exact.uv_min.y));

        const auto huge_inset = render2d::SpriteAtlasGrid{.columns = 4u, .rows = 2u, .inset_uv = 10.0f}.frameUv(0u);
        ARU_EXPECT(huge_inset.uv_min.x < huge_inset.uv_max.x && huge_inset.uv_min.y < huge_inset.uv_max.y);

        // Loop playback + wrap-around + restart=false keeps progress.
        auto anim = render2d::SpriteAnimator{};
        const auto loop_clip = render2d::SpriteAnimClip{.start_frame = 4u, .frame_count = 4u, .fps = 10.0f, .playback = render2d::SpriteAnimPlayback::Loop};
        anim.play(loop_clip, true);
        ARU_EXPECT_EQ(anim.current_frame, uint32_t{4u});
        ARU_EXPECT_EQ(anim.update(0.11f), uint32_t{5u});
        anim.play(loop_clip, false);
        ARU_EXPECT_EQ(anim.current_frame, uint32_t{5u});
        // Guard non-finite and non-positive dt.
        ARU_EXPECT_EQ(anim.update(0.0f), uint32_t{5u});
        ARU_EXPECT_EQ(anim.update(-1.0f), uint32_t{5u});
        ARU_EXPECT_EQ(anim.update(std::numeric_limits<float>::quiet_NaN()), uint32_t{5u});
        // Wrap around.
        ARU_EXPECT_EQ(anim.update(0.30f), uint32_t{4u});
        ARU_EXPECT(!anim.finished && anim.playing);
        // Zero fps guard.
        auto bad_fps = render2d::SpriteAnimator{};
        bad_fps.play(render2d::SpriteAnimClip{.start_frame = 2u, .frame_count = 3u, .fps = 0.0f, .playback = render2d::SpriteAnimPlayback::Loop}, true);
        ARU_EXPECT_EQ(bad_fps.update(1.0f), uint32_t{2u});

        // Once playback stops at final frame.
        auto once_anim = render2d::SpriteAnimator{};
        once_anim.play(render2d::SpriteAnimClip{.start_frame = 1u, .frame_count = 3u, .fps = 10.0f, .playback = render2d::SpriteAnimPlayback::Once}, true);
        ARU_EXPECT_EQ(once_anim.update(0.11f), uint32_t{2u});
        ARU_EXPECT(!once_anim.finished && once_anim.playing);
        ARU_EXPECT_EQ(once_anim.update(0.20f), uint32_t{3u});
        ARU_EXPECT(once_anim.finished && !once_anim.playing);
        ARU_EXPECT_EQ(once_anim.update(5.0f), uint32_t{3u});
        once_anim.reset();
        ARU_EXPECT_EQ(once_anim.current_frame, uint32_t{1u});
        ARU_EXPECT(!once_anim.finished);

        // PingPong sequence: 0, 1, 2, 3, 2, 1, 0
        auto pp = render2d::SpriteAnimator{};
        pp.play(render2d::SpriteAnimClip{.start_frame = 0u, .frame_count = 4u, .fps = 10.0f, .playback = render2d::SpriteAnimPlayback::PingPong}, true);
        const auto expected_pp = std::array<uint32_t, 7>{0u, 1u, 2u, 3u, 2u, 1u, 0u};
        ARU_EXPECT_EQ(pp.current_frame, expected_pp[0]);
        for (auto i = size_t{1u}; i < expected_pp.size(); ++i) {
            ARU_EXPECT_EQ(pp.update(0.10f), expected_pp[i]);
        }

        // Verify currentUv helper and ECS 2.0 custom component compatibility.
        const auto active_uv = anim.currentUv(atlas);
        const auto expect_uv = atlas.frameUv(anim.current_frame);
        ARU_EXPECT(approxEq(active_uv.uv_min.x, expect_uv.uv_min.x) && approxEq(active_uv.uv_min.y, expect_uv.uv_min.y));

        auto scene   = aru::engine::Scene{};
        const auto e = scene.createEntity("AnimatedSprite");
        ARU_EXPECT(scene.emplace<render2d::SpriteAnimator>(e, anim) != nullptr);
        ARU_EXPECT(scene.has<render2d::SpriteAnimator>(e));
        ARU_EXPECT_EQ(scene.get<render2d::SpriteAnimator>(e)->current_frame, anim.current_frame);
    }

    ARU_TEST("renderer.TilemapLayer and Frustum Culling") {
        auto layer = render2d::TilemapLayer{
            .width      = 0u,
            .height     = 0u,
            .tile_size  = {32.0f, 32.0f},
            .origin     = {-512.0f, -384.0f},
            .atlas      = {.columns = 4u, .rows = 2u, .inset_uv = 0.0f},
            .sort_layer = 0.0f
        };
        layer.resize(32u, 24u, 1u);
        ARU_EXPECT_EQ(layer.tileAt(0, 0), uint32_t{1u});
        ARU_EXPECT_EQ(layer.tileAt(-1, 0), render2d::empty_tile_id);
        ARU_EXPECT_EQ(layer.tileAt(32, 0), render2d::empty_tile_id);
        ARU_EXPECT_EQ(layer.tileAt(0, 24), render2d::empty_tile_id);
        ARU_EXPECT(layer.setTile(5u, 7u, 4u));
        ARU_EXPECT(!layer.setTile(32u, 0u, 4u));
        ARU_EXPECT_EQ(layer.tileAt(5, 7), uint32_t{4u});

        const auto center = layer.cellToWorldCenter(5u, 7u);
        const auto round  = layer.worldToCell(center);
        ARU_EXPECT(round.has_value() && round->x == 5 && round->y == 7);
        ARU_EXPECT(!layer.worldToCell({-1000.0f, 0.0f}).has_value());

        // Headless frustum culling bounds tests.
        auto cam          = render2d::Camera2D{.position = {0.0f, 0.0f}, .rotation_radians = 0.0f, .zoom = 1.0f, .viewport_size = {1280.0f, 960.0f}};
        const auto full_b = render2d::computeTilemapVisibleBounds(layer, cam);
        ARU_EXPECT(!full_b.empty && full_b.min_x == 0u && full_b.max_x == 31u && full_b.min_y == 0u && full_b.max_y == 23u);

        cam.zoom            = 4.0f;
        const auto zoomed_b = render2d::computeTilemapVisibleBounds(layer, cam);
        ARU_EXPECT(!zoomed_b.empty);
        const auto zoomed_count = (zoomed_b.max_x - zoomed_b.min_x + 1u) * (zoomed_b.max_y - zoomed_b.min_y + 1u);
        ARU_EXPECT(zoomed_count > 0u && zoomed_count < (32u * 24u));

        cam.position     = {5000.0f, 5000.0f};
        const auto off_b = render2d::computeTilemapVisibleBounds(layer, cam);
        ARU_EXPECT(off_b.empty);

        cam.position         = {0.0f, 0.0f};
        cam.zoom             = 3.0f;
        cam.rotation_radians = 0.78539816f;
        const auto rot_b     = render2d::computeTilemapVisibleBounds(layer, cam);
        ARU_EXPECT(!rot_b.empty);
        const auto corner_corners = std::array<math::Vec2, 4>{{
            cam.screenToWorld({0.0f, 0.0f}),
            cam.screenToWorld({cam.viewport_size.x, 0.0f}),
            cam.screenToWorld({cam.viewport_size.x, cam.viewport_size.y}),
            cam.screenToWorld({0.0f, cam.viewport_size.y})
        }};
        for (const auto& c : corner_corners) {
            const auto cell = layer.worldToCell(c);
            ARU_EXPECT(cell.has_value());
            if (cell.has_value()) {
                ARU_EXPECT(static_cast<uint32_t>(cell->x) >= rot_b.min_x && static_cast<uint32_t>(cell->x) <= rot_b.max_x);
                ARU_EXPECT(static_cast<uint32_t>(cell->y) >= rot_b.min_y && static_cast<uint32_t>(cell->y) <= rot_b.max_y);
            }
        }

        // GPU 1-draw-call batch test: 2 tilemap layers + 4 animated sprites.
        const auto sprite_spirv = loadShaderSpirv("sprite2d.spv");
        ARU_EXPECT(!sprite_spirv.empty());
        if (sprite_spirv.empty()) {
            return;
        }

        auto ctx_res = win::createContext();
        ARU_EXPECT(ctx_res.has_value());
        if (!ctx_res.has_value()) {
            return;
        }
        auto ctx_owner = std::move(*ctx_res);
        auto inst_res  = gfx::createInstance(gfx::InstanceDesc{
            .application_name          = "Arunimesta Tilemap Test",
            .validation                = gfx::ValidationMode::Enabled,
            .require_validation        = false,
            .enable_surface_extensions = true
        });
        ARU_EXPECT(inst_res.has_value());
        if (!inst_res.has_value()) {
            return;
        }
        auto  inst_owner = std::move(*inst_res);
        auto& inst       = *inst_owner;
        auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
        ARU_EXPECT(adp_res.has_value());
        if (!adp_res.has_value()) {
            return;
        }
        auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
        ARU_EXPECT(dev_res.has_value());
        if (!dev_res.has_value()) {
            return;
        }
        auto  dev_owner = std::move(*dev_res);
        auto& device    = *dev_owner;
        auto  gfx_q_res = device.graphicsQueue();
        ARU_EXPECT(gfx_q_res.has_value());
        if (!gfx_q_res.has_value()) {
            return;
        }
        const auto& gfx_q = gfx_q_res.value().get();

        auto sampler_res = device.createSampler(gfx::SamplerDesc{.min_filter = gfx::FilterMode::Nearest, .mag_filter = gfx::FilterMode::Nearest});
        auto color_res   = device.createImage(gfx::ImageDesc{
            .extent = {256u, 256u},
            .format = gfx::Format::R8G8B8A8Unorm,
            .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment}
        });
        auto pool_res    = device.createCommandPool();
        auto sem_res     = device.createTimelineSemaphore(0u);
        auto batch_res   = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
            .color_format            = gfx::Format::R8G8B8A8Unorm,
            .shader_spirv_words      = std::span{sprite_spirv},
            .max_frames_in_flight    = 1u,
            .initial_sprite_capacity = 256u
        });
        ARU_EXPECT(sampler_res.has_value() && color_res.has_value() && pool_res.has_value() && sem_res.has_value() && batch_res.has_value());
        if (!sampler_res.has_value() || !color_res.has_value() || !pool_res.has_value() || !sem_res.has_value() || !batch_res.has_value()) {
            return;
        }

        auto tex_res = render2d::createTexture2D(device, *sampler_res, render2d::makeCheckerboardImage(64u, 32u, 8u));
        ARU_EXPECT(tex_res.has_value());
        auto  tex         = *tex_res;
        auto  pool_owner  = std::move(*pool_res);
        auto  sem_owner   = std::move(*sem_res);
        auto  batch_owner = std::move(*batch_res);
        auto& batch       = *batch_owner;

        layer.bindless_texture_index = tex.bindless_index;
        auto decor                   = render2d::TilemapLayer{
            .width                  = 32u,
            .height                 = 24u,
            .tile_size              = {32.0f, 32.0f},
            .origin                 = {-512.0f, -384.0f},
            .atlas                  = layer.atlas,
            .bindless_texture_index = tex.bindless_index,
            .sort_layer             = 1.0f
        };
        decor.resize(32u, 24u, render2d::empty_tile_id);
        decor.setTile(15u, 11u, 2u);
        decor.setTile(16u, 11u, 3u);
        decor.setTile(15u, 12u, 5u);
        decor.setTile(16u, 12u, 6u);

        auto render_cam = render2d::Camera2D{.position = {0.0f, 0.0f}, .rotation_radians = 0.0f, .zoom = 2.0f, .viewport_size = {256.0f, 256.0f}};
        auto cmd_res    = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(cmd.transitionImage(*color_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
            ARU_EXPECT(cmd.beginRendering(*color_res, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}}).has_value());

            batch.begin(render_cam);
            const auto ground_cnt = render2d::submitTilemapToBatch(batch, layer, render_cam, true);
            const auto decor_cnt  = render2d::submitTilemapToBatch(batch, decor, render_cam, true);
            ARU_EXPECT(ground_cnt > 0u && ground_cnt < (32u * 24u));
            ARU_EXPECT(decor_cnt == 4u);

            auto sp_anim = render2d::SpriteAnimator{};
            sp_anim.play(render2d::SpriteAnimClip{.start_frame = 0u, .frame_count = 4u, .fps = 12.0f, .playback = render2d::SpriteAnimPlayback::Loop}, true);
            for (auto i = uint32_t{0u}; i < 4u; ++i) {
                static_cast<void>(sp_anim.update(0.10f));
                const auto uv = sp_anim.currentUv(layer.atlas);
                batch.drawSprite(render2d::SpriteDesc{
                    .position               = {static_cast<float>(i) * 16.0f, 0.0f},
                    .size                   = {24.0f, 24.0f},
                    .uv_min                 = uv.uv_min,
                    .uv_max                 = uv.uv_max,
                    .bindless_texture_index = tex.bindless_index,
                    .sort_layer             = 2.0f
                });
            }
            batch.end();

            const auto expected_sprites = ground_cnt + decor_cnt + 4u;
            ARU_EXPECT_EQ(batch.spriteCount(), expected_sprites);
            const auto draws = batch.flush(device, cmd, 0u, {256u, 256u});
            cmd.endRendering();
            ARU_EXPECT(draws.has_value() && draws.value() == 1u);
            ARU_EXPECT_EQ(batch.lastDrawCallCount(), uint32_t{1u});
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }

        ARU_EXPECT(device.waitIdle().has_value());
        render2d::destroyTexture2D(device, tex);
        batch.destroy(device);
        sem_owner.reset();
        pool_owner.reset();
        static_cast<void>(device.destroyImage(*color_res));
        static_cast<void>(device.destroySampler(*sampler_res));

        ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
        ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
        ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
    }

ARU_TEST("renderer.ParticleSystem simulation, PRNG determinism, and swap-and-pop") {
    auto sys_a = renderer::ParticleSystem{10u, 12345u};
    auto sys_b = renderer::ParticleSystem{10u, 12345u};

    const auto desc = renderer::ParticleEmitterDesc{
        .position     = {0.0f, 1.0f, 0.0f},
        .velocity_min = {1.0f, 2.0f, -1.0f},
        .velocity_max = {1.0f, 2.0f, -1.0f},
        .gravity      = {0.0f, -4.0f, 0.0f},
        .drag         = 0.5f,
        .lifetime_min = 0.5f,
        .lifetime_max = 0.5f,
        .emit_rate    = 20.0f,
        .shape        = renderer::ParticleShape::Spark,
        .additive     = true
    };

    // Capacity cap + PRNG determinism.
    ARU_EXPECT_EQ(sys_a.emitBurst(desc, 15u), uint32_t{10u});
    ARU_EXPECT_EQ(sys_a.activeCount(), size_t{10u});
    ARU_EXPECT_EQ(sys_b.emitBurst(desc, 15u), uint32_t{10u});
    ARU_EXPECT(approxEq(sys_a.activeParticles()[0].position.x, sys_b.activeParticles()[0].position.x));

    // Guard non-positive / NaN dt.
    sys_a.update(0.0f);
    sys_a.update(-1.0f);
    sys_a.update(std::numeric_limits<float>::quiet_NaN());
    ARU_EXPECT_EQ(sys_a.activeCount(), size_t{10u});

    // Gravity/drag integration + expiration via swap-and-pop.
    const auto y0 = sys_a.activeParticles()[0].position.y;
    sys_a.update(0.25f);
    ARU_EXPECT_EQ(sys_a.activeCount(), size_t{10u});
    ARU_EXPECT(sys_a.activeParticles()[0].position.y > y0);
    sys_a.update(0.30f);
    ARU_EXPECT_EQ(sys_a.activeCount(), size_t{0u});

    // emitStream rate accumulation.
    sys_a.clear();
    ARU_EXPECT_EQ(sys_a.emitStream(desc, 0.12f), uint32_t{2u});
    ARU_EXPECT_EQ(sys_a.emitStream(desc, 0.04f), uint32_t{1u});
    ARU_EXPECT_EQ(sys_a.activeCount(), size_t{3u});
}

ARU_TEST("renderer.ParticleRenderer 3D and 2D instanced billboard draw calls") {
    const auto particle_spirv = loadShaderSpirv("particle.spv");
    ARU_EXPECT(!particle_spirv.empty());
    if (particle_spirv.empty()) {
        return;
    }

    auto ctx_res = win::createContext();
    ARU_EXPECT(ctx_res.has_value());
    if (!ctx_res.has_value()) {
        return;
    }
    auto ctx_owner = std::move(*ctx_res);
    auto inst_res  = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "Arunimesta Particle Test",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;
    auto  gfx_q_res = device.graphicsQueue();
    ARU_EXPECT(gfx_q_res.has_value());
    if (!gfx_q_res.has_value()) {
        return;
    }
    const auto& gfx_q = gfx_q_res.value().get();

    auto color_res = device.createImage(gfx::ImageDesc{
        .extent = {256u, 256u},
        .format = gfx::Format::R8G8B8A8Unorm,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment}
    });
    auto depth_res = device.createImage(gfx::ImageDesc{
        .extent = {256u, 256u},
        .format = gfx::Format::D32Sfloat,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
    });
    auto pool_res = device.createCommandPool();
    auto sem_res  = device.createTimelineSemaphore(0u);
    auto r3d_res  = renderer::createParticleRenderer(device, renderer::ParticleRendererDesc{
        .color_format              = gfx::Format::R8G8B8A8Unorm,
        .depth_format              = gfx::Format::D32Sfloat,
        .shader_spirv_words        = std::span{particle_spirv},
        .max_frames_in_flight      = 1u,
        .initial_particle_capacity = 64u
    });
    auto r2d_res = renderer::createParticleRenderer(device, renderer::ParticleRendererDesc{
        .color_format              = gfx::Format::R8G8B8A8Unorm,
        .depth_format              = gfx::Format::Unknown,
        .shader_spirv_words        = std::span{particle_spirv},
        .max_frames_in_flight      = 1u,
        .initial_particle_capacity = 64u
    });
    ARU_EXPECT(color_res.has_value() && depth_res.has_value() && pool_res.has_value() && sem_res.has_value() && r3d_res.has_value() && r2d_res.has_value());
    if (!color_res.has_value() || !depth_res.has_value() || !pool_res.has_value() || !sem_res.has_value() || !r3d_res.has_value() || !r2d_res.has_value()) {
        return;
    }

    auto  pool_owner = std::move(*pool_res);
    auto  sem_owner  = std::move(*sem_res);
    auto  r3d_owner  = std::move(*r3d_res);
    auto  r2d_owner  = std::move(*r2d_res);
    auto& r3d        = *r3d_owner;
    auto& r2d        = *r2d_owner;

    auto mixed_sys = renderer::ParticleSystem{128u};
    static_cast<void>(mixed_sys.emitBurst(renderer::ParticleEmitterDesc{.shape = renderer::ParticleShape::SoftCircle, .additive = false}, 12u));
    static_cast<void>(mixed_sys.emitBurst(renderer::ParticleEmitterDesc{.shape = renderer::ParticleShape::Spark, .additive = true}, 16u));

    auto alpha_sys = renderer::ParticleSystem{64u};
    static_cast<void>(alpha_sys.emitBurst(renderer::ParticleEmitterDesc{.shape = renderer::ParticleShape::Quad, .additive = false}, 10u));

    auto cmd_res = pool_owner->allocateCommandBuffer();
    ARU_EXPECT(cmd_res.has_value());
    if (cmd_res.has_value()) {
        auto  cmd_owner = std::move(*cmd_res);
        auto& cmd       = *cmd_owner;
        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(*color_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(cmd.transitionImage(*depth_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());

        // 3D mixed alpha + additive -> 2 draw calls.
        auto cam3d = render3d::Camera3D{};
        ARU_EXPECT(cmd.beginRendering(
            *color_res,
            gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}},
            *depth_res,
            gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
        ).has_value());
        const auto d_mixed = r3d.flush3D(device, cmd, 0u, {256u, 256u}, cam3d, mixed_sys);
        ARU_EXPECT(d_mixed.has_value() && d_mixed.value() == 2u);
        ARU_EXPECT_EQ(r3d.lastRenderedParticleCount(), uint32_t{28u});
        cmd.endRendering();

        // 2D alpha-only -> 1 draw call.
        auto cam2d = render2d::Camera2D{};
        ARU_EXPECT(cmd.beginRendering(*color_res, gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Load, .store_op = gfx::StoreOp::Store}).has_value());
        const auto d_alpha = r2d.flush2D(device, cmd, 0u, {256u, 256u}, cam2d, alpha_sys);
        ARU_EXPECT(d_alpha.has_value() && d_alpha.value() == 1u);
        ARU_EXPECT_EQ(r2d.lastRenderedParticleCount(), uint32_t{10u});
        cmd.endRendering();

        ARU_EXPECT(cmd.end().has_value());
        const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
        const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
            gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
        ARU_EXPECT(sem_owner->wait(1u).has_value());
        cmd_owner.reset();
    }

    ARU_EXPECT(device.waitIdle().has_value());
    r2d.destroy(device);
    r3d.destroy(device);
    sem_owner.reset();
    pool_owner.reset();
    static_cast<void>(device.destroyImage(*depth_res));
    static_cast<void>(device.destroyImage(*color_res));

    ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

ARU_TEST("renderer.Animation skeleton pose, LBS skinning, and skinned GLB round-trip") {
    // AnimationPlayer: Loop, Once, speed, and invalid dt guards.
    auto player = render3d::AnimationPlayer{};
    player.play(0u, true, true);
    ARU_EXPECT(approxEq(player.update(0.0f, 2.0f), 0.0f));
    ARU_EXPECT(approxEq(player.update(-1.0f, 2.0f), 0.0f));
    ARU_EXPECT(approxEq(player.update(std::numeric_limits<float>::quiet_NaN(), 2.0f), 0.0f));
    ARU_EXPECT(approxEq(player.update(0.5f, 2.0f), 0.5f));
    ARU_EXPECT(approxEq(player.update(2.0f, 2.0f), 0.5f));
    ARU_EXPECT(!player.finished);

    player.play(1u, false, true);
    player.speed = 2.0f;
    ARU_EXPECT(approxEq(player.update(0.5f, 2.0f), 1.0f));
    ARU_EXPECT(!player.finished);
    ARU_EXPECT(approxEq(player.update(1.0f, 2.0f), 2.0f));
    ARU_EXPECT(player.finished && !player.playing);

    // Skeleton with intentionally out-of-order parent joint (child index 0 -> parent index 1).
    auto skel = render3d::SkeletonData{.name = "TwoBone"};
    skel.joints.push_back(render3d::JointInfo{
        .name                = "Tip",
        .parent_index        = 1,
        .rest_translation    = {0.0f, 2.0f, 0.0f},
        .inverse_bind_matrix = math::Mat4::translate({0.0f, -2.0f, 0.0f})
    });
    skel.joints.push_back(render3d::JointInfo{
        .name                = "Root",
        .parent_index        = -1,
        .rest_translation    = {0.0f, 0.0f, 0.0f},
        .inverse_bind_matrix = math::Mat4::identity()
    });

    auto clip = render3d::AnimationClip{.name = "Bend", .skeleton_index = 0u, .duration = 1.0f};
    clip.channels.push_back(render3d::AnimChannel{
        .target_joint_index = 1u,
        .path               = render3d::AnimTargetPath::Rotation,
        .interpolation      = render3d::AnimInterpolation::Linear,
        .times              = {0.0f, 1.0f},
        .values             = {
            {0.0f, 0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, std::sin(math::pi * 0.25f), std::cos(math::pi * 0.25f)}
        }
    });
    clip.channels.push_back(render3d::AnimChannel{
        .target_joint_index = 0u,
        .path               = render3d::AnimTargetPath::Translation,
        .interpolation      = render3d::AnimInterpolation::Step,
        .times              = {0.0f, 0.5f},
        .values             = {
            {0.0f, 2.0f, 0.0f, 0.0f},
            {0.0f, 3.0f, 0.0f, 0.0f}
        }
    });

    auto globals = std::vector<math::Mat4>{};
    auto skins   = std::vector<math::Mat4>{};

    // Rest pose at t=0 -> identity skin matrices.
    render3d::evaluateSkeletonPose(skel, &clip, 0.0f, globals, skins);
    ARU_EXPECT_EQ(skins.size(), static_cast<size_t>(2u));
    const auto rest_tip = skins[0] * math::Vec4{0.0f, 2.0f, 0.0f, 1.0f};
    ARU_EXPECT(approxEq(rest_tip.x, 0.0f, 1e-3f) && approxEq(rest_tip.y, 2.0f, 1e-3f));

    // At t=1 -> Root rotated +90 deg Z and Tip translated to y=3 -> tip at (-3, 0, 0).
    render3d::evaluateSkeletonPose(skel, &clip, 1.0f, globals, skins);
    const auto moved_tip = skins[0] * math::Vec4{0.0f, 2.0f, 0.0f, 1.0f};
    ARU_EXPECT(approxEq(moved_tip.x, -3.0f, 1e-3f) && approxEq(moved_tip.y, 0.0f, 1e-3f));

    // LBS skinning preserves UV & color while deforming position & normal.
    auto rest_mesh = render3d::MeshData{};
    rest_mesh.vertices.push_back(render3d::Vertex3D{
        .pos_u    = {0.0f, 2.0f, 0.0f, 0.25f},
        .normal_v = {1.0f, 0.0f, 0.0f, 0.75f},
        .color    = {0.2f, 0.6f, 0.9f, 1.0f}
    });
    rest_mesh.indices = {0u, 0u, 0u};
    const auto weights = std::array<render3d::SkinVertexWeights, 1>{
        render3d::SkinVertexWeights{.joints = {0u, 1u, 0u, 0u}, .weights = {1.0f, 0.0f, 0.0f, 0.0f}}
    };
    auto out_mesh = render3d::MeshData{};
    render3d::applySkinningToMesh(rest_mesh, weights, skins, out_mesh);
    ARU_EXPECT(approxEq(out_mesh.vertices[0].pos_u.x, -3.0f, 1e-3f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].pos_u.y, 0.0f, 1e-3f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].pos_u.w, 0.25f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].normal_v.x, 0.0f, 1e-3f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].normal_v.y, 1.0f, 1e-3f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].normal_v.w, 0.75f));
    ARU_EXPECT(approxEq(out_mesh.vertices[0].color.z, 0.9f));

    // Minimal 2-bone skinned GLB round-trip through loadGlbMemory.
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

    auto bin = std::vector<std::byte>{};
    // 0: POSITION (3 verts)
    const auto pos_off = bin.size();
    append_f32(bin, 0.0f); append_f32(bin, 0.0f); append_f32(bin, 0.0f);
    append_f32(bin, 1.0f); append_f32(bin, 0.0f); append_f32(bin, 0.0f);
    append_f32(bin, 0.0f); append_f32(bin, 2.0f); append_f32(bin, 0.0f);
    // 1: JOINTS_0 (VEC4 U16)
    const auto j_off = bin.size();
    for (auto i = 0; i < 3; ++i) {
        append_u16(bin, static_cast<uint16_t>(i == 2 ? 1u : 0u));
        append_u16(bin, 0u); append_u16(bin, 0u); append_u16(bin, 0u);
    }
    // 2: WEIGHTS_0 (VEC4 FLOAT)
    const auto w_off = bin.size();
    for (auto i = 0; i < 3; ++i) {
        append_f32(bin, 1.0f); append_f32(bin, 0.0f); append_f32(bin, 0.0f); append_f32(bin, 0.0f);
    }
    // 3: indices (U16)
    const auto i_off = bin.size();
    append_u16(bin, 0u); append_u16(bin, 1u); append_u16(bin, 2u);
    while ((bin.size() % 4u) != 0u) {
        bin.push_back(std::byte{0u});
    }
    // 4: inverseBindMatrices (2 * MAT4)
    const auto ibm_off = bin.size();
    const auto push_m4 = [&](const math::Mat4& m) {
        for (auto c = size_t{0u}; c < 4u; ++c) {
            append_f32(bin, m[c].x); append_f32(bin, m[c].y); append_f32(bin, m[c].z); append_f32(bin, m[c].w);
        }
    };
    push_m4(math::Mat4::identity());
    push_m4(math::Mat4::translate({0.0f, -1.0f, 0.0f}));
    // 5: animation times (2 * FLOAT)
    const auto at_off = bin.size();
    append_f32(bin, 0.0f); append_f32(bin, 1.0f);
    // 6: animation rotations (2 * VEC4)
    const auto ar_off = bin.size();
    append_f32(bin, 0.0f); append_f32(bin, 0.0f); append_f32(bin, 0.0f); append_f32(bin, 1.0f);
    append_f32(bin, 0.0f); append_f32(bin, 0.0f); append_f32(bin, 0.5f); append_f32(bin, 0.8660254f);

    auto json = std::string{
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],)"
        R"("nodes":[{"mesh":0,"skin":0},{"children":[2]},{"translation":[0.0,1.0,0.0]}],)"
        R"("skins":[{"name":"TestSkel","joints":[1,2],"inverseBindMatrices":4}],)"
        R"("animations":[{"name":"Wave","samplers":[{"input":5,"output":6,"interpolation":"LINEAR"}],"channels":[{"sampler":0,"target":{"node":2,"path":"rotation"}}]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2},"indices":3}]}],)"
        R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + R"(}],)"
        R"("bufferViews":[)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(pos_off) + R"(,"byteLength":36},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(j_off) + R"(,"byteLength":24},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(w_off) + R"(,"byteLength":48},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(i_off) + R"(,"byteLength":6},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(ibm_off) + R"(,"byteLength":128},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(at_off) + R"(,"byteLength":8},)"
        R"({"buffer":0,"byteOffset":)" + std::to_string(ar_off) + R"(,"byteLength":32}],)"
        R"("accessors":[)"
        R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},)"
        R"({"bufferView":1,"componentType":5123,"count":3,"type":"VEC4"},)"
        R"({"bufferView":2,"componentType":5126,"count":3,"type":"VEC4"},)"
        R"({"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"},)"
        R"({"bufferView":4,"componentType":5126,"count":2,"type":"MAT4"},)"
        R"({"bufferView":5,"componentType":5126,"count":2,"type":"SCALAR"},)"
        R"({"bufferView":6,"componentType":5126,"count":2,"type":"VEC4"}]})"
    };
    while ((json.size() % 4u) != 0u) {
        json.push_back(' ');
    }
    auto glb = std::vector<std::byte>{};
    append_le32(glb, 0x46546C67u);
    append_le32(glb, 2u);
    append_le32(glb, static_cast<uint32_t>(12u + 8u + json.size() + 8u + bin.size()));
    append_le32(glb, static_cast<uint32_t>(json.size()));
    append_le32(glb, 0x4E4F534Au);
    for (const auto ch : json) {
        glb.push_back(static_cast<std::byte>(ch));
    }
    append_le32(glb, static_cast<uint32_t>(bin.size()));
    append_le32(glb, 0x004E4942u);
    glb.insert(glb.end(), bin.begin(), bin.end());

    const auto loaded = render3d::loadGlbMemory(glb);
    ARU_EXPECT(loaded.has_value());
    if (loaded.has_value()) {
        ARU_EXPECT_EQ(loaded->skeletons.size(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(loaded->skeletons[0].jointCount(), uint32_t{2u});
        ARU_EXPECT_EQ(loaded->skeletons[0].joints[1].parent_index, 0);
        ARU_EXPECT_EQ(loaded->animations.size(), static_cast<size_t>(1u));
        ARU_EXPECT(approxEq(loaded->animations[0].duration, 1.0f));
        ARU_EXPECT_EQ(loaded->primitives.size(), static_cast<size_t>(1u));
        ARU_EXPECT_EQ(loaded->primitives[0].skin_index, uint32_t{0u});
        ARU_EXPECT_EQ(loaded->primitives[0].skin_weights.size(), static_cast<size_t>(3u));
        ARU_EXPECT_EQ(loaded->primitives[0].skin_weights[2].joints[0], uint16_t{1u});
    }
}

ARU_TEST("renderer.Dynamic mesh upload and vertex update GPU draw") {
    const auto mesh_spirv  = loadShaderSpirv("mesh3d.spv");
    const auto grid_spirv  = loadShaderSpirv("grid3d.spv");
    const auto gizmo_spirv = loadShaderSpirv("gizmo3d.spv");
    ARU_EXPECT(!mesh_spirv.empty() && !grid_spirv.empty() && !gizmo_spirv.empty());
    if (mesh_spirv.empty() || grid_spirv.empty() || gizmo_spirv.empty()) {
        return;
    }

    auto inst_res = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "ArunimestaDynamicMeshTest",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;
    auto  gfx_q_res = device.graphicsQueue();
    ARU_EXPECT(gfx_q_res.has_value());
    if (!gfx_q_res.has_value()) {
        return;
    }
    const auto& gfx_q = gfx_q_res.value().get();

    auto color_res = device.createImage(gfx::ImageDesc{
        .extent = {128u, 128u},
        .format = gfx::Format::R8G8B8A8Unorm,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment}
    });
    auto depth_res = device.createImage(gfx::ImageDesc{
        .extent = {128u, 128u},
        .format = gfx::Format::D32Sfloat,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
    });
    auto pool_res = device.createCommandPool();
    auto sem_res  = device.createTimelineSemaphore(0u);
    auto r3d_res  = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
        .color_format          = gfx::Format::R8G8B8A8Unorm,
        .depth_format          = gfx::Format::D32Sfloat,
        .mesh_spirv_words      = std::span{mesh_spirv},
        .grid_spirv_words      = std::span{grid_spirv},
        .gizmo_spirv_words     = std::span{gizmo_spirv},
        .max_frames_in_flight  = 1u,
        .initial_draw_capacity = 4u
    });
    ARU_EXPECT(color_res.has_value() && depth_res.has_value() && pool_res.has_value() && sem_res.has_value() && r3d_res.has_value());
    if (!color_res.has_value() || !depth_res.has_value() || !pool_res.has_value() || !sem_res.has_value() || !r3d_res.has_value()) {
        return;
    }

    auto  pool_owner = std::move(*pool_res);
    auto  sem_owner  = std::move(*sem_res);
    auto  r3d_owner  = std::move(*r3d_res);
    auto& r3d        = *r3d_owner;

    auto mesh_data = render3d::makePyramidMesh(1.0f, 1.5f);
    auto dyn_res   = render3d::uploadDynamicMesh(device, mesh_data);
    ARU_EXPECT(dyn_res.has_value() && dyn_res->isValid());
    if (dyn_res.has_value()) {
        auto dyn_mesh = *dyn_res;
        // Mismatched count must fail cleanly.
        const auto bad_upd = render3d::updateDynamicMeshVertices(device, dyn_mesh, std::span{mesh_data.vertices}.subspan(0u, 1u));
        ARU_EXPECT(!bad_upd.has_value());

        for (auto& v : mesh_data.vertices) {
            v.pos_u.x += 0.25f;
        }
        ARU_EXPECT(render3d::updateDynamicMeshVertices(device, dyn_mesh, mesh_data.vertices).has_value());

        auto cmd_res = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            r3d.begin(render3d::Camera3D{});
            r3d.drawMesh(dyn_mesh, render3d::MeshDrawDesc{});
            r3d.end();
            ARU_EXPECT(r3d.uploadFrameData(device, 0u).has_value());
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(cmd.transitionImage(*color_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
            ARU_EXPECT(cmd.transitionImage(*depth_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
            ARU_EXPECT(cmd.beginRendering(
                *color_res,
                gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}},
                *depth_res,
                gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
            ).has_value());
            const auto draws = r3d.flushMeshes(device, cmd, 0u, {128u, 128u}, false);
            ARU_EXPECT(draws.has_value() && draws.value() == 1u);
            cmd.endRendering();
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }
        render3d::destroyMesh(device, dyn_mesh);
    }

    ARU_EXPECT(device.waitIdle().has_value());
    r3d.destroy(device);
    sem_owner.reset();
    pool_owner.reset();
    static_cast<void>(device.destroyImage(*depth_res));
    static_cast<void>(device.destroyImage(*color_res));

    ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

ARU_TEST("renderer.PostProcessor HDR offscreen, Bloom, ACES, FXAA, and resize") {
    const auto mesh_spirv   = loadShaderSpirv("mesh3d.spv");
    const auto grid_spirv   = loadShaderSpirv("grid3d.spv");
    const auto gizmo_spirv  = loadShaderSpirv("gizmo3d.spv");
    const auto postfx_spirv = loadShaderSpirv("postfx.spv");
    ARU_EXPECT(!mesh_spirv.empty() && !grid_spirv.empty() && !gizmo_spirv.empty() && !postfx_spirv.empty());
    if (mesh_spirv.empty() || grid_spirv.empty() || gizmo_spirv.empty() || postfx_spirv.empty()) {
        return;
    }

    ARU_EXPECT_EQ(renderer::renderPassKindName(renderer::RenderPassKind::PostProcess), std::string_view{"PostProcess"});

    auto inst_res = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "ArunimestaPostFxTest",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;
    auto  gfx_q_res = device.graphicsQueue();
    ARU_EXPECT(gfx_q_res.has_value());
    if (!gfx_q_res.has_value()) {
        return;
    }
    const auto& gfx_q = gfx_q_res.value().get();

    auto post_res = renderer::createPostProcessor(device, renderer::PostProcessorDesc{
        .output_format      = gfx::Format::R8G8B8A8Unorm,
        .extent             = {128u, 128u},
        .shader_spirv_words = std::span{postfx_spirv}
    });
    auto r3d_res = render3d::createRenderer3D(device, render3d::Renderer3DDesc{
        .color_format          = gfx::Format::R16G16B16A16Sfloat,
        .depth_format          = gfx::Format::D32Sfloat,
        .mesh_spirv_words      = std::span{mesh_spirv},
        .grid_spirv_words      = std::span{grid_spirv},
        .gizmo_spirv_words     = std::span{gizmo_spirv},
        .max_frames_in_flight  = 1u,
        .initial_draw_capacity = 4u
    });
    auto depth_res = device.createImage(gfx::ImageDesc{
        .extent = {128u, 128u},
        .format = gfx::Format::D32Sfloat,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
    });
    auto dst_res = device.createImage(gfx::ImageDesc{
        .extent = {128u, 128u},
        .format = gfx::Format::R8G8B8A8Unorm,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
    });
    auto pool_res = device.createCommandPool();
    auto sem_res  = device.createTimelineSemaphore(0u);
    auto pyr_res  = render3d::uploadMesh(device, render3d::makePyramidMesh(1.0f, 1.5f));
    ARU_EXPECT(post_res.has_value() && r3d_res.has_value() && depth_res.has_value() && dst_res.has_value() && pool_res.has_value() && sem_res.has_value() && pyr_res.has_value());
    if (!post_res.has_value() || !r3d_res.has_value() || !depth_res.has_value() || !dst_res.has_value() || !pool_res.has_value() || !sem_res.has_value() || !pyr_res.has_value()) {
        return;
    }

    auto  post_owner = std::move(*post_res);
    auto  r3d_owner  = std::move(*r3d_res);
    auto  pool_owner = std::move(*pool_res);
    auto  sem_owner  = std::move(*sem_res);
    auto& post       = *post_owner;
    auto& r3d        = *r3d_owner;
    auto  pyr_mesh   = *pyr_res;

    ARU_EXPECT_EQ(post.hdrFormat(), gfx::Format::R16G16B16A16Sfloat);
    ARU_EXPECT_EQ(post.outputFormat(), gfx::Format::R8G8B8A8Unorm);

    // Frame 1: Full HDR -> Bloom (Extract + BlurH + BlurV) -> ACES + FXAA (4 draws).
    auto cmd_res = pool_owner->allocateCommandBuffer();
    ARU_EXPECT(cmd_res.has_value());
    if (cmd_res.has_value()) {
        auto  cmd_owner = std::move(*cmd_res);
        auto& cmd       = *cmd_owner;
        r3d.begin(render3d::Camera3D{});
        r3d.drawMesh(pyr_mesh, render3d::MeshDrawDesc{.base_color = {2.5f, 1.8f, 0.9f, 1.0f}});
        r3d.end();
        ARU_EXPECT(r3d.uploadFrameData(device, 0u).has_value());

        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(*depth_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
        ARU_EXPECT(cmd.transitionImage(*dst_res, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(post.beginHdrScenePass(
            cmd,
            *depth_res,
            gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.02f, 0.03f, 0.05f, 1.0f}},
            gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
        ).has_value());
        ARU_EXPECT(r3d.flushMeshes(device, cmd, 0u, {128u, 128u}, false).has_value());
        cmd.endRendering();
        const auto d_full = post.executeToImage(cmd, *dst_res, {128u, 128u}, renderer::PostFxSettings{.enabled = true, .bloom_enabled = true, .fxaa_enabled = true});
        ARU_EXPECT(d_full.has_value() && d_full.value() == 4u);
        ARU_EXPECT_EQ(post.lastDrawCalls(), uint32_t{4u});
        ARU_EXPECT(cmd.end().has_value());

        const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
        const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
            gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
        ARU_EXPECT(sem_owner->wait(1u).has_value());
        cmd_owner.reset();
    }

    // Resize -> 256x128 & run passthrough (enabled=false -> 1 draw).
    ARU_EXPECT(device.waitIdle().has_value());
    static_cast<void>(device.destroyImage(*depth_res));
    static_cast<void>(device.destroyImage(*dst_res));
    ARU_EXPECT(post.resize(device, {256u, 128u}).has_value());
    ARU_EXPECT(post.extent() == (gfx::Extent2D{256u, 128u}));

    auto depth2 = device.createImage(gfx::ImageDesc{
        .extent = {256u, 128u},
        .format = gfx::Format::D32Sfloat,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::DepthStencilAttachment}
    });
    auto dst2 = device.createImage(gfx::ImageDesc{
        .extent = {256u, 128u},
        .format = gfx::Format::R8G8B8A8Unorm,
        .usage  = base::Flags<gfx::ImageUsageFlag>{gfx::ImageUsageFlag::ColorAttachment} | gfx::ImageUsageFlag::Sampled
    });
    auto cmd2_res = pool_owner->allocateCommandBuffer();
    ARU_EXPECT(depth2.has_value() && dst2.has_value() && cmd2_res.has_value());
    if (depth2.has_value() && dst2.has_value() && cmd2_res.has_value()) {
        auto  cmd_owner = std::move(*cmd2_res);
        auto& cmd       = *cmd_owner;
        ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
        ARU_EXPECT(cmd.transitionImage(*depth2, gfx::ImageLayout::Undefined, gfx::ImageLayout::DepthStencilAttachment).has_value());
        ARU_EXPECT(cmd.transitionImage(*dst2, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value());
        ARU_EXPECT(post.beginHdrScenePass(
            cmd,
            *depth2,
            gfx::ColorAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::Store, .clear_color = {0.1f, 0.2f, 0.3f, 1.0f}},
            gfx::DepthAttachmentDesc{.load_op = gfx::LoadOp::Clear, .store_op = gfx::StoreOp::DontCare, .clear_value = {.depth = 1.0f, .stencil = 0u}}
        ).has_value());
        cmd.endRendering();
        const auto d_pass = post.executeToImage(cmd, *dst2, {256u, 128u}, renderer::PostFxSettings{.enabled = false});
        ARU_EXPECT(d_pass.has_value() && d_pass.value() == 1u);
        ARU_EXPECT(cmd.end().has_value());

        const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
        const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
            gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 2u, .stage = gfx::PipelineStageFlag::AllCommands}
        };
        ARU_EXPECT(gfx_q.submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
        ARU_EXPECT(sem_owner->wait(2u).has_value());
        cmd_owner.reset();
    }

    ARU_EXPECT(device.waitIdle().has_value());
    render3d::destroyMesh(device, pyr_mesh);
    post.destroy(device);
    r3d.destroy(device);
    sem_owner.reset();
    pool_owner.reset();
    if (depth2.has_value()) {
        static_cast<void>(device.destroyImage(*depth2));
    }
    if (dst2.has_value()) {
        static_cast<void>(device.destroyImage(*dst2));
    }

    ARU_EXPECT_EQ(device.imageCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.samplerCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.bindlessTextureCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.pipelineCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.shaderCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(device.bufferCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

ARU_TEST("renderer.FrameProfiler CPU/GPU pass timings and RenderGraph sync") {
    auto inst_res = gfx::createInstance(gfx::InstanceDesc{
        .application_name          = "ArunimestaFrameProfilerTest",
        .validation                = gfx::ValidationMode::Enabled,
        .require_validation        = false,
        .enable_surface_extensions = true
    });
    ARU_EXPECT(inst_res.has_value());
    if (!inst_res.has_value()) {
        return;
    }
    auto  inst_owner = std::move(*inst_res);
    auto& inst       = *inst_owner;
    auto  adp_res    = inst.selectBestAdapter(gfx::AdapterPreference::HighPerformance, nullptr);
    ARU_EXPECT(adp_res.has_value());
    if (!adp_res.has_value()) {
        return;
    }
    auto dev_res = inst.createDevice(gfx::DeviceDesc{.adapter_index = adp_res.value().get().info().adapter_index}, nullptr);
    ARU_EXPECT(dev_res.has_value());
    if (!dev_res.has_value()) {
        return;
    }
    auto  dev_owner = std::move(*dev_res);
    auto& device    = *dev_owner;

    auto prof_res = renderer::createFrameProfiler(device, renderer::FrameProfilerDesc{.max_frames_in_flight = 2u, .max_passes_per_frame = 8u});
    ARU_EXPECT(prof_res.has_value());
    if (!prof_res.has_value()) {
        return;
    }
    auto  prof_owner = std::move(*prof_res);
    auto& profiler   = *prof_owner;

    auto gfx_q_res = device.graphicsQueue();
    auto pool_res  = device.createCommandPool();
    auto sem_res   = device.createTimelineSemaphore(0u);
    ARU_EXPECT(gfx_q_res.has_value() && pool_res.has_value() && sem_res.has_value());
    if (gfx_q_res.has_value() && pool_res.has_value() && sem_res.has_value()) {
        auto  pool_owner = std::move(*pool_res);
        auto  sem_owner  = std::move(*sem_res);
        auto  cmd_res    = pool_owner->allocateCommandBuffer();
        ARU_EXPECT(cmd_res.has_value());
        if (cmd_res.has_value()) {
            auto  cmd_owner = std::move(*cmd_res);
            auto& cmd       = *cmd_owner;
            ARU_EXPECT(cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value());
            ARU_EXPECT(profiler.beginFrame(device, cmd, 0u).has_value());
            const auto p0 = profiler.beginPass(cmd, 0u, "Scene3D", renderer::RenderPassKind::Scene3D);
            profiler.endPass(cmd, 0u, p0, 5u);
            const auto p1 = profiler.beginPass(cmd, 0u, "PostFX", renderer::RenderPassKind::PostProcess);
            profiler.endPass(cmd, 0u, p1, 4u);
            profiler.endFrame(0u);
            ARU_EXPECT(cmd.end().has_value());

            const auto cmds = std::array<const gfx::CommandBuffer*, 1>{&cmd};
            const auto sig  = std::array<gfx::TimelineSemaphoreOp, 1>{
                gfx::TimelineSemaphoreOp{.semaphore = sem_owner.get(), .value = 1u, .stage = gfx::PipelineStageFlag::AllCommands}
            };
            ARU_EXPECT(gfx_q_res.value().get().submit(gfx::QueueSubmitDesc{.command_buffers = cmds, .signal_timeline_semaphores = sig}).has_value());
            ARU_EXPECT(sem_owner->wait(1u).has_value());
            cmd_owner.reset();
        }

        const auto resolved = profiler.resolveSlot(device, 0u, true);
        ARU_EXPECT(resolved.has_value());
        const auto& snap = profiler.lastSnapshot();
        ARU_EXPECT_EQ(snap.passes.size(), static_cast<size_t>(2u));
        ARU_EXPECT(snap.total_cpu_ms >= 0.0 && snap.total_gpu_ms >= 0.0);
        ARU_EXPECT_EQ(snap.gpu_timing_valid, device.isTimestampQuerySupported());

        auto graph = renderer::RenderGraph{};
        const auto id0 = graph.addPass(renderer::RenderPassDesc{.name = "Scene3D", .kind = renderer::RenderPassKind::Scene3D});
        const auto id1 = graph.addPass(renderer::RenderPassDesc{.name = "PostFX", .kind = renderer::RenderPassKind::PostProcess});
        profiler.syncToRenderGraph(graph);
        ARU_EXPECT(graph.findPass(id0) != nullptr && graph.findPass(id1) != nullptr);
        ARU_EXPECT(graph.totalCpuTimeMs() >= 0.0 && graph.totalGpuTimeMs() >= 0.0);
    }

    ARU_EXPECT(device.waitIdle().has_value());
    profiler.destroy(device);
    ARU_EXPECT_EQ(device.queryPoolCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(inst.validationErrorCount(), uint64_t{0u});
    ARU_EXPECT_EQ(inst.validationWarningCount(), uint64_t{0u});
}

int main() {
    return aru::test::runAllTests();
}
