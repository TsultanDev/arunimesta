#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

import aru;

namespace {
    inline constexpr auto demo2d_atlas = aru::render2d::SpriteAtlasGrid{
        .columns  = 4u,
        .rows     = 4u,
        .inset_uv = 0.001f
    };

    inline constexpr auto demo2d_coin_clip = aru::render2d::SpriteAnimClip{
        .start_frame = 12u,
        .frame_count = 4u,
        .fps         = 8.0f,
        .playback    = aru::render2d::SpriteAnimPlayback::Loop
    };

    [[nodiscard]] aru::render2d::DecodedImage makeProceduralSpriteSheet2D() {
        constexpr auto cell_size = uint32_t{16u};
        constexpr auto cols      = uint32_t{4u};
        constexpr auto rows      = uint32_t{4u};
        constexpr auto atlas_w   = cell_size * cols;
        constexpr auto atlas_h   = cell_size * rows;

        auto img = aru::render2d::DecodedImage{
            .width        = atlas_w,
            .height       = atlas_h,
            .rgba8_pixels = std::vector<std::byte>(static_cast<size_t>(atlas_w) * static_cast<size_t>(atlas_h) * 4u, std::byte{0u})
        };

        auto set_px = [&](uint32_t cell_idx, uint32_t px, uint32_t py, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) {
            if (px >= cell_size || py >= cell_size) {
                return;
            }
            const auto cx  = (cell_idx % cols) * cell_size + px;
            const auto cy  = (cell_idx / cols) * cell_size + py;
            const auto idx = (static_cast<size_t>(cy) * static_cast<size_t>(atlas_w) + static_cast<size_t>(cx)) * 4u;
            img.rgba8_pixels[idx + 0u] = static_cast<std::byte>(r);
            img.rgba8_pixels[idx + 1u] = static_cast<std::byte>(g);
            img.rgba8_pixels[idx + 2u] = static_cast<std::byte>(b);
            img.rgba8_pixels[idx + 3u] = static_cast<std::byte>(a);
        };

        auto fill_rect = [&](uint32_t cell_idx, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) {
            for (auto y = y0; y < y0 + h; ++y) {
                for (auto x = x0; x < x0 + w; ++x) {
                    set_px(cell_idx, x, y, r, g, b, a);
                }
            }
        };

        // Row 0: Tile 1 (0) Grass, Tile 2 (1) Stone Path, Tile 3 (2) Water, Tile 4 (3) Brick Wall
        for (auto y = uint32_t{0u}; y < cell_size; ++y) {
            for (auto x = uint32_t{0u}; x < cell_size; ++x) {
                const auto hash = (x * 37u + y * 17u) ^ (x * 7u);
                // Grass (cell 0)
                if ((hash % 13u) == 0u) {
                    set_px(0u, x, y, 88u, 178u, 96u);
                }
                else if ((hash % 11u) == 0u) {
                    set_px(0u, x, y, 42u, 118u, 62u);
                }
                else {
                    set_px(0u, x, y, 56u, 142u, 76u);
                }

                // Stone path (cell 1)
                const auto mortar = (y == 0u || y == 8u || x == (((y / 8u) == 0u) ? 0u : 8u) || x == (((y / 8u) == 0u) ? 8u : 0u));
                if (mortar) {
                    set_px(1u, x, y, 108u, 102u, 96u);
                }
                else {
                    const auto tone = static_cast<uint8_t>(158u + (hash % 24u));
                    set_px(1u, x, y, tone, static_cast<uint8_t>(tone - 6u), static_cast<uint8_t>(tone - 14u));
                }

                // Water (cell 2)
                const auto wave = ((y == 3u || y == 11u) && ((x + y) % 8u < 3u)) || ((y == 7u) && ((x + 3u) % 8u < 2u));
                if (wave) {
                    set_px(2u, x, y, 126u, 208u, 245u);
                }
                else {
                    set_px(2u, x, y, 36u, 116u, 186u);
                }

                // Brick wall (cell 3)
                const auto row_h   = y % 4u;
                const auto b_shift = ((y / 4u) & 1u) * 4u;
                const auto b_edge  = (row_h == 0u) || (((x + b_shift) % 8u) == 0u);
                if (b_edge) {
                    set_px(3u, x, y, 76u, 52u, 48u);
                }
                else {
                    const auto shade = static_cast<uint8_t>((row_h == 1u) ? 18u : 0u);
                    set_px(3u, x, y, static_cast<uint8_t>(152u + shade), static_cast<uint8_t>(68u + shade / 2u), static_cast<uint8_t>(56u + shade / 2u));
                }
            }
        }

        // Row 1: Tile 5 (4) Bush, Tile 6 (5) Wooden Crate, Tile 7 (6) Flowers, Tile 8 (7) Crystal Pedestal
        // Bush (cell 4)
        for (auto y = uint32_t{2u}; y < 14u; ++y) {
            for (auto x = uint32_t{1u}; x < 15u; ++x) {
                const auto dx = static_cast<float>(x) - 7.5f;
                const auto dy = static_cast<float>(y) - 8.5f;
                if ((dx * dx) / 36.0f + (dy * dy) / 24.0f <= 1.0f) {
                    if (dy < -1.0f && dx < 1.5f) {
                        set_px(4u, x, y, 78u, 168u, 72u);
                    }
                    else if (dy > 2.5f) {
                        set_px(4u, x, y, 28u, 82u, 42u);
                    }
                    else {
                        set_px(4u, x, y, 42u, 126u, 56u);
                    }
                }
            }
        }

        // Wooden crate (cell 5)
        fill_rect(5u, 1u, 1u, 14u, 14u, 138u, 90u, 46u);
        fill_rect(5u, 2u, 2u, 12u, 12u, 174u, 122u, 64u);
        for (auto i = uint32_t{2u}; i < 14u; ++i) {
            set_px(5u, i, i, 120u, 78u, 38u);
            set_px(5u, 15u - i, i, 120u, 78u, 38u);
        }
        fill_rect(5u, 1u, 1u, 14u, 2u, 102u, 64u, 30u);
        fill_rect(5u, 1u, 13u, 14u, 2u, 102u, 64u, 30u);
        fill_rect(5u, 1u, 1u, 2u, 14u, 102u, 64u, 30u);
        fill_rect(5u, 13u, 1u, 2u, 14u, 102u, 64u, 30u);

        // Flower patch (cell 6)
        constexpr auto flowers = std::array<std::array<uint8_t, 5>, 4>{{
            {4u, 5u, 255u, 214u, 72u},
            {11u, 6u, 248u, 112u, 128u},
            {7u, 11u, 242u, 248u, 255u},
            {12u, 12u, 255u, 192u, 64u}
        }};
        for (const auto& f : flowers) {
            set_px(6u, f[0], static_cast<uint32_t>(f[1] + 2u), 44u, 142u, 66u);
            set_px(6u, f[0], static_cast<uint32_t>(f[1] + 1u), 44u, 142u, 66u);
            set_px(6u, static_cast<uint32_t>(f[0] - 1u), f[1], f[2], f[3], f[4]);
            set_px(6u, static_cast<uint32_t>(f[0] + 1u), f[1], f[2], f[3], f[4]);
            set_px(6u, f[0], static_cast<uint32_t>(f[1] - 1u), f[2], f[3], f[4]);
            set_px(6u, f[0], static_cast<uint32_t>(f[1] + 1u), f[2], f[3], f[4]);
            set_px(6u, f[0], f[1], 255u, 248u, 178u);
        }

        // Crystal pedestal (cell 7)
        fill_rect(7u, 3u, 11u, 10u, 3u, 126u, 134u, 146u);
        fill_rect(7u, 4u, 10u, 8u, 2u, 168u, 178u, 190u);
        for (auto y = uint32_t{2u}; y < 11u; ++y) {
            const auto half_w = (y < 6u) ? (y - 1u) : (11u - y);
            for (auto x = 8u - half_w; x < 8u + half_w; ++x) {
                if (x < 8u && y < 7u) {
                    set_px(7u, x, y, 168u, 246u, 255u);
                }
                else {
                    set_px(7u, x, y, 52u, 196u, 232u);
                }
            }
        }

        // Row 2: Adventurer character (cells 8=idle0, 9=idle1, 10=walk0, 11=walk1)
        auto draw_hero = [&](uint32_t cell_idx, uint32_t bob_y, int32_t stride_x) {
            // Outline/cloak
            fill_rect(cell_idx, 5u, 1u + bob_y, 6u, 5u, 242u, 198u, 160u); // Head
            fill_rect(cell_idx, 4u, 0u + bob_y, 8u, 2u, 86u, 52u, 36u);    // Hair
            set_px(cell_idx, 9u, 3u + bob_y, 28u, 32u, 46u);               // Eye
            fill_rect(cell_idx, 4u, 6u + bob_y, 8u, 5u, 48u, 138u, 224u);  // Tunic
            fill_rect(cell_idx, 3u, 6u + bob_y, 2u, 5u, 198u, 54u, 68u);   // Cape
            fill_rect(cell_idx, 4u, 9u + bob_y, 8u, 1u, 235u, 186u, 72u);  // Belt
            // Arms
            const auto arm_x = static_cast<uint32_t>(std::clamp(11 + stride_x, 9, 13));
            fill_rect(cell_idx, arm_x, 7u + bob_y, 2u, 3u, 242u, 198u, 160u);
            // Boots
            const auto leg_a = static_cast<uint32_t>(std::clamp(5 - stride_x, 2, 8));
            const auto leg_b = static_cast<uint32_t>(std::clamp(9 + stride_x, 6, 12));
            fill_rect(cell_idx, leg_a, 11u + bob_y, 2u, 3u, 72u, 46u, 34u);
            fill_rect(cell_idx, leg_b, 11u + bob_y, 2u, 3u, 52u, 34u, 26u);
        };
        draw_hero(8u, 0u, 0);
        draw_hero(9u, 1u, 0);
        draw_hero(10u, 0u, 2);
        draw_hero(11u, 1u, -2);

        // Row 3: Spinning gold coin (cells 12..15)
        constexpr auto coin_half_widths = std::array<float, 4>{5.5f, 3.6f, 1.5f, 3.6f};
        for (auto phase = uint32_t{0u}; phase < 4u; ++phase) {
            const auto hw = coin_half_widths[phase];
            const auto hh = 5.5f;
            for (auto y = uint32_t{1u}; y < 15u; ++y) {
                for (auto x = uint32_t{1u}; x < 15u; ++x) {
                    const auto dx = (static_cast<float>(x) - 7.5f) / hw;
                    const auto dy = (static_cast<float>(y) - 7.5f) / hh;
                    const auto d2 = dx * dx + dy * dy;
                    if (d2 <= 1.0f) {
                        if (d2 > 0.68f) {
                            set_px(12u + phase, x, y, 212u, 146u, 24u);
                        }
                        else if (dx < -0.15f && dy < -0.15f) {
                            set_px(12u + phase, x, y, 255u, 248u, 168u);
                        }
                        else {
                            set_px(12u + phase, x, y, 252u, 204u, 46u);
                        }
                    }
                }
            }
            if (phase == 0u) {
                fill_rect(12u, 7u, 5u, 2u, 6u, 232u, 166u, 28u);
            }
        }

        return img;
    }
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

    const aru::engine::PakArchive* g_active_pak = nullptr;

    [[nodiscard]] std::string resolveLooseShaderPath(std::string_view fileName) {
#if defined(ARU_SHADERS_DIR)
        const auto configured = std::string{ARU_SHADERS_DIR} + "/" + std::string{fileName};
        if (std::filesystem::exists(configured)) {
            return configured;
        }
#endif
        return std::string{"shaders/"} + std::string{fileName};
    }

    [[nodiscard]] std::vector<uint32_t> loadShaderSpirv(std::string_view fileName) {
        if (g_active_pak != nullptr && g_active_pak->isOpen()) {
            const auto virtual_path = std::string{"shaders/"} + std::string{fileName};
            if (auto pak_res = g_active_pak->readSpirvWords(virtual_path, true); pak_res.has_value()) {
                return std::move(*pak_res);
            }
        }
#if defined(ARU_SHADERS_DIR)
        const std::string configuredPath = std::string{ARU_SHADERS_DIR} + "/" + std::string{fileName};
        std::vector<uint32_t> words = readSpirvFile(configuredPath);
        if (!words.empty()) {
            return words;
        }
#endif
        return readSpirvFile(std::string{"shaders/"} + std::string{fileName});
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
        aru::render2d::Texture2D             icon_texture{};
        std::vector<uint32_t>                sprite_spirv{};
        aru::renderer::ParticleRendererHandle particle_renderer_owner{};
        aru::graphics::Format                particle_color_format{aru::graphics::Format::Unknown};
        std::vector<uint32_t>                particle_spirv{};
        aru::renderer::PostProcessorHandle   post_processor_owner{};
        aru::graphics::Format                postfx_output_format{aru::graphics::Format::Unknown};
        std::vector<uint32_t>                postfx_spirv{};
        aru::renderer::FrameProfilerHandle   frame_profiler_owner{};
        bool                                 use_hdr_postfx{false};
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

        if (g_active_pak != nullptr && g_active_pak->isOpen()) {
            if (auto pak_bytes = g_active_pak->readEntry("assets/icon.png", true); pak_bytes.has_value()) {
                if (auto dec = render2d::decodeImageMemory(*pak_bytes); dec.has_value()) {
                    return render2d::createTexture2D(device, sampler, *dec);
                }
            }
        }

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
        if (resources.post_processor_owner) {
            if (const auto r = resources.post_processor_owner->resize(device, extent); !r.has_value()) {
                base::logError("Sandbox", "Failed to resize PostProcessor ({}x{}): {}", extent.width, extent.height, r.error().format());
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool ensureSceneRendererFormat(
        aru::graphics::Device& device,
        aru::graphics::Format  colorFormat,
        SceneRuntimeResources& resources
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const auto target_3d_format = (resources.use_hdr_postfx && !resources.postfx_spirv.empty())
                                          ? gfx::Format::R16G16B16A16Sfloat
                                          : colorFormat;
        const auto need_3d     = !resources.renderer3d_owner || resources.renderer_color_format != target_3d_format;
        const auto need_2d     = !resources.sprite_batch_owner || resources.sprite_color_format != colorFormat;
        const auto need_part   = !resources.particle_renderer_owner || resources.particle_color_format != target_3d_format;
        const auto need_postfx = resources.use_hdr_postfx && !resources.postfx_spirv.empty() &&
                                 (!resources.post_processor_owner || resources.postfx_output_format != colorFormat);
        if (!need_3d && !need_2d && !need_part && !need_postfx) {
            return true;
        }

        if (resources.renderer3d_owner || resources.sprite_batch_owner || resources.particle_renderer_owner || resources.post_processor_owner) {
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
                .color_format          = target_3d_format,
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
            resources.renderer_color_format = target_3d_format;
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

        if (need_part && !resources.particle_spirv.empty()) {
            if (resources.particle_renderer_owner) {
                resources.particle_renderer_owner->destroy(device);
                resources.particle_renderer_owner.reset();
                resources.particle_color_format = gfx::Format::Unknown;
            }

            auto part_res = aru::renderer::createParticleRenderer(device, aru::renderer::ParticleRendererDesc{
                .color_format              = target_3d_format,
                .depth_format              = gfx::Format::D32Sfloat,
                .shader_spirv_words        = std::span{resources.particle_spirv},
                .max_frames_in_flight      = max_frames_in_flight,
                .initial_particle_capacity = 2048u
            });
            if (!part_res.has_value()) {
                base::logError("Sandbox", "Failed to create runtime ParticleRenderer: {}", part_res.error().format());
                return false;
            }

            resources.particle_renderer_owner = std::move(part_res.value());
            resources.particle_color_format   = target_3d_format;
        }

        if (need_postfx) {
            if (resources.post_processor_owner) {
                resources.post_processor_owner->destroy(device);
                resources.post_processor_owner.reset();
                resources.postfx_output_format = gfx::Format::Unknown;
            }
            const auto post_extent = (resources.depth_extent.width > 0u && resources.depth_extent.height > 0u)
                                         ? resources.depth_extent
                                         : gfx::Extent2D{1280u, 720u};
            auto post_res = aru::renderer::createPostProcessor(device, aru::renderer::PostProcessorDesc{
                .output_format      = colorFormat,
                .extent             = post_extent,
                .shader_spirv_words = std::span{resources.postfx_spirv}
            });
            if (!post_res.has_value()) {
                base::logError("Sandbox", "Failed to create runtime PostProcessor: {}", post_res.error().format());
                return false;
            }
            resources.post_processor_owner = std::move(post_res.value());
            resources.postfx_output_format = colorFormat;
        }

        return true;
    }

    [[nodiscard]] bool initSceneRuntimeResources(
        aru::graphics::Device&  device,
        aru::graphics::Format   colorFormat,
        aru::graphics::Extent2D extent,
        SceneRuntimeResources&  resources,
        bool                    enable_hdr_postfx = false
    ) {
        namespace gfx = aru::graphics;

        resources.use_hdr_postfx = enable_hdr_postfx;
        resources.mesh_spirv     = loadShaderSpirv("mesh3d.spv");
        resources.shadow_spirv   = loadShaderSpirv("shadow3d.spv");
        resources.grid_spirv     = loadShaderSpirv("grid3d.spv");
        resources.gizmo_spirv    = loadShaderSpirv("gizmo3d.spv");
        resources.sprite_spirv   = loadShaderSpirv("sprite2d.spv");
        resources.particle_spirv = loadShaderSpirv("particle.spv");
        resources.postfx_spirv   = loadShaderSpirv("postfx.spv");
        if (resources.mesh_spirv.empty() || resources.shadow_spirv.empty() || resources.grid_spirv.empty() ||
            resources.gizmo_spirv.empty() || resources.sprite_spirv.empty() || resources.particle_spirv.empty() ||
            (enable_hdr_postfx && resources.postfx_spirv.empty())) {
            aru::base::logError("Sandbox", "Failed to load required SPIR-V shaders for runtime mode");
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
        if (enable_hdr_postfx && !resources.frame_profiler_owner) {
            auto prof_res = aru::renderer::createFrameProfiler(device, aru::renderer::FrameProfilerDesc{
                .max_frames_in_flight = max_frames_in_flight,
                .max_passes_per_frame = 16u
            });
            if (!prof_res.has_value()) {
                aru::base::logError("Sandbox", "Failed to create FrameProfiler: {}", prof_res.error().format());
                return false;
            }
            resources.frame_profiler_owner = std::move(prof_res.value());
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
        if (resources.particle_renderer_owner) {
            resources.particle_renderer_owner->destroy(device);
            resources.particle_renderer_owner.reset();
        }
        resources.particle_color_format = aru::graphics::Format::Unknown;
        if (resources.frame_profiler_owner) {
            resources.frame_profiler_owner->destroy(device);
            resources.frame_profiler_owner.reset();
        }
        if (resources.post_processor_owner) {
            resources.post_processor_owner->destroy(device);
            resources.post_processor_owner.reset();
        }
        resources.postfx_output_format = aru::graphics::Format::Unknown;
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
        aru::graphics::SamplerHandle                                        material_sampler{};
        aru::graphics::SamplerHandle                                        pixel_sampler{};
        aru::render2d::Texture2D                                            floor_albedo{};
        aru::render2d::Texture2D                                            floor_normal{};
        aru::render2d::Texture2D                                            floor_mr{};
        aru::render2d::Texture2D                                            panel_albedo{};
        aru::render2d::Texture2D                                            panel_normal{};
        aru::render2d::Texture2D                                            panel_mr{};
        aru::render2d::Texture2D                                            sprite_sheet_tex{};
        aru::render3d::GltfAsset                                            artifact_gltf_cpu{};
        aru::render3d::GltfGpuAsset                                         artifact_gltf{};
        std::vector<std::array<aru::render3d::GpuMesh, max_frames_in_flight>> artifact_skinned_meshes{};
    };

    struct ArenaExtraDraw {
        const aru::render3d::GpuMesh* mesh{nullptr};
        aru::render3d::MeshDrawDesc   draw_desc{};
    };

    void destroyArenaMaterials(aru::graphics::Device& device, ArenaMaterialSet& mats) noexcept {
        for (auto& slots : mats.artifact_skinned_meshes) {
            for (auto& m : slots) {
                aru::render3d::destroyMesh(device, m);
            }
        }
        mats.artifact_skinned_meshes.clear();
        mats.artifact_gltf_cpu = {};
        aru::render3d::destroyGltfAsset(device, mats.artifact_gltf);
        aru::render2d::destroyTexture2D(device, mats.sprite_sheet_tex);
        aru::render2d::destroyTexture2D(device, mats.panel_mr);
        aru::render2d::destroyTexture2D(device, mats.panel_normal);
        aru::render2d::destroyTexture2D(device, mats.panel_albedo);
        aru::render2d::destroyTexture2D(device, mats.floor_mr);
        aru::render2d::destroyTexture2D(device, mats.floor_normal);
        aru::render2d::destroyTexture2D(device, mats.floor_albedo);
        if (mats.pixel_sampler.isValid()) {
            static_cast<void>(device.destroySampler(mats.pixel_sampler));
            mats.pixel_sampler = {};
        }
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

        // 2-bone skinned faceted crystal spire (14 triangles = 42 unshared vertices).
        const auto r0    = 0.56f;
        const auto r1    = 0.42f;
        const auto y1    = 0.95f;
        const auto y_top = 2.05f;

        const auto b0 = aru::math::Vec3{ r0, 0.0f,  0.0f};
        const auto b1 = aru::math::Vec3{ 0.0f, 0.0f,  r0};
        const auto b2 = aru::math::Vec3{-r0, 0.0f,  0.0f};
        const auto b3 = aru::math::Vec3{ 0.0f, 0.0f, -r0};

        const auto w0 = aru::math::Vec3{ r1, y1,  0.0f};
        const auto w1 = aru::math::Vec3{ 0.0f, y1,  r1};
        const auto w2 = aru::math::Vec3{-r1, y1,  0.0f};
        const auto w3 = aru::math::Vec3{ 0.0f, y1, -r1};

        const auto apex = aru::math::Vec3{0.0f, y_top, 0.0f};

        struct Tri { aru::math::Vec3 a, b, c; };
        const auto tris = std::array<Tri, 14>{{
            // Lower prism (4 quads -> 8 tris, CCW outward).
            {b1, b0, w0}, {b1, w0, w1},
            {b0, b3, w3}, {b0, w3, w0},
            {b3, b2, w2}, {b3, w2, w3},
            {b2, b1, w1}, {b2, w1, w2},
            // Upper spire (4 tris, CCW outward).
            {w1, w0, apex}, {w0, w3, apex}, {w3, w2, apex}, {w2, w1, apex},
            // Bottom cap.
            {b0, b1, b2}, {b0, b2, b3}
        }};

        auto pos_bytes   = std::vector<std::byte>{};
        auto norm_bytes  = std::vector<std::byte>{};
        auto uv_bytes    = std::vector<std::byte>{};
        auto joint_bytes = std::vector<std::byte>{};
        auto wt_bytes    = std::vector<std::byte>{};
        auto idx_bytes   = std::vector<std::byte>{};
        auto vert_id     = uint16_t{0u};

        const auto push_weights = [&](float y) {
            append_u16(joint_bytes, 0u);
            append_u16(joint_bytes, 1u);
            append_u16(joint_bytes, 0u);
            append_u16(joint_bytes, 0u);
            if (y <= 0.05f) {
                append_f32(wt_bytes, 1.0f); append_f32(wt_bytes, 0.0f); append_f32(wt_bytes, 0.0f); append_f32(wt_bytes, 0.0f);
            }
            else if (y >= y_top - 0.05f) {
                append_f32(wt_bytes, 0.0f); append_f32(wt_bytes, 1.0f); append_f32(wt_bytes, 0.0f); append_f32(wt_bytes, 0.0f);
            }
            else {
                append_f32(wt_bytes, 0.45f); append_f32(wt_bytes, 0.55f); append_f32(wt_bytes, 0.0f); append_f32(wt_bytes, 0.0f);
            }
        };

        for (const auto& t : tris) {
            const auto n = aru::math::normalize(aru::math::cross(t.b - t.a, t.c - t.a));
            for (const auto* v : {&t.a, &t.b, &t.c}) {
                append_f32(pos_bytes, v->x); append_f32(pos_bytes, v->y); append_f32(pos_bytes, v->z);
                append_f32(norm_bytes, n.x); append_f32(norm_bytes, n.y); append_f32(norm_bytes, n.z);
                push_weights(v->y);
            }
            append_f32(uv_bytes, 0.0f); append_f32(uv_bytes, 1.0f);
            append_f32(uv_bytes, 1.0f); append_f32(uv_bytes, 1.0f);
            append_f32(uv_bytes, 0.5f); append_f32(uv_bytes, 0.0f);
            append_u16(idx_bytes, vert_id++);
            append_u16(idx_bytes, vert_id++);
            append_u16(idx_bytes, vert_id++);
        }

        // Inverse bind matrices (2 * MAT4 FLOAT, column-major).
        auto ibm_bytes = std::vector<std::byte>{};
        const auto push_mat4 = [&](const aru::math::Mat4& m) {
            for (auto c = size_t{0u}; c < 4u; ++c) {
                append_f32(ibm_bytes, m[c].x);
                append_f32(ibm_bytes, m[c].y);
                append_f32(ibm_bytes, m[c].z);
                append_f32(ibm_bytes, m[c].w);
            }
        };
        push_mat4(aru::math::Mat4::identity());
        push_mat4(aru::math::Mat4::translate({0.0f, -y1, 0.0f}));

        // Animation "Sway" keyframes (5 keys over 2.4s rotating BoneTip).
        const auto anim_times = std::array<float, 5>{0.0f, 0.6f, 1.2f, 1.8f, 2.4f};
        const auto anim_rots  = std::array<aru::math::Quat, 5>{{
            aru::math::Quat::identity(),
            aru::math::Quat::fromEuler(0.16f, 0.0f, 0.42f),
            aru::math::Quat::identity(),
            aru::math::Quat::fromEuler(-0.16f, 0.0f, -0.42f),
            aru::math::Quat::identity()
        }};
        auto anim_t_bytes = std::vector<std::byte>{};
        auto anim_r_bytes = std::vector<std::byte>{};
        for (auto i = size_t{0u}; i < 5u; ++i) {
            append_f32(anim_t_bytes, anim_times[i]);
            append_f32(anim_r_bytes, anim_rots[i].x);
            append_f32(anim_r_bytes, anim_rots[i].y);
            append_f32(anim_r_bytes, anim_rots[i].z);
            append_f32(anim_r_bytes, anim_rots[i].w);
        }

        auto bin = std::vector<std::byte>{};
        const auto pos_off    = bin.size(); bin.insert(bin.end(), pos_bytes.begin(), pos_bytes.end());
        const auto norm_off   = bin.size(); bin.insert(bin.end(), norm_bytes.begin(), norm_bytes.end());
        const auto uv_off     = bin.size(); bin.insert(bin.end(), uv_bytes.begin(), uv_bytes.end());
        const auto joint_off  = bin.size(); bin.insert(bin.end(), joint_bytes.begin(), joint_bytes.end());
        const auto wt_off     = bin.size(); bin.insert(bin.end(), wt_bytes.begin(), wt_bytes.end());
        const auto idx_off    = bin.size(); bin.insert(bin.end(), idx_bytes.begin(), idx_bytes.end());
        while ((bin.size() % 4u) != 0u) {
            bin.push_back(std::byte{0u});
        }
        const auto ibm_off    = bin.size(); bin.insert(bin.end(), ibm_bytes.begin(), ibm_bytes.end());
        const auto anim_t_off = bin.size(); bin.insert(bin.end(), anim_t_bytes.begin(), anim_t_bytes.end());
        const auto anim_r_off = bin.size(); bin.insert(bin.end(), anim_r_bytes.begin(), anim_r_bytes.end());
        while ((bin.size() % 4u) != 0u) {
            bin.push_back(std::byte{0u});
        }

        auto json = std::string{
            R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],)"
            R"("nodes":[)"
            R"({"name":"CrystalSpire","mesh":0,"skin":0,"translation":[0.0,0.0,0.0]},)"
            R"({"name":"BoneBase","children":[2],"translation":[0.0,0.0,0.0]},)"
            R"({"name":"BoneTip","translation":[0.0,0.95,0.0]}],)"
            R"("skins":[{"name":"SpireSkeleton","joints":[1,2],"inverseBindMatrices":6}],)"
            R"("animations":[{"name":"Sway","samplers":[{"input":7,"output":8,"interpolation":"LINEAR"}],"channels":[{"sampler":0,"target":{"node":2,"path":"rotation"}}]}],)"
            R"("materials":[{"name":"Crystal","pbrMetallicRoughness":{"baseColorFactor":[0.55,0.92,1.0,1.0],"roughnessFactor":0.22,"metallicFactor":0.75}}],)"
            R"("meshes":[{"name":"CrystalSpireMesh","primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"JOINTS_0":3,"WEIGHTS_0":4},"indices":5,"material":0}]}],)"
            R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + R"(}],)"
            R"("bufferViews":[)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(pos_off) + R"(,"byteLength":)" + std::to_string(pos_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(norm_off) + R"(,"byteLength":)" + std::to_string(norm_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(uv_off) + R"(,"byteLength":)" + std::to_string(uv_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(joint_off) + R"(,"byteLength":)" + std::to_string(joint_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(wt_off) + R"(,"byteLength":)" + std::to_string(wt_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(idx_off) + R"(,"byteLength":)" + std::to_string(idx_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(ibm_off) + R"(,"byteLength":)" + std::to_string(ibm_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(anim_t_off) + R"(,"byteLength":)" + std::to_string(anim_t_bytes.size()) + R"(},)"
            R"({"buffer":0,"byteOffset":)" + std::to_string(anim_r_off) + R"(,"byteLength":)" + std::to_string(anim_r_bytes.size()) + R"(}],)"
            R"("accessors":[)"
            R"({"bufferView":0,"componentType":5126,"count":42,"type":"VEC3"},)"
            R"({"bufferView":1,"componentType":5126,"count":42,"type":"VEC3"},)"
            R"({"bufferView":2,"componentType":5126,"count":42,"type":"VEC2"},)"
            R"({"bufferView":3,"componentType":5123,"count":42,"type":"VEC4"},)"
            R"({"bufferView":4,"componentType":5126,"count":42,"type":"VEC4"},)"
            R"({"bufferView":5,"componentType":5123,"count":42,"type":"SCALAR"},)"
            R"({"bufferView":6,"componentType":5126,"count":2,"type":"MAT4"},)"
            R"({"bufferView":7,"componentType":5126,"count":5,"type":"SCALAR"},)"
            R"({"bufferView":8,"componentType":5126,"count":5,"type":"VEC4"}]})"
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

        auto px_samp_res = device.createSampler(gfx::SamplerDesc{
            .min_filter = gfx::FilterMode::Nearest,
            .mag_filter = gfx::FilterMode::Nearest,
            .address_u  = gfx::AddressMode::ClampToEdge,
            .address_v  = gfx::AddressMode::ClampToEdge
        });
        if (!px_samp_res) {
            destroyArenaMaterials(device, mats);
            return false;
        }
        mats.pixel_sampler = *px_samp_res;

        auto sheet_res = render2d::createTexture2D(device, mats.pixel_sampler, makeProceduralSpriteSheet2D());
        if (!sheet_res) {
            destroyArenaMaterials(device, mats);
            return false;
        }
        mats.sprite_sheet_tex = *sheet_res;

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
        mats.artifact_gltf     = std::move(*gpu_res);
        mats.artifact_gltf_cpu = std::move(*gltf_res);
        mats.artifact_skinned_meshes.resize(mats.artifact_gltf_cpu.primitives.size());
        for (auto pi = size_t{0u}; pi < mats.artifact_gltf_cpu.primitives.size(); ++pi) {
            const auto& prim = mats.artifact_gltf_cpu.primitives[pi];
            if (!prim.skin_weights.empty() && prim.skin_index < mats.artifact_gltf_cpu.skeletons.size()) {
                for (auto s = uint32_t{0u}; s < max_frames_in_flight; ++s) {
                    auto dyn_res = render3d::uploadDynamicMesh(device, prim.mesh);
                    if (!dyn_res) {
                        aru::base::logError("Sandbox", "Failed to upload dynamic skinned glTF mesh: {}", dyn_res.error().format());
                        destroyArenaMaterials(device, mats);
                        return false;
                    }
                    mats.artifact_skinned_meshes[pi][s] = *dyn_res;
                }
            }
        }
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
        bool                                        textures_enabled  = true,
        std::span<const ArenaExtraDraw>             extra_draws            = {},
        std::span<const aru::render2d::SpriteDesc>  extra_sprites          = {},
        const aru::renderer::ParticleSystem*        particles_3d           = nullptr,
        uint32_t*                                   out_particles_rendered = nullptr,
        const aru::renderer::PostFxSettings*        postfx_settings        = nullptr,
        uint32_t*                                   out_postfx_draws       = nullptr
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        out_meshes_rendered  = 0u;
        out_sprites_rendered = 0u;
        if (out_shadow_draws != nullptr) {
            *out_shadow_draws = 0u;
        }
        if (out_particles_rendered != nullptr) {
            *out_particles_rendered = 0u;
        }
        if (out_postfx_draws != nullptr) {
            *out_postfx_draws = 0u;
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

        auto* profiler = resources.frame_profiler_owner.get();
        if (profiler != nullptr) {
            if (const auto pf_res = profiler->beginFrame(device, cmd, slot); !pf_res.has_value()) {
                base::logError("Sandbox", "Runtime FrameProfiler::beginFrame failed: {}", pf_res.error().format());
                return FrameOutcome::Failed;
            }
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
        const auto run_2d              = allow_2d && (has_visible_sprites || !extra_sprites.empty()) && static_cast<bool>(resources.sprite_batch_owner);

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
                const auto p_shadow = (profiler != nullptr)
                                          ? profiler->beginPass(cmd, slot, "ShadowMap", aru::renderer::RenderPassKind::Scene3D)
                                          : 0u;
                const auto shadow_res = renderer3d.flushShadowMap(device, cmd, slot);
                if (!shadow_res.has_value()) {
                    base::logError("Sandbox", "Runtime Renderer3D::flushShadowMap failed: {}", shadow_res.error().format());
                    return FrameOutcome::Failed;
                }
                if (profiler != nullptr) {
                    profiler->endPass(cmd, slot, p_shadow, shadow_res.value());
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
            const auto p_scene3d = (profiler != nullptr)
                                       ? profiler->beginPass(cmd, slot, "Scene3D", aru::renderer::RenderPassKind::Scene3D)
                                       : 0u;
            const auto use_postfx = resources.use_hdr_postfx && static_cast<bool>(resources.post_processor_owner);
            if (use_postfx) {
                if (const auto renderResult = resources.post_processor_owner->beginHdrScenePass(cmd, resources.depth_image, color_attachment, depth_attachment); !renderResult.has_value()) {
                    base::logError("Sandbox", "Runtime 3D beginHdrScenePass failed: {}", renderResult.error().format());
                    return FrameOutcome::Failed;
                }
            }
            else if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.image_index, color_attachment, resources.depth_image, depth_attachment); !renderResult.has_value()) {
                base::logError("Sandbox", "Runtime 3D beginSwapchainRendering failed: {}", renderResult.error().format());
                return FrameOutcome::Failed;
            }
            if (const auto flushRes = renderer3d.flushMeshes(device, cmd, slot, extent, false); !flushRes.has_value()) {
                base::logError("Sandbox", "Runtime Renderer3D::flushMeshes failed: {}", flushRes.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }
            if (particles_3d != nullptr && resources.particle_renderer_owner && particles_3d->activeCount() > 0u) {
                const auto p_res = resources.particle_renderer_owner->flush3D(device, cmd, slot, extent, camera, *particles_3d);
                if (!p_res.has_value()) {
                    base::logError("Sandbox", "Runtime ParticleRenderer::flush3D failed: {}", p_res.error().format());
                    cmd.endRendering();
                    return FrameOutcome::Failed;
                }
                if (out_particles_rendered != nullptr) {
                    *out_particles_rendered = resources.particle_renderer_owner->lastRenderedParticleCount();
                }
            }

            cmd.endRendering();
            if (profiler != nullptr) {
                profiler->endPass(cmd, slot, p_scene3d, renderer3d.lastMeshDrawCalls());
            }
            if (use_postfx) {
                const auto p_postfx = (profiler != nullptr)
                                          ? profiler->beginPass(cmd, slot, "PostFX", aru::renderer::RenderPassKind::PostProcess)
                                          : 0u;
                const auto active_settings = (postfx_settings != nullptr) ? *postfx_settings : aru::renderer::PostFxSettings{};
                const auto pf_res = resources.post_processor_owner->executeToSwapchain(cmd, swapchain, acquired.image_index, active_settings);
                if (!pf_res.has_value()) {
                    base::logError("Sandbox", "Runtime PostProcessor::executeToSwapchain failed: {}", pf_res.error().format());
                    return FrameOutcome::Failed;
                }
                if (profiler != nullptr) {
                    profiler->endPass(cmd, slot, p_postfx, *pf_res);
                }
                if (out_postfx_draws != nullptr) {
                    *out_postfx_draws = *pf_res;
                }
            }
            color_cleared = true;
        }

        if (run_2d) {
            if (color_cleared) {
                if (const auto pass_barrier = cmd.transitionSwapchainImage(swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::ColorAttachment); !pass_barrier.has_value()) {
                    base::logError("Sandbox", "Runtime color barrier between 3D and 2D passes failed: {}", pass_barrier.error().format());
                    return FrameOutcome::Failed;
                }
            }

            const auto p_hud2d = (profiler != nullptr)
                                     ? profiler->beginPass(cmd, slot, "Hud2D", aru::renderer::RenderPassKind::Scene2D)
                                     : 0u;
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
            for (const auto& extra_sp : extra_sprites) {
                sprite_batch.drawSprite(extra_sp);
            }
            sprite_batch.end();
            out_sprites_rendered = sprite_batch.spriteCount();

            const auto flush_res = sprite_batch.flush(device, cmd, slot, extent);
            if (!flush_res.has_value()) {
                base::logError("Sandbox", "Runtime SpriteBatch::flush failed: {}", flush_res.error().format());
                cmd.endRendering();
                return FrameOutcome::Failed;
            }

            cmd.endRendering();
            if (profiler != nullptr) {
                profiler->endPass(cmd, slot, p_hud2d, flush_res.value());
            }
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

        if (profiler != nullptr) {
            profiler->endFrame(slot);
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
        aru::engine::SceneRuntime*              runtime{};
        aru::graphics::SwapchainDesc*           swapchainDesc{};
        SceneRenderMode                         render_mode{SceneRenderMode::Auto};
        aru::engine::BehaviorInputState         latchedInput{};
        uint64_t                                totalActionsExecuted{0u};
        uint32_t                                framesCompleted{0u};
        uint32_t                                recreateCount{0u};
        bool                                    needsRecreate{false};
        bool                                    smokeMode{false};
    };

    [[nodiscard]] aru::engine::RuntimeRenderMode mapToRuntimeRenderMode(SceneRenderMode mode) noexcept {
        switch (mode) {
            case SceneRenderMode::Only3D:
                return aru::engine::RuntimeRenderMode::Only3D;
            case SceneRenderMode::Only2D:
                return aru::engine::RuntimeRenderMode::Only2D;
            case SceneRenderMode::Auto:
            default:
                return aru::engine::RuntimeRenderMode::Auto;
        }
    }

    [[nodiscard]] aru::engine::StepStatus onSceneRuntimeFixedTick(void* userState, float fixedDeltaSeconds) {
        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr || state->scene == nullptr || state->runtime == nullptr || state->window == nullptr) {
            return aru::engine::StepStatus::Exit;
        }
        const auto executed = state->runtime->fixedStep(*state->scene, state->latchedInput, fixedDeltaSeconds);
        state->latchedInput.clearPressed();
        state->totalActionsExecuted += static_cast<uint64_t>(executed);
        return aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::engine::StepStatus onSceneRuntimeUpdate(void* userState, const aru::engine::FrameContext&) {
        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr || state->window == nullptr || state->runtime == nullptr || state->scene == nullptr) {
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
        if (input.isKeyPressed(aru::windowing::KeyCode::O)) {
            auto& env          = state->scene->environment();
            env.postfx_enabled = !env.postfx_enabled;
            aru::base::logInfo("Sandbox", "Runtime PostFX {}", env.postfx_enabled ? "ON" : "OFF");
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::K)) {
            auto& env         = state->scene->environment();
            env.bloom_enabled = !env.bloom_enabled;
            aru::base::logInfo("Sandbox", "Runtime Bloom {}", env.bloom_enabled ? "ON" : "OFF");
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::F)) {
            auto& env        = state->scene->environment();
            env.fxaa_enabled = !env.fxaa_enabled;
            aru::base::logInfo("Sandbox", "Runtime FXAA {}", env.fxaa_enabled ? "ON" : "OFF");
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::B)) {
            auto& env          = state->scene->environment();
            env.shadow_enabled = !env.shadow_enabled;
            aru::base::logInfo("Sandbox", "Runtime Shadows {}", env.shadow_enabled ? "ON" : "OFF");
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::M)) {
            const auto next_muted = !state->runtime->isAudioMuted();
            state->runtime->setAudioMuted(next_muted);
            aru::base::logInfo("Sandbox", "Runtime Audio {}", next_muted ? "MUTED" : "UNMUTED");
        }
        if (input.isMouseButtonDown(aru::windowing::MouseButton::Right)) {
            const auto dx = static_cast<float>(input.mouseDeltaX());
            const auto dy = static_cast<float>(input.mouseDeltaY());
            state->runtime->camera3D().orbit(-dx * 0.006f, dy * 0.006f);
        }
        if (input.scrollDeltaY() != 0.0f) {
            state->runtime->camera3D().zoom(std::pow(0.90f, input.scrollDeltaY()));
        }
        return state->window->shouldClose() ? aru::engine::StepStatus::Exit : aru::engine::StepStatus::Continue;
    }

    [[nodiscard]] aru::base::Result<void> onSceneRuntimeRender(void* userState, const aru::engine::FrameContext&) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;
        namespace win  = aru::windowing;

        auto* state = static_cast<SceneRuntimeAppState*>(userState);
        if (state == nullptr || state->runtime == nullptr || state->scene == nullptr) {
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
                if (const auto r = state->runtime->onSwapchainChanged(*state->device, state->swapchain->format(), state->swapchain->extent()); !r.has_value()) {
                    return std::unexpected(r.error());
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
            if (const auto r = state->runtime->onSwapchainChanged(*state->device, state->swapchain->format(), state->swapchain->extent()); !r.has_value()) {
                return std::unexpected(r.error());
            }
            ++state->recreateCount;
            state->needsRecreate = false;
        }

        auto&      frame_state = *state->frameState;
        const auto slot        = frame_state.slot;

        if (frame_state.slot_timeline_values[slot] > 0u) {
            if (const auto wait_res = state->frameTimeline->wait(frame_state.slot_timeline_values[slot]); !wait_res.has_value()) {
                return std::unexpected(wait_res.error());
            }
        }

        auto acquire_res = state->swapchain->acquireNextImage(*frame_state.acquire_semaphores[slot]);
        if (!acquire_res.has_value()) {
            return std::unexpected(acquire_res.error());
        }
        const auto acquired = acquire_res.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            state->needsRecreate = true;
            return {};
        }
        const auto suboptimal_acquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto render_finished_res = state->swapchain->renderFinishedSemaphore(acquired.image_index);
        if (!render_finished_res.has_value()) {
            return std::unexpected(render_finished_res.error());
        }
        const auto& render_finished = render_finished_res.value().get();

        if (const auto reset_res = frame_state.command_pools[slot]->reset(); !reset_res.has_value()) {
            return std::unexpected(reset_res.error());
        }

        const auto& cmd = *frame_state.command_buffers[slot];
        if (const auto begin_res = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !begin_res.has_value()) {
            return std::unexpected(begin_res.error());
        }

        if (const auto rec_res = state->runtime->recordFrame(*state->device, cmd, *state->swapchain, acquired.image_index, slot, *state->scene); !rec_res.has_value()) {
            return std::unexpected(rec_res.error());
        }

        if (const auto barrier_res = cmd.transitionSwapchainImage(*state->swapchain, acquired.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !barrier_res.has_value()) {
            return std::unexpected(barrier_res.error());
        }

        if (const auto end_res = cmd.end(); !end_res.has_value()) {
            return std::unexpected(end_res.error());
        }

        const auto signal_value = frame_state.next_timeline_value;
        const auto cmd_buffers  = std::array<const gfx::CommandBuffer*, 1>{&cmd};
        const auto wait_binary  = std::array<gfx::BinarySemaphoreOp, 1>{
            gfx::BinarySemaphoreOp{
                .semaphore = frame_state.acquire_semaphores[slot].get(),
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const auto signal_binary = std::array<gfx::BinarySemaphoreOp, 1>{
            gfx::BinarySemaphoreOp{
                .semaphore = &render_finished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const auto signal_timeline = std::array<gfx::TimelineSemaphoreOp, 1>{
            gfx::TimelineSemaphoreOp{
                .semaphore = state->frameTimeline,
                .value     = signal_value,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const auto submit_desc = gfx::QueueSubmitDesc{
            .command_buffers            = std::span{cmd_buffers},
            .wait_binary_semaphores     = std::span{wait_binary},
            .signal_binary_semaphores   = std::span{signal_binary},
            .signal_timeline_semaphores = std::span{signal_timeline}
        };
        if (const auto submit_res = state->graphicsQueue->submit(submit_desc); !submit_res.has_value()) {
            return std::unexpected(submit_res.error());
        }

        const auto present_waits = std::array<const gfx::BinarySemaphore*, 1>{&render_finished};
        const auto present_desc  = gfx::QueuePresentDesc{
            .swapchain       = state->swapchain,
            .image_index     = acquired.image_index,
            .wait_semaphores = std::span{present_waits}
        };
        const auto present_res = state->presentQueue->present(present_desc);
        if (!present_res.has_value()) {
            return std::unexpected(present_res.error());
        }

        frame_state.slot_timeline_values[slot] = signal_value;
        ++frame_state.next_timeline_value;
        frame_state.slot = (slot + 1u) % max_frames_in_flight;
        ++state->framesCompleted;

        const auto present_status = present_res.value();
        if (suboptimal_acquire || present_status == gfx::SwapchainStatus::OutOfDate || present_status == gfx::SwapchainStatus::Suboptimal) {
            state->needsRecreate = true;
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

    [[nodiscard]] int runSceneRuntimeMode(std::string_view scenePath, bool smokeMode, SceneRenderMode render_mode, std::string_view pak_path = {}) {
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

        auto assets = aru::engine::AssetRegistry{};
        if (!pak_path.empty()) {
            if (const auto mount_res = assets.mountPakFile(pak_path); !mount_res.has_value()) {
                base::logError("Sandbox", "Failed to mount ARUPAK '{}' into AssetRegistry: {}", pak_path, mount_res.error().format());
                return 1;
            }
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

            auto shader_dir = std::string{"shaders"};
#if defined(ARU_SHADERS_DIR)
            shader_dir = std::string{ARU_SHADERS_DIR};
#endif
            const auto asset_base_dir = std::filesystem::path{scenePath}.parent_path().generic_string();
            const auto rt_desc        = aru::engine::SceneRuntimeDesc{
                .swapchain_format     = swapchain.format(),
                .extent               = swapchain.extent(),
                .max_frames_in_flight = max_frames_in_flight,
                .render_mode          = mapToRuntimeRenderMode(render_mode),
                .shader_dir           = shader_dir,
                .asset_base_dir       = asset_base_dir,
                .enable_audio         = true,
                .audio_null_backend   = smokeMode,
                .enable_postfx        = true,
                .enable_particles     = true,
                .enable_shadows       = true,
                .enable_profiler      = false
            };

            auto runtime_res = aru::engine::createSceneRuntime(device, rt_desc, &assets);
            if (!runtime_res.has_value()) {
                base::logError("Sandbox", "Failed to create SceneRuntime: {}", runtime_res.error().format());
                return 1;
            }
            auto runtime_owner = std::move(runtime_res.value());

            if (const auto bind_res = runtime_owner->bindScene(device, scene); !bind_res.has_value()) {
                base::logError("Sandbox", "Failed to bind scene '{}' to SceneRuntime: {}", scenePath, bind_res.error().format());
                static_cast<void>(device.waitIdle());
                runtime_owner->destroy(device);
                runtime_owner.reset();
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
                .runtime       = runtime_owner.get(),
                .swapchainDesc = &swapchainDesc,
                .render_mode   = render_mode,
                .smokeMode     = smokeMode
            };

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
                runtime_owner->destroy(device);
                runtime_owner.reset();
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
                        if (const auto r = runtime_owner->onSwapchainChanged(device, swapchain.format(), swapchain.extent()); !r.has_value()) {
                            base::logError("Sandbox", "Runtime onSwapchainChanged failed in smoke recreate: {}", r.error().format());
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

            const auto rt_stats = runtime_owner->stats();
            runtime_owner->destroy(device);
            runtime_owner.reset();

            const gfx::MemoryStats stats       = device.memoryStats();
            const uint64_t         valErrors   = instance.validationErrorCount();
            const uint64_t         valWarnings = instance.validationWarningCount();

            if (smokeMode) {
                auto has_visible_meshes = false;
                if (render_mode != SceneRenderMode::Only2D) {
                    for (const auto entity : scene.entities()) {
                        const auto* mesh = scene.meshRenderers().get(entity);
                        if (mesh != nullptr && mesh->visible && mesh->mesh_kind != aru::engine::PrimitiveMeshKind::None) {
                            has_visible_meshes = true;
                            break;
                        }
                    }
                }
                auto has_visible_sprites = false;
                if (render_mode != SceneRenderMode::Only3D) {
                    for (const auto entity : scene.entities()) {
                        const auto* sp = scene.spriteRenderers().get(entity);
                        if (sp != nullptr && sp->visible) {
                            has_visible_sprites = true;
                            break;
                        }
                    }
                }

                if (has_visible_meshes && rt_stats.meshes_rendered == 0u) {
                    base::logError("Sandbox", "Runtime smoke expected visible 3D meshes to render, got 0");
                    exitCode = 1;
                }
                if (has_visible_sprites && rt_stats.sprites_rendered == 0u) {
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
                        "Scene runtime smoke passed (scene='{}', mode={}, entities={}, behaviorNodes={}, actionsExecuted={}, meshesRendered={}, modelsRendered={}, spritesRendered={}, tilemapTiles={}, particles3d={}, pointLights={}, postFxDraws={}, cameraRig={}, frames={}, recreates={}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={}, validationErrors={}, validationWarnings={})",
                        sceneName,
                        sceneRenderModeName(render_mode),
                        scene.entityCount(),
                        scene.behaviorGraph().nodeCount(),
                        appState.totalActionsExecuted,
                        rt_stats.meshes_rendered,
                        rt_stats.models_rendered,
                        rt_stats.sprites_rendered,
                        rt_stats.tilemap_tiles_rendered,
                        rt_stats.particles_3d_rendered,
                        rt_stats.point_lights_active,
                        rt_stats.postfx_draws,
                        rt_stats.camera_rig_active,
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

    struct ArenaOrbCollectedEvent {
        aru::engine::EntityId orb_entity{};
        uint32_t              points{10u};
    };

    struct ArenaHazardHitEvent {
        aru::engine::EntityId hazard_entity{};
    };

    struct ArenaPrefabSpawnedEvent {
        aru::engine::EntityId root_entity{};
        uint32_t              entity_count{0u};
    };

    enum class ArenaGamePhase : uint32_t {
        Playing  = 0,
        Victory  = 1,
        GameOver = 2
    };

    inline constexpr auto arena_max_player_hp = uint32_t{3u};
    inline constexpr auto arena_max_waves     = uint32_t{5u};
    inline constexpr auto arena_orbs_per_wave = uint32_t{5u};

    struct ArenaWaveAdvancedEvent {
        uint32_t wave{1u};
        uint32_t score{0u};
    };

    [[nodiscard]] std::vector<float> makeOrbChimePcm(uint32_t sample_rate = 48000u) {
        const auto frames = static_cast<size_t>(sample_rate * 22u / 100u);
        auto       pcm    = std::vector<float>(frames);
        constexpr auto two_pi = 6.283185307f;
        for (auto i = size_t{0u}; i < frames; ++i) {
            const auto t    = static_cast<float>(i) / static_cast<float>(sample_rate);
            const auto freq = (t < 0.08f) ? 659.25f : 987.77f;
            const auto env  = std::exp(-t * 14.0f) * std::min(1.0f, t * 220.0f);
            pcm[i]          = 0.35f * env * (std::sin(two_pi * freq * t) + 0.30f * std::sin(two_pi * freq * 2.0f * t));
        }
        return pcm;
    }

    [[nodiscard]] std::vector<float> makeHazardThudPcm(uint32_t sample_rate = 48000u) {
        const auto frames = static_cast<size_t>(sample_rate * 18u / 100u);
        auto       pcm    = std::vector<float>(frames);
        constexpr auto two_pi = 6.283185307f;
        auto phase = 0.0f;
        for (auto i = size_t{0u}; i < frames; ++i) {
            const auto t    = static_cast<float>(i) / static_cast<float>(sample_rate);
            const auto freq = 140.0f * std::exp(-t * 12.0f) + 42.0f;
            phase += two_pi * freq / static_cast<float>(sample_rate);
            const auto env = std::exp(-t * 16.0f);
            pcm[i]         = 0.50f * env * std::tanh(std::sin(phase) * 1.8f);
        }
        return pcm;
    }

    [[nodiscard]] std::vector<float> makePrefabSpawnPcm(uint32_t sample_rate = 48000u) {
        const auto frames = static_cast<size_t>(sample_rate * 25u / 100u);
        auto       pcm    = std::vector<float>(frames);
        constexpr auto two_pi = 6.283185307f;
        for (auto i = size_t{0u}; i < frames; ++i) {
            const auto t    = static_cast<float>(i) / static_cast<float>(sample_rate);
            const auto freq = (t < 0.07f) ? 523.25f : ((t < 0.14f) ? 659.25f : 783.99f);
            const auto env  = std::exp(-t * 10.0f) * std::min(1.0f, t * 240.0f);
            pcm[i]          = 0.30f * env * std::sin(two_pi * freq * t);
        }
        return pcm;
    }

    [[nodiscard]] std::string resolveArenaBgmPath(std::string_view override_path) {
        auto try_path = [](std::string_view candidate) -> bool {
            if (candidate.empty()) {
                return false;
            }
            auto ec = std::error_code{};
            return std::filesystem::exists(std::filesystem::path{std::string{candidate}}, ec) && !ec;
        };

        if (try_path(override_path)) {
            return std::string{override_path};
        }
#if defined(ARU_ASSETS_DIR)
        const auto cfg_tkt = std::string{ARU_ASSETS_DIR} + "/T-KT.mp3";
        if (try_path(cfg_tkt)) {
            return cfg_tkt;
        }
        const auto cfg_tkt_alt = std::string{ARU_ASSETS_DIR} + "/TK-T.mp3";
        if (try_path(cfg_tkt_alt)) {
            return cfg_tkt_alt;
        }
#endif
        if (try_path("assets/T-KT.mp3")) {
            return "assets/T-KT.mp3";
        }
        if (try_path("assets/TK-T.mp3")) {
            return "assets/TK-T.mp3";
        }
        return {};
    }

    inline constexpr auto arena_monument_prefab_arucsn = std::string_view{
        "ARUCSN 1\n"
        "[scene]\n"
        "name = CrystalMonument\n"
        "\n"
        "[entity 1]\n"
        "name = PrefabPedestal\n"
        "parent = 0\n"
        "transform.pos = 0, 0.45, 0\n"
        "transform.rot = 0, 0, 0\n"
        "transform.scale = 0.75, 0.90, 0.75\n"
        "mesh.kind = Cube\n"
        "mesh.color = 0.86, 0.68, 0.42, 1.0\n"
        "mesh.rimColor = 1.0, 0.88, 0.62, 0.35\n"
        "mesh.rimPower = 2.5\n"
        "mesh.visible = true\n"
        "collider.shape = Aabb3D\n"
        "collider.extents = 0.5, 0.5, 0.5\n"
        "collider.layer = 2\n"
        "collider.mask = 1\n"
        "collider.trigger = false\n"
        "collider.enabled = true\n"
        "\n"
        "[entity 2]\n"
        "name = PrefabCrystal\n"
        "parent = 1\n"
        "transform.pos = 0, 1.05, 0\n"
        "transform.rot = 0, 0, 0\n"
        "transform.scale = 0.55, 0.75, 0.55\n"
        "mesh.kind = Pyramid\n"
        "mesh.color = 0.24, 0.88, 1.0, 1.0\n"
        "mesh.rimColor = 0.75, 0.96, 1.0, 0.65\n"
        "mesh.rimPower = 2.0\n"
        "mesh.visible = true\n"
        "mesh.spinSpeed = 1.8\n"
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
        std::vector<aru::engine::ContactEvent>  contact_events{};
        std::vector<aru::engine::EntityId>      hud_hits{};
        std::vector<aru::engine::EntityId>      stress_entities{};
        std::vector<aru::engine::EntityId>      spawned_prefab_entities{};
        aru::engine::SpatialGrid                broadphase{4.0f};
        aru::engine::ContactTracker             contact_tracker{};
        aru::engine::EventBus                   event_bus{};
        aru::engine::Prefab                     monument_prefab{};
        aru::audio::AudioEngineHandle           audio_engine{};
        aru::audio::AudioClipHandle             sfx_orb_clip{};
        aru::audio::AudioClipHandle             sfx_hazard_clip{};
        aru::audio::AudioClipHandle             sfx_prefab_clip{};
        aru::audio::AudioClipHandle             bgm_clip{};
        aru::audio::AudioVoiceHandle            bgm_voice{};
        aru::renderer::ParticleSystem           particles{2048u};
        aru::renderer::PostFxSettings           postfx_settings{};
        aru::render3d::AnimationPlayer          artifact_anim_player{};
        std::vector<aru::math::Mat4>            artifact_global_mats{};
        std::vector<aru::math::Mat4>            artifact_skin_mats{};
        aru::render3d::MeshData                 artifact_skinned_scratch{};
        aru::engine::CameraFollowRig3D          camera_rig{};
        aru::math::Vec3                         player_velocity{};
        aru::math::Vec3                         orbit_base_target{0.0f, 0.4f, 0.0f};
        bool                                    camera_follow_enabled{true};
        double                                  sim_elapsed{0.0};
        double                                  last_title_elapsed{-1.0};
        uint32_t                                score{0u};
        uint32_t                                best_score{0u};
        uint32_t                                player_hp{arena_max_player_hp};
        float                                   invuln_timer{0.0f};
        uint32_t                                wave{1u};
        uint32_t                                wave_orbs{0u};
        uint32_t                                combo{1u};
        float                                   combo_timer{0.0f};
        float                                   firework_timer{0.0f};
        ArenaGamePhase                          game_phase{ArenaGamePhase::Playing};
        uint32_t                                hazard_hits{0u};
        uint32_t                                raycast_hits{0u};
        uint32_t                                orb_collections{0u};
        uint32_t                                solid_resolutions{0u};
        uint32_t                                contact_enter_count{0u};
        uint32_t                                contact_exit_count{0u};
        uint32_t                                prefabs_spawned{0u};
        uint32_t                                events_handled{0u};
        uint32_t                                last_slide_iterations{0u};
        uint32_t                                last_meshes_rendered{0u};
        uint32_t                                last_shadow_draws{0u};
        uint32_t                                last_particles_rendered{0u};
        uint32_t                                last_postfx_draws{0u};
        uint32_t                                last_sprites_rendered{0u};
        uint32_t                                frames_completed{0u};
        uint32_t                                recreate_count{0u};
        std::string                             last_picked_name{"None"};
        std::string                             last_title{};
        aru::render2d::SpriteAnimator           hud_coin_animator{};
        uint32_t                                hud_coin_initial_frame{12u};
        bool                                    hud_reset_hovered{false};
        bool                                    bgm_paused{false};
        bool                                    bgm_loaded{false};
        bool                                    stress_mode{false};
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
        const auto muted  = state.audio_engine && state.audio_engine->isMuted();
        const auto bgm_st = !state.bgm_loaded ? "None" : (state.bgm_paused ? "Paused" : "Playing");
        auto perf_str = std::string{};
        if (state.resources != nullptr && state.resources->frame_profiler_owner) {
            const auto& snap = state.resources->frame_profiler_owner->lastSnapshot();
            perf_str = std::format(" | CPU:{:.2f}ms GPU:{:.2f}ms", snap.smoothed_cpu_ms, snap.smoothed_gpu_ms);
        }
        auto phase_banner = std::string{};
        if (state.game_phase == ArenaGamePhase::Victory) {
            phase_banner = " | [VICTORY! R:Replay]";
        }
        else if (state.game_phase == ArenaGamePhase::GameOver) {
            phase_banner = " | [GAME OVER! R:Retry]";
        }
        auto title = std::string{"Arunimesta Phase 11C Showcase | Wave:"} + std::to_string(state.wave) + "/" + std::to_string(arena_max_waves) +
                     " HP:" + std::to_string(state.player_hp) + "/" + std::to_string(arena_max_player_hp) +
                     " x" + std::to_string(state.combo) +
                     " Score:" + std::to_string(state.score) + " (Best:" + std::to_string(state.best_score) + ")" +
                     phase_banner +
                     perf_str +
                     " | [V]Cam:" + (state.camera_follow_enabled ? "Follow" : "Orbit") +
                     " [O]FX:" + (state.postfx_settings.enabled ? "On" : "Off") +
                     " [K]Bloom:" + (state.postfx_settings.bloom_enabled ? "On" : "Off") +
                     " [F]FXAA:" + (state.postfx_settings.fxaa_enabled ? "On" : "Off") +
                     " [F3]Prof" +
                     " | BGM:" + bgm_st +
                     " [M]Mute:" + (muted ? "On" : "Off") +
                     " [P]Prefab:" + std::to_string(state.prefabs_spawned) +
                     " [G]Stress:" + (state.stress_mode ? "On" : "Off") +
                     (state.hud_reset_hovered ? " | [Click Badge=Reset]" : " | WASD+Space R:Reset");
        if (title != state.last_title) {
            state.last_title = title;
            static_cast<void>(state.window->setTitle(title));
        }
    }

    void onArenaOrbEvent(const ArenaOrbCollectedEvent& ev, void* user_data) {
        auto* state = static_cast<ArenaAppState*>(user_data);
        if (state != nullptr) {
            ++state->events_handled;
            state->camera_rig.shake.addTrauma(0.16f);
            if (state->scene != nullptr) {
                const auto pos = state->scene->worldPosition(ev.orb_entity);
                static_cast<void>(state->particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position        = pos,
                    .position_jitter = {0.2f, 0.2f, 0.2f},
                    .velocity_min    = {-3.0f, 1.5f, -3.0f},
                    .velocity_max    = {3.0f, 5.2f, 3.0f},
                    .gravity         = {0.0f, -8.5f, 0.0f},
                    .drag            = 0.8f,
                    .color_start     = {1.0f, 0.92f, 0.35f, 1.0f},
                    .color_end       = {1.0f, 0.55f, 0.08f, 0.0f},
                    .size_start      = 0.42f,
                    .size_end        = 0.06f,
                    .lifetime_min    = 0.35f,
                    .lifetime_max    = 0.72f,
                    .shape           = aru::renderer::ParticleShape::Spark,
                    .additive        = true
                }, 28u));
                if (state->audio_engine && state->sfx_orb_clip.isValid() && !state->smoke_mode) {
                    static_cast<void>(state->audio_engine->play(state->sfx_orb_clip, aru::audio::AudioPlayDesc{
                        .volume   = 0.75f,
                        .pitch    = 1.0f,
                        .spatial  = true,
                        .position = pos
                    }));
                }
            }
        }
    }

    void onArenaHazardEvent(const ArenaHazardHitEvent& ev, void* user_data) {
        auto* state = static_cast<ArenaAppState*>(user_data);
        if (state != nullptr) {
            ++state->events_handled;
            state->camera_rig.shake.addTrauma(0.75f);
            if (state->scene != nullptr) {
                const auto pos = state->scene->worldPosition(ev.hazard_entity);
                static_cast<void>(state->particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position        = pos,
                    .position_jitter = {0.25f, 0.2f, 0.25f},
                    .velocity_min    = {-4.2f, 1.8f, -4.2f},
                    .velocity_max    = {4.2f, 5.6f, 4.2f},
                    .gravity         = {0.0f, -9.5f, 0.0f},
                    .drag            = 0.6f,
                    .color_start     = {1.0f, 0.36f, 0.18f, 1.0f},
                    .color_end       = {0.85f, 0.08f, 0.04f, 0.0f},
                    .size_start      = 0.48f,
                    .size_end        = 0.08f,
                    .lifetime_min    = 0.32f,
                    .lifetime_max    = 0.68f,
                    .shape           = aru::renderer::ParticleShape::Spark,
                    .additive        = true
                }, 32u));
                if (state->audio_engine && state->sfx_hazard_clip.isValid() && !state->smoke_mode) {
                    static_cast<void>(state->audio_engine->play(state->sfx_hazard_clip, aru::audio::AudioPlayDesc{
                        .volume   = 0.85f,
                        .pitch    = 1.0f,
                        .spatial  = true,
                        .position = pos
                    }));
                }
            }
        }
    }

    void onArenaPrefabEvent(const ArenaPrefabSpawnedEvent& ev, void* user_data) {
        auto* state = static_cast<ArenaAppState*>(user_data);
        if (state != nullptr) {
            ++state->events_handled;
            state->camera_rig.shake.addTrauma(0.32f);
            if (state->scene != nullptr) {
                const auto pos = state->scene->worldPosition(ev.root_entity);
                static_cast<void>(state->particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position        = {pos.x, pos.y + 0.7f, pos.z},
                    .position_jitter = {0.35f, 0.3f, 0.35f},
                    .velocity_min    = {-2.6f, 1.2f, -2.6f},
                    .velocity_max    = {2.6f, 4.4f, 2.6f},
                    .gravity         = {0.0f, -4.0f, 0.0f},
                    .drag            = 1.0f,
                    .color_start     = {0.35f, 0.96f, 1.0f, 1.0f},
                    .color_end       = {0.15f, 0.45f, 1.0f, 0.0f},
                    .size_start      = 0.40f,
                    .size_end        = 0.05f,
                    .lifetime_min    = 0.40f,
                    .lifetime_max    = 0.85f,
                    .shape           = aru::renderer::ParticleShape::SoftCircle,
                    .additive        = true
                }, 24u));
                if (state->audio_engine && state->sfx_prefab_clip.isValid() && !state->smoke_mode) {
                    static_cast<void>(state->audio_engine->play(state->sfx_prefab_clip, aru::audio::AudioPlayDesc{
                        .volume   = 0.75f,
                        .pitch    = 1.0f,
                        .spatial  = true,
                        .position = pos
                    }));
                }
            }
        }
    }

    void onArenaWaveEvent(const ArenaWaveAdvancedEvent&, void* user_data) {
        auto* state = static_cast<ArenaAppState*>(user_data);
        if (state != nullptr) {
            ++state->events_handled;
            state->camera_rig.shake.addTrauma(0.40f);
            const auto spire_top = aru::math::Vec3{0.0f, 1.85f, -3.5f};
            static_cast<void>(state->particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                .position        = spire_top,
                .position_jitter = {0.45f, 0.30f, 0.45f},
                .velocity_min    = {-4.5f, 2.5f, -4.5f},
                .velocity_max    = {4.5f, 6.8f, 4.5f},
                .gravity         = {0.0f, -6.5f, 0.0f},
                .drag            = 0.7f,
                .color_start     = {0.45f, 0.98f, 1.0f, 1.0f},
                .color_end       = {1.0f, 0.85f, 0.25f, 0.0f},
                .size_start      = 0.48f,
                .size_end        = 0.06f,
                .lifetime_min    = 0.45f,
                .lifetime_max    = 0.95f,
                .shape           = aru::renderer::ParticleShape::Spark,
                .additive        = true
            }, 40u));
            if (state->audio_engine && state->sfx_orb_clip.isValid() && !state->smoke_mode) {
                static_cast<void>(state->audio_engine->play(state->sfx_orb_clip, aru::audio::AudioPlayDesc{
                    .volume   = 0.90f,
                    .pitch    = 1.25f,
                    .spatial  = true,
                    .position = spire_top
                }));
            }
        }
    }

    void spawnArenaMonumentPrefab(ArenaAppState& state, const aru::math::Vec3& position) {
        if (state.scene == nullptr || state.monument_prefab.empty()) {
            return;
        }
        const auto name_prefix = std::string{"Mon"} + std::to_string(state.prefabs_spawned + 1u) + "_";
        const auto inst_res    = aru::engine::instantiatePrefab(*state.scene, state.monument_prefab, aru::engine::PrefabInstantiateDesc{
            .position_offset  = position,
            .rotation_offset  = {0.0f, static_cast<float>(state.prefabs_spawned) * 0.55f, 0.0f},
            .scale_multiplier = {1.0f, 1.0f, 1.0f},
            .name_prefix      = name_prefix,
            .include_behavior = false
        });
        if (!inst_res.has_value()) {
            aru::base::logError("Sandbox", "Failed to instantiate monument prefab: {}", inst_res.error().format());
            return;
        }
        for (const auto e : inst_res->spawned_entities) {
            state.spawned_prefab_entities.push_back(e);
        }
        ++state.prefabs_spawned;
        state.broadphase.rebuild(*state.scene);
        state.event_bus.publish(ArenaPrefabSpawnedEvent{
            .root_entity  = inst_res->root_entity,
            .entity_count = static_cast<uint32_t>(inst_res->spawned_entities.size())
        });
        updateArenaWindowTitle(state);
    }

    void toggleArenaStressColliders(ArenaAppState& state) {
        if (state.scene == nullptr) {
            return;
        }
        auto& scene = *state.scene;
        if (state.stress_mode) {
            for (const auto e : state.stress_entities) {
                if (scene.isAlive(e)) {
                    static_cast<void>(scene.destroyEntity(e));
                }
            }
            state.stress_entities.clear();
            state.stress_mode = false;
            state.broadphase.rebuild(scene);
            updateArenaWindowTitle(state);
            return;
        }

        constexpr auto per_ring   = uint32_t{60u};
        constexpr auto ring_count = uint32_t{2u};
        constexpr auto two_pi     = 6.2831853f;
        state.stress_entities.reserve(per_ring * ring_count);

        for (auto ring = uint32_t{0u}; ring < ring_count; ++ring) {
            const auto radius = (ring == 0u) ? 7.6f : 9.4f;
            for (auto i = uint32_t{0u}; i < per_ring; ++i) {
                const auto angle   = two_pi * (static_cast<float>(i) / static_cast<float>(per_ring));
                const auto px      = std::cos(angle) * radius;
                const auto pz      = std::sin(angle) * radius;
                const auto is_box  = ((i + ring) & 1u) == 0u;
                const auto ent     = scene.createEntity(is_box ? "StressBox" : "StressSphere");
                auto*      tr      = scene.transforms().get(ent);
                tr->position       = {px, 0.35f, pz};
                tr->scale          = is_box ? aru::math::Vec3{0.40f, 0.65f, 0.40f} : aru::math::Vec3{0.42f, 0.42f, 0.42f};
                static_cast<void>(scene.addMeshRenderer(ent, aru::engine::MeshRendererComponent{
                    .mesh_kind = is_box ? aru::engine::PrimitiveMeshKind::Cube : aru::engine::PrimitiveMeshKind::Sphere,
                    .color     = (ring == 0u) ? aru::math::Vec4{0.35f, 0.72f, 0.96f, 1.0f} : aru::math::Vec4{0.82f, 0.56f, 0.98f, 1.0f},
                    .rim_color = {0.9f, 0.95f, 1.0f, 0.35f},
                    .rim_power = 2.0f,
                    .visible   = true
                }));
                static_cast<void>(scene.emplace<aru::engine::ColliderComponent>(ent, aru::engine::ColliderComponent{
                    .shape        = is_box ? aru::engine::ColliderShape::Aabb3D : aru::engine::ColliderShape::Sphere3D,
                    .half_extents = {0.5f, 0.5f, 0.5f},
                    .radius       = 0.5f,
                    .layer_mask   = arena_layer_solid,
                    .collide_mask = arena_layer_player,
                    .is_trigger   = false,
                    .enabled      = true
                }));
                state.stress_entities.push_back(ent);
            }
        }
        state.stress_mode = true;
        state.broadphase.rebuild(scene);
        updateArenaWindowTitle(state);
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

        state.score               = 0u;
        state.player_hp           = arena_max_player_hp;
        state.invuln_timer        = 0.0f;
        state.wave                = 1u;
        state.wave_orbs           = 0u;
        state.combo               = 1u;
        state.combo_timer         = 0.0f;
        state.firework_timer      = 0.0f;
        state.game_phase          = ArenaGamePhase::Playing;
        state.hazard_hits         = 0u;
        state.contact_enter_count = 0u;
        state.contact_exit_count  = 0u;
        state.prefabs_spawned     = 0u;
        state.events_handled      = 0u;
        state.last_picked_name    = "None";
        state.hud_reset_hovered   = false;
        state.stress_mode         = false;
        state.stress_entities.clear();
        state.spawned_prefab_entities.clear();
        state.contact_tracker.clear();
        state.event_bus.clearAll();
        state.particles.clear();
        state.player_velocity   = {};
        state.orbit_base_target = {0.0f, 0.4f, 0.0f};
        state.camera_rig.reset({0.0f, 0.50f, 0.0f});
        state.artifact_anim_player.play(0u, true, true);
        state.broadphase.rebuild(scene);
        state.sim_elapsed = 0.0;
        state.hud_coin_animator.play(demo2d_coin_clip, true);
        state.hud_coin_initial_frame = state.hud_coin_animator.current_frame;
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
        static_cast<void>(state->hud_coin_animator.update(fixed_dt));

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

        // 1. Rebuild SpatialGrid broadphase & move player with moveAndSlide3D.
        state->invuln_timer = std::max(0.0f, state->invuln_timer - fixed_dt);
        if (state->combo_timer > 0.0f) {
            state->combo_timer = std::max(0.0f, state->combo_timer - fixed_dt);
            if (state->combo_timer <= 0.0f) {
                state->combo = 1u;
            }
        }
        if (state->game_phase == ArenaGamePhase::Victory) {
            state->firework_timer -= fixed_dt;
            if (state->firework_timer <= 0.0f) {
                state->firework_timer = 0.65f;
                static_cast<void>(state->particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position        = {0.0f, 1.85f, -3.5f},
                    .position_jitter = {1.1f, 0.45f, 1.1f},
                    .velocity_min    = {-3.8f, 2.2f, -3.8f},
                    .velocity_max    = {3.8f, 6.2f, 3.8f},
                    .gravity         = {0.0f, -6.0f, 0.0f},
                    .drag            = 0.7f,
                    .color_start     = {1.0f, 0.94f, 0.35f, 1.0f},
                    .color_end       = {0.35f, 0.95f, 1.0f, 0.0f},
                    .size_start      = 0.46f,
                    .size_end        = 0.05f,
                    .lifetime_min    = 0.45f,
                    .lifetime_max    = 0.90f,
                    .shape           = aru::renderer::ParticleShape::Spark,
                    .additive        = true
                }, 32u));
            }
        }

        state->broadphase.rebuild(scene);
        auto* player_tr   = scene.transforms().get(state->player_entity);
        auto* player_comp = scene.get<ArenaPlayerComponent>(state->player_entity);
        if (player_tr != nullptr && player_comp != nullptr && state->game_phase != ArenaGamePhase::GameOver) {
            const auto speed   = dash ? player_comp->dash_speed : player_comp->move_speed;
            auto       desired = wish_dir * (speed * fixed_dt);
            if (player_comp->knockback_timer > 0.0f) {
                desired += player_comp->knockback_vel * fixed_dt;
                player_comp->knockback_timer = std::max(0.0f, player_comp->knockback_timer - fixed_dt);
                player_comp->knockback_vel *= 0.88f;
            }
            desired.y = 0.0f;
            const auto slide_res         = aru::engine::moveAndSlide3D(scene, state->player_entity, desired, 4u, 0.008f, &state->broadphase);
            state->last_slide_iterations = slide_res.slide_iterations;
            state->player_velocity       = (fixed_dt > 1.0e-5f) ? (slide_res.applied_motion / fixed_dt) : aru::math::Vec3{};
            if (slide_res.hit_wall) {
                ++state->solid_resolutions;
            }
            player_tr->position.y = 0.50f;
            if (aru::math::lengthSquared(wish_dir) > 0.1f) {
                if (dash) {
                    static_cast<void>(state->particles.emitStream(aru::renderer::ParticleEmitterDesc{
                        .position        = {player_tr->position.x, 0.28f, player_tr->position.z},
                        .position_jitter = {0.16f, 0.12f, 0.16f},
                        .velocity_min    = {-wish_dir.x * 2.5f - 0.8f, 0.4f, -wish_dir.z * 2.5f - 0.8f},
                        .velocity_max    = {-wish_dir.x * 1.2f + 0.8f, 1.8f, -wish_dir.z * 1.2f + 0.8f},
                        .gravity         = {0.0f, -2.5f, 0.0f},
                        .drag            = 1.2f,
                        .color_start     = {0.45f, 0.96f, 1.0f, 0.95f},
                        .color_end       = {0.20f, 0.55f, 1.0f, 0.0f},
                        .size_start      = 0.30f,
                        .size_end        = 0.04f,
                        .lifetime_min    = 0.18f,
                        .lifetime_max    = 0.38f,
                        .emit_rate       = 45.0f,
                        .shape           = aru::renderer::ParticleShape::Spark,
                        .additive        = true
                    }, fixed_dt));
                }
                else {
                    static_cast<void>(state->particles.emitStream(aru::renderer::ParticleEmitterDesc{
                        .position        = {player_tr->position.x, 0.14f, player_tr->position.z},
                        .position_jitter = {0.18f, 0.04f, 0.18f},
                        .velocity_min    = {-0.6f, 0.25f, -0.6f},
                        .velocity_max    = {0.6f, 0.85f, 0.6f},
                        .gravity         = {0.0f, 0.2f, 0.0f},
                        .drag            = 1.8f,
                        .color_start     = {0.82f, 0.80f, 0.74f, 0.42f},
                        .color_end       = {0.72f, 0.72f, 0.70f, 0.0f},
                        .size_start      = 0.20f,
                        .size_end        = 0.42f,
                        .softness        = 0.85f,
                        .lifetime_min    = 0.28f,
                        .lifetime_max    = 0.52f,
                        .emit_rate       = 14.0f,
                        .shape           = aru::renderer::ParticleShape::SoftCircle,
                        .additive        = false
                    }, fixed_dt));
                }
            }
        }
        state->particles.update(fixed_dt);
        if (state->materials != nullptr && !state->materials->artifact_gltf_cpu.animations.empty()) {
            const auto& clip = state->materials->artifact_gltf_cpu.animations[0];
            static_cast<void>(state->artifact_anim_player.update(fixed_dt, clip.duration));
        }
        if (state->camera_follow_enabled && player_tr != nullptr) {
            state->camera_rig.update(state->camera, player_tr->position, state->player_velocity, fixed_dt);
        }
        else {
            const auto shake_sample = state->camera_rig.shake.update(fixed_dt);
            state->camera.target    = state->orbit_base_target + shake_sample.offset;
        }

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

        // 3. Broadphase overlap collection + ContactTracker Enter/Stay/Exit events.
        state->broadphase.rebuild(scene);
        static_cast<void>(state->broadphase.collectOverlaps(state->overlap_pairs));
        static_cast<void>(state->contact_tracker.update(state->overlap_pairs, state->contact_events));
        auto hud_dirty = false;
        if (player_tr != nullptr && player_comp != nullptr) {
            for (const auto& ev : state->contact_events) {
                if (ev.kind == aru::engine::ContactEventKind::Enter) {
                    ++state->contact_enter_count;
                }
                else if (ev.kind == aru::engine::ContactEventKind::Exit) {
                    ++state->contact_exit_count;
                    continue;
                }

                const auto& pair       = ev.pair;
                const auto a_is_player = (pair.entity_a == state->player_entity);
                const auto b_is_player = (pair.entity_b == state->player_entity);
                if ((!a_is_player && !b_is_player) || !pair.is_trigger) {
                    continue;
                }
                const auto other         = a_is_player ? pair.entity_b : pair.entity_a;
                const auto away_from_oth = a_is_player ? -pair.normal : pair.normal;

                if (auto* orb = scene.get<ArenaOrbComponent>(other)) {
                    if (state->game_phase != ArenaGamePhase::GameOver) {
                        const auto gained = orb->points * state->combo;
                        state->score += gained;
                        state->best_score = std::max(state->best_score, state->score);
                        state->combo      = std::min(state->combo + 1u, 4u);
                        state->combo_timer = 4.0f;
                        ++state->orb_collections;
                        state->event_bus.publish(ArenaOrbCollectedEvent{.orb_entity = other, .points = gained});
                        orb->spawn_slot = (orb->spawn_slot + 3u) % static_cast<uint32_t>(arena_orb_slots.size());
                        if (auto* orb_tr = scene.transforms().get(other)) {
                            const auto next_slot = arena_orb_slots[orb->spawn_slot];
                            orb_tr->position     = {next_slot.x, orb->base_y, next_slot.z};
                        }
                        triggerFlash(scene, state->player_entity, {0.30f, 1.0f, 0.45f, 1.0f}, 0.25f);
                        if (state->game_phase == ArenaGamePhase::Playing) {
                            ++state->wave_orbs;
                            if (state->wave_orbs >= arena_orbs_per_wave) {
                                state->wave_orbs = 0u;
                                if (state->wave >= arena_max_waves) {
                                    state->game_phase     = ArenaGamePhase::Victory;
                                    state->firework_timer = 0.05f;
                                    state->event_bus.publish(ArenaWaveAdvancedEvent{.wave = state->wave, .score = state->score});
                                }
                                else {
                                    ++state->wave;
                                    state->player_hp = std::min(state->player_hp + 1u, arena_max_player_hp);
                                    scene.forEach<ArenaHazardComponent>([](aru::engine::EntityId, ArenaHazardComponent& h) {
                                        h.angular_speed *= 1.12f;
                                    });
                                    if (state->prefabs_spawned < 6u) {
                                        const auto ang = static_cast<float>(state->wave) * 1.15f;
                                        spawnArenaMonumentPrefab(*state, {std::cos(ang) * 3.8f, 0.0f, std::sin(ang) * 3.8f});
                                    }
                                    state->event_bus.publish(ArenaWaveAdvancedEvent{.wave = state->wave, .score = state->score});
                                }
                            }
                        }
                        hud_dirty = true;
                    }
                }
                else if (scene.has<ArenaHazardComponent>(other) && player_comp->knockback_timer <= 0.0f &&
                         state->invuln_timer <= 0.0f && state->game_phase == ArenaGamePhase::Playing) {
                    ++state->hazard_hits;
                    state->combo        = 1u;
                    state->combo_timer  = 0.0f;
                    state->invuln_timer = 1.2f;
                    if (state->player_hp > 0u) {
                        --state->player_hp;
                    }
                    if (state->player_hp == 0u) {
                        state->game_phase = ArenaGamePhase::GameOver;
                    }
                    state->event_bus.publish(ArenaHazardHitEvent{.hazard_entity = other});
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

        state->event_bus.clearAll();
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
        if (input.isKeyPressed(aru::windowing::KeyCode::O)) {
            state->postfx_settings.enabled = !state->postfx_settings.enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::K)) {
            state->postfx_settings.bloom_enabled = !state->postfx_settings.bloom_enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::F)) {
            state->postfx_settings.fxaa_enabled = !state->postfx_settings.fxaa_enabled;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::F3) && state->resources != nullptr && state->resources->frame_profiler_owner) {
            const auto& snap = state->resources->frame_profiler_owner->lastSnapshot();
            aru::base::logInfo("Profiler", "Frame total CPU={:.3f}ms GPU={:.3f}ms (gpuValid={})", snap.total_cpu_ms, snap.total_gpu_ms, snap.gpu_timing_valid);
            for (const auto& p : snap.passes) {
                aru::base::logInfo("Profiler", "  Pass '{}': CPU={:.3f}ms GPU={:.3f}ms draws={}", p.name, p.cpu_time_ms, p.gpu_time_ms, p.draw_calls);
            }
        }
        if (state->sim_elapsed - state->last_title_elapsed >= 0.25) {
            state->last_title_elapsed = state->sim_elapsed;
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::G)) {
            toggleArenaStressColliders(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::V)) {
            state->camera_follow_enabled = !state->camera_follow_enabled;
            if (!state->camera_follow_enabled) {
                state->orbit_base_target = state->camera_rig.smoothed_target;
            }
            else if (const auto* ptr = state->scene->transforms().get(state->player_entity)) {
                state->camera_rig.reset(ptr->position);
            }
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::M) && state->audio_engine) {
            state->audio_engine->setMuted(!state->audio_engine->isMuted());
            updateArenaWindowTitle(*state);
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::N) && state->audio_engine && state->bgm_voice.isValid()) {
            state->bgm_paused = !state->bgm_paused;
            if (state->bgm_paused) {
                static_cast<void>(state->audio_engine->pauseVoice(state->bgm_voice));
            }
            else {
                static_cast<void>(state->audio_engine->resumeVoice(state->bgm_voice));
            }
            updateArenaWindowTitle(*state);
        }
        if (state->audio_engine) {
            state->audio_engine->setListener(aru::audio::AudioListenerDesc{
                .position = state->camera.position(),
                .forward  = state->camera.forward(),
                .up       = state->camera.up()
            });
            state->audio_engine->update();
        }
        if (input.isKeyPressed(aru::windowing::KeyCode::P)) {
            const auto angle  = static_cast<float>(state->prefabs_spawned) * 0.95f;
            const auto radius = 2.6f + 0.55f * static_cast<float>(state->prefabs_spawned % 4u);
            auto       base_p = aru::math::Vec3{std::cos(angle) * radius, 0.0f, std::sin(angle) * radius};
            if (const auto* ptr = state->scene->transforms().get(state->player_entity)) {
                if (aru::math::lengthSquared(ptr->position) > 0.25f) {
                    const auto cam_f = state->camera.forward();
                    const auto flat  = aru::math::normalize(aru::math::Vec3{cam_f.x, 0.0f, cam_f.z});
                    base_p           = {ptr->position.x + flat.x * 2.2f, 0.0f, ptr->position.z + flat.z * 2.2f};
                }
            }
            spawnArenaMonumentPrefab(*state, base_p);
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
            const auto  slot       = state->frameState->slot;
            const auto& cpu_asset  = state->materials->artifact_gltf_cpu;
            const auto& gpu_asset  = state->materials->artifact_gltf;
            const auto  t          = static_cast<float>(state->sim_elapsed);
            const auto  root_xform = aru::math::Mat4::translate({0.0f, 0.0f, -3.5f}) *
                                     aru::math::Mat4::rotateY(t * 0.55f);

            const auto has_anim_skin = (!cpu_asset.skeletons.empty() && !cpu_asset.animations.empty());
            if (has_anim_skin && state->frameState->slot_timeline_values[slot] > 0u) {
                static_cast<void>(state->frameTimeline->wait(state->frameState->slot_timeline_values[slot]));
            }
            if (has_anim_skin) {
                const auto& clip = cpu_asset.animations[0];
                const auto  skel_idx = std::min<size_t>(clip.skeleton_index, cpu_asset.skeletons.size() - 1u);
                aru::render3d::evaluateSkeletonPose(
                    cpu_asset.skeletons[skel_idx],
                    &clip,
                    state->artifact_anim_player.time_seconds,
                    state->artifact_global_mats,
                    state->artifact_skin_mats
                );
            }

            for (auto pi = size_t{0u}; pi < gpu_asset.primitives.size(); ++pi) {
                const auto& prim = gpu_asset.primitives[pi];
                auto        desc = aru::render3d::MeshDrawDesc{};
                desc.model_matrix = root_xform * prim.node_matrix;
                if (prim.material_index < gpu_asset.materials.size()) {
                    const auto& mat      = gpu_asset.materials[prim.material_index];
                    desc.base_color      = mat.base_color_factor;
                    desc.roughness       = mat.roughness_factor;
                    desc.metallic        = mat.metallic_factor;
                    desc.normal_strength = mat.normal_scale;
                    if (state->textures_enabled) {
                        if (mat.albedo_image_index < gpu_asset.textures.size() &&
                            gpu_asset.textures[mat.albedo_image_index].isValid()) {
                            desc.albedo_texture_index = gpu_asset.textures[mat.albedo_image_index].bindless_index;
                        }
                        if (mat.normal_image_index < gpu_asset.textures.size() &&
                            gpu_asset.textures[mat.normal_image_index].isValid()) {
                            desc.normal_texture_index = gpu_asset.textures[mat.normal_image_index].bindless_index;
                        }
                        if (mat.roughness_image_index < gpu_asset.textures.size() &&
                            gpu_asset.textures[mat.roughness_image_index].isValid()) {
                            desc.roughness_texture_index = gpu_asset.textures[mat.roughness_image_index].bindless_index;
                        }
                    }
                    desc.rim_color = {0.75f, 0.96f, 1.0f, 0.70f};
                    desc.rim_power = 2.0f;
                }

                const aru::render3d::GpuMesh* draw_mesh = &prim.mesh;
                if (pi < state->materials->artifact_skinned_meshes.size() &&
                    pi < cpu_asset.primitives.size() &&
                    state->materials->artifact_skinned_meshes[pi][slot].isValid() &&
                    has_anim_skin) {
                    const auto& cpu_prim = cpu_asset.primitives[pi];
                    aru::render3d::applySkinningToMesh(
                        cpu_prim.mesh,
                        cpu_prim.skin_weights,
                        state->artifact_skin_mats,
                        state->artifact_skinned_scratch
                    );
                    if (aru::render3d::updateDynamicMeshVertices(
                            *state->device,
                            state->materials->artifact_skinned_meshes[pi][slot],
                            state->artifact_skinned_scratch.vertices
                        ).has_value()) {
                        draw_mesh = &state->materials->artifact_skinned_meshes[pi][slot];
                    }
                }
                extra_draws.push_back(ArenaExtraDraw{.mesh = draw_mesh, .draw_desc = desc});
            }
        }

        auto extra_sprites = std::array<aru::render2d::SpriteDesc, 9>{};
        auto extra_sp_count = size_t{0u};
        const auto ext      = state->swapchain->extent();
        const auto half_w   = static_cast<float>(ext.width) * 0.5f;
        const auto half_h   = static_cast<float>(ext.height) * 0.5f;
        if (state->materials != nullptr && state->materials->sprite_sheet_tex.isValid()) {
            const auto bar_w = 48.0f + static_cast<float>(std::min(state->score, 200u)) * 1.3f;
            const auto uv    = state->hud_coin_animator.currentUv(demo2d_atlas);
            extra_sprites[extra_sp_count++] = aru::render2d::SpriteDesc{
                .position               = {-half_w + 80.0f + bar_w + 26.0f, half_h - 42.0f},
                .size                   = {32.0f, 32.0f},
                .origin                 = {0.5f, 0.5f},
                .rotation_radians       = 0.0f,
                .uv_min                 = uv.uv_min,
                .uv_max                 = uv.uv_max,
                .color                  = {1.0f, 1.0f, 1.0f, 1.0f},
                .bindless_texture_index = state->materials->sprite_sheet_tex.bindless_index,
                .sort_layer             = 10.0f
            };
        }
        // 3 HP pips + 5 Wave pips below score bar (zero extra draw calls).
        for (auto i = uint32_t{0u}; i < arena_max_player_hp; ++i) {
            const auto alive = (i < state->player_hp);
            extra_sprites[extra_sp_count++] = aru::render2d::SpriteDesc{
                .position               = {-half_w + 90.0f + static_cast<float>(i) * 26.0f, half_h - 68.0f},
                .size                   = {20.0f, 12.0f},
                .origin                 = {0.5f, 0.5f},
                .color                  = alive ? aru::math::Vec4{0.25f, 0.96f, 0.62f, 0.96f} : aru::math::Vec4{0.38f, 0.14f, 0.16f, 0.60f},
                .bindless_texture_index = 0u,
                .sort_layer             = 10.0f
            };
        }
        for (auto i = uint32_t{0u}; i < arena_max_waves; ++i) {
            const auto reached = (i < state->wave);
            extra_sprites[extra_sp_count++] = aru::render2d::SpriteDesc{
                .position               = {-half_w + 188.0f + static_cast<float>(i) * 18.0f, half_h - 68.0f},
                .size                   = {13.0f, 12.0f},
                .origin                 = {0.5f, 0.5f},
                .color                  = reached ? aru::math::Vec4{1.0f, 0.84f, 0.24f, 0.96f} : aru::math::Vec4{0.24f, 0.28f, 0.36f, 0.65f},
                .bindless_texture_index = 0u,
                .sort_layer             = 10.0f
            };
        }
        const auto extra_sp_span = std::span<const aru::render2d::SpriteDesc>{extra_sprites.data(), extra_sp_count};

        const auto prev_next_timeline = state->frameState->next_timeline_value;
        auto       meshes_rendered    = uint32_t{0u};
        auto       shadow_draws       = uint32_t{0u};
        auto       particles_rendered = uint32_t{0u};
        auto       postfx_draws       = uint32_t{0u};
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
            extra_draws,
            extra_sp_span,
            &state->particles,
            &particles_rendered,
            &state->postfx_settings,
            &postfx_draws
        );
        if (outcome == FrameOutcome::Failed) {
            return base::makeUnexpected(base::ErrorCode::GraphicsFailure, "Arena frame rendering failed.");
        }
        if (state->frameState->next_timeline_value > prev_next_timeline) {
            state->last_meshes_rendered    = meshes_rendered;
            state->last_shadow_draws       = shadow_draws;
            state->last_particles_rendered = particles_rendered;
            state->last_postfx_draws       = postfx_draws;
            state->last_sprites_rendered   = sprites_rendered;
            ++state->frames_completed;
        }
        return {};
    }

    [[nodiscard]] int runEcsArenaMode(bool smoke_mode, SceneRenderMode render_mode, std::string_view gltf_path = {}, std::string_view bgm_path = {}, uint32_t stress_frames = 0u) {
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

            const auto cache_path = (std::filesystem::temp_directory_path() / "arunimesta_pipeline_cache.bin").string();
            if (!smoke_mode) {
                if (const auto c_res = device.loadPipelineCacheFile(cache_path); !c_res.has_value()) {
                    base::logWarn("Sandbox", "Failed to load pipeline cache '{}': {}", cache_path, c_res.error().format());
                }
            }

            auto resources = SceneRuntimeResources{};
            if (!initSceneRuntimeResources(device, swapchain.format(), swapchain.extent(), resources, true)) {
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
            static_cast<void>(app_state.event_bus.subscribe<ArenaOrbCollectedEvent>(onArenaOrbEvent, &app_state));
            static_cast<void>(app_state.event_bus.subscribe<ArenaHazardHitEvent>(onArenaHazardEvent, &app_state));
            static_cast<void>(app_state.event_bus.subscribe<ArenaPrefabSpawnedEvent>(onArenaPrefabEvent, &app_state));
            static_cast<void>(app_state.event_bus.subscribe<ArenaWaveAdvancedEvent>(onArenaWaveEvent, &app_state));
            if (auto prefab_res = aru::engine::makePrefabFromText(arena_monument_prefab_arucsn, "CrystalMonument"); prefab_res.has_value()) {
                app_state.monument_prefab = std::move(*prefab_res);
            }
            else {
                base::logError("Sandbox", "Failed to parse monument prefab: {}", prefab_res.error().format());
                return 1;
            }

            // Initialize AudioEngine (Null in smoke mode, Auto/WASAPI in interactive mode).
            if (auto audio_res = aru::audio::createAudioEngine(aru::audio::AudioEngineDesc{
                    .backend       = smoke_mode ? aru::audio::AudioBackendMode::Null : aru::audio::AudioBackendMode::Auto,
                    .sample_rate   = 48000u,
                    .channels      = 2u,
                    .max_voices    = 32u,
                    .master_volume = 1.0f
                });
                audio_res.has_value()) {
                app_state.audio_engine = std::move(*audio_res);
                const auto orb_pcm     = makeOrbChimePcm();
                const auto haz_pcm     = makeHazardThudPcm();
                const auto pref_pcm    = makePrefabSpawnPcm();
                if (auto c = app_state.audio_engine->createPcmClip({.interleaved_samples = orb_pcm, .sample_rate = 48000u, .channels = 1u})) {
                    app_state.sfx_orb_clip = *c;
                }
                if (auto c = app_state.audio_engine->createPcmClip({.interleaved_samples = haz_pcm, .sample_rate = 48000u, .channels = 1u})) {
                    app_state.sfx_hazard_clip = *c;
                }
                if (auto c = app_state.audio_engine->createPcmClip({.interleaved_samples = pref_pcm, .sample_rate = 48000u, .channels = 1u})) {
                    app_state.sfx_prefab_clip = *c;
                }

                const auto resolved_bgm = resolveArenaBgmPath(bgm_path);
                if (!resolved_bgm.empty()) {
                    if (auto clip_res = app_state.audio_engine->loadClipFile(resolved_bgm, true); clip_res.has_value()) {
                        app_state.bgm_clip   = *clip_res;
                        app_state.bgm_loaded = true;
                        if (auto v_res = app_state.audio_engine->play(app_state.bgm_clip, aru::audio::AudioPlayDesc{
                                .volume  = 0.45f,
                                .loop    = true,
                                .spatial = false
                            });
                            v_res.has_value()) {
                            app_state.bgm_voice = *v_res;
                            if (!smoke_mode) {
                                base::logInfo("Sandbox", "Streaming BGM loaded: '{}'", resolved_bgm);
                            }
                        }
                    }
                    else {
                        base::logWarn("Sandbox", "Failed to load BGM '{}': {}", resolved_bgm, clip_res.error().format());
                    }
                }
                updateArenaWindowTitle(app_state);
            }
            else {
                base::logWarn("Sandbox", "AudioEngine init failed: {}", audio_res.error().format());
            }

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

            auto smoke_ray_ok        = false;
            auto smoke_hud_ok        = false;
            auto smoke_solid_ok      = false;
            auto smoke_slide_ok      = false;
            auto smoke_broadphase_ok = false;
            auto smoke_contact_ok    = false;
            auto smoke_eventbus_ok   = false;
            auto smoke_prefab_ok     = false;
            auto smoke_audio_ok      = false;
            auto smoke_anim_ok       = false;
            auto smoke_camrig_ok     = false;
            auto smoke_pak_ok        = false;
            auto warmup_alloc_count  = uint64_t{0u};
            auto warmup_alloc_bytes  = uint64_t{0u};
            auto end_alloc_count     = uint64_t{0u};
            auto end_alloc_bytes     = uint64_t{0u};
            auto stress_gpu_sum_ms   = 0.0;
            auto stress_gpu_max_ms   = 0.0;
            auto stress_gpu_samples  = uint32_t{0u};

            if (stress_frames > 0u) {
                app_state.smoke_mode = true;
                const auto rec_a     = std::max(10u, stress_frames / 3u);
                const auto rec_b     = std::max(rec_a + 10u, (stress_frames * 2u) / 3u);
                auto       retries   = uint32_t{0u};

                while (app_state.frames_completed < stress_frames) {
                    context.pollEvents();
                    app_state.latchedInput.clear();
                    const auto f = app_state.frames_completed;

                    // Simulated circular movement + dash.
                    const auto phase = (static_cast<float>(f) * 0.06f);
                    if (std::cos(phase) >= 0.0f) {
                        app_state.latchedInput.setKeyDown(win::KeyCode::D, true);
                    }
                    else {
                        app_state.latchedInput.setKeyDown(win::KeyCode::A, true);
                    }
                    if (std::sin(phase) >= 0.0f) {
                        app_state.latchedInput.setKeyDown(win::KeyCode::W, true);
                    }
                    else {
                        app_state.latchedInput.setKeyDown(win::KeyCode::S, true);
                    }
                    if ((f % 20u) < 5u) {
                        app_state.latchedInput.setKeyDown(win::KeyCode::Space, true);
                    }

                    // Toggle 120 stress colliders ON/OFF cyclically.
                    if ((f % 90u) == 30u && !app_state.stress_mode) {
                        toggleArenaStressColliders(app_state);
                    }
                    else if ((f % 90u) == 0u && f > 0u && app_state.stress_mode) {
                        toggleArenaStressColliders(app_state);
                    }

                    // Prefab spawn & destroy churn.
                    if ((f % 25u) == 10u) {
                        if (app_state.spawned_prefab_entities.size() >= 6u) {
                            for (const auto e : app_state.spawned_prefab_entities) {
                                if (scene.isAlive(e)) {
                                    static_cast<void>(scene.destroyEntity(e));
                                }
                            }
                            app_state.spawned_prefab_entities.clear();
                            app_state.prefabs_spawned = 0u;
                            app_state.broadphase.rebuild(scene);
                        }
                        const auto a = static_cast<float>(f) * 0.4f;
                        spawnArenaMonumentPrefab(app_state, {std::cos(a) * 3.2f, 0.0f, std::sin(a) * 3.2f});
                    }

                    // Particle burst churn.
                    if ((f % 15u) == 0u) {
                        static_cast<void>(app_state.particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                            .position     = {0.0f, 1.3f, 0.0f},
                            .velocity_min = {-2.5f, 1.0f, -2.5f},
                            .velocity_max = {2.5f, 4.0f, 2.5f},
                            .color_start  = {1.0f, 0.85f, 0.30f, 1.0f},
                            .color_end    = {0.20f, 0.85f, 1.0f, 0.0f},
                            .size_start   = 0.32f,
                            .size_end     = 0.05f,
                            .lifetime_min = 0.5f,
                            .lifetime_max = 1.0f,
                            .shape        = aru::renderer::ParticleShape::Spark,
                            .additive     = ((f % 30u) == 0u)
                        }, 16u));
                    }

                    // Toggle PostFX/Bloom/FXAA settings mid-run.
                    if ((f % 60u) == 20u) {
                        app_state.postfx_settings.bloom_enabled = !app_state.postfx_settings.bloom_enabled;
                    }
                    else if ((f % 60u) == 40u) {
                        app_state.postfx_settings.fxaa_enabled = !app_state.postfx_settings.fxaa_enabled;
                    }

                    // Trigger swapchain recreate + PostProcessor resize twice.
                    if ((f == rec_a && app_state.recreate_count == 0u) || (f == rec_b && app_state.recreate_count == 1u)) {
                        swapchain_desc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto rec_res = swapchain.recreate(swapchain_desc); !rec_res.has_value()) {
                            base::logError("StressTest", "Swapchain recreate failed at frame {}: {}", f, rec_res.error().format());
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

                    device.collectDeferredDestructions();
                    const auto before_frames = app_state.frames_completed;
                    const auto step_res      = step_app.step(1.0f / 60.0f);
                    if (!step_res.has_value()) {
                        base::logError("StressTest", "StepApp::step failed at frame {}: {}", f, step_res.error().format());
                        exit_code = 1;
                        break;
                    }
                    if (app_state.frames_completed == before_frames) {
                        if (++retries > 8u) {
                            base::logError("StressTest", "Exceeded frame retry limit at frame {}", f);
                            exit_code = 1;
                            break;
                        }
                    }
                    else {
                        retries = 0u;
                        if (resources.frame_profiler_owner) {
                            const auto& snap = resources.frame_profiler_owner->lastSnapshot();
                            if (snap.gpu_timing_valid && std::isfinite(snap.total_gpu_ms) && snap.total_gpu_ms >= 0.0) {
                                stress_gpu_sum_ms += snap.total_gpu_ms;
                                stress_gpu_max_ms = std::max(stress_gpu_max_ms, snap.total_gpu_ms);
                                ++stress_gpu_samples;
                            }
                        }
                        if (app_state.frames_completed == 15u) {
                            const auto w_stats = device.memoryStats();
                            warmup_alloc_count = w_stats.allocation_count;
                            warmup_alloc_bytes = w_stats.allocated_bytes;
                        }
                    }
                }
                const auto e_stats = device.memoryStats();
                end_alloc_count    = e_stats.allocation_count;
                end_alloc_bytes    = e_stats.allocated_bytes;
            }
            else if (smoke_mode) {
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
                const auto pillar_p = scene.transforms().get(app_state.pillar_entity)->position;
                ply_tr->position    = pillar_p;
                static_cast<void>(aru::engine::collectOverlaps(scene, app_state.overlap_pairs));
                for (const auto& pair : app_state.overlap_pairs) {
                    if (!pair.is_trigger &&
                        ((pair.entity_a == app_state.player_entity && pair.entity_b == app_state.pillar_entity) ||
                         (pair.entity_a == app_state.pillar_entity && pair.entity_b == app_state.player_entity))) {
                        smoke_solid_ok = true;
                        break;
                    }
                }

                // Verify moveAndSlide3D slides smoothly along PillarA without tunneling.
                ply_tr->position = {pillar_p.x - 1.5f, 0.50f, pillar_p.z};
                app_state.broadphase.rebuild(scene);
                const auto slide_test = aru::engine::moveAndSlide3D(scene, app_state.player_entity, {2.0f, 0.0f, 1.2f}, 4u, 0.008f, &app_state.broadphase);
                smoke_slide_ok        = slide_test.hit_wall && std::abs(slide_test.applied_motion.z) > 0.5f;
                ply_tr->position      = saved_p;

                // Verify SpatialGrid broadphase parity & candidate reduction with 120 stress colliders.
                toggleArenaStressColliders(app_state);
                auto bf_pairs = std::vector<aru::engine::CollisionPair>{};
                auto bp_pairs = std::vector<aru::engine::CollisionPair>{};
                app_state.broadphase.rebuild(scene);
                static_cast<void>(aru::engine::collectOverlaps(scene, bf_pairs));
                static_cast<void>(app_state.broadphase.collectOverlaps(bp_pairs));
                const auto entry_n       = app_state.broadphase.entryCount();
                const auto bf_candidates = (entry_n >= 2u) ? ((entry_n * (entry_n - 1u)) / 2u) : size_t{1u};
                smoke_broadphase_ok      = (bp_pairs.size() == bf_pairs.size()) &&
                                           (app_state.broadphase.lastCandidatePairCount() < (bf_candidates / 4u));
                toggleArenaStressColliders(app_state);

                // Verify ContactTracker Enter -> Stay -> Exit lifecycle.
                auto test_tracker = aru::engine::ContactTracker{};
                auto test_events  = std::vector<aru::engine::ContactEvent>{};
                const auto dummy  = std::array<aru::engine::CollisionPair, 1>{
                    aru::engine::CollisionPair{.entity_a = app_state.player_entity, .entity_b = app_state.pillar_entity}
                };
                static_cast<void>(test_tracker.update(dummy, test_events));
                const auto ok_enter = (test_events.size() == 1u && test_events[0].kind == aru::engine::ContactEventKind::Enter);
                static_cast<void>(test_tracker.update(dummy, test_events));
                const auto ok_stay = (test_events.size() == 1u && test_events[0].kind == aru::engine::ContactEventKind::Stay);
                static_cast<void>(test_tracker.update({}, test_events));
                const auto ok_exit = (test_events.size() == 1u && test_events[0].kind == aru::engine::ContactEventKind::Exit);
                smoke_contact_ok   = ok_enter && ok_stay && ok_exit;

                // Verify EventBus publish + immediate subscriber + drain.
                const auto prev_ev = app_state.events_handled;
                app_state.event_bus.publish(ArenaOrbCollectedEvent{.orb_entity = app_state.player_entity, .points = 25u});
                auto drained_pts = uint32_t{0u};
                const auto drained_n = app_state.event_bus.drain<ArenaOrbCollectedEvent>([&](const ArenaOrbCollectedEvent& ev) {
                    drained_pts += ev.points;
                });
                smoke_eventbus_ok = (app_state.events_handled == prev_ev + 1u) && (drained_n == 1u) && (drained_pts == 25u);

                // Verify Prefab instantiate + captureSubtreeAsPrefab round-trip.
                const auto inst_res = aru::engine::instantiatePrefab(scene, app_state.monument_prefab, aru::engine::PrefabInstantiateDesc{
                    .position_offset  = {2.0f, 0.0f, -2.0f},
                    .name_prefix      = "Smoke_",
                    .include_behavior = false
                });
                if (inst_res.has_value() && inst_res->spawned_entities.size() == 2u) {
                    const auto cap_res = aru::engine::captureSubtreeAsPrefab(scene, inst_res->root_entity, "CapturedMon");
                    smoke_prefab_ok    = cap_res.has_value() && !cap_res->empty() &&
                                         scene.transforms().get(inst_res->spawned_entities[1])->parent == inst_res->root_entity &&
                                         scene.has<aru::engine::ColliderComponent>(inst_res->root_entity);
                    for (const auto e : inst_res->spawned_entities) {
                        static_cast<void>(scene.destroyEntity(e));
                    }
                }
                app_state.events_handled = prev_ev;

                // Verify AudioEngine Null backend + T-KT.mp3 streaming + spatial SFX + pause/resume/mute + stopAll.
                if (app_state.audio_engine && app_state.bgm_loaded && app_state.bgm_voice.isValid()) {
                    const auto bgm_playing_0 = app_state.audio_engine->isVoicePlaying(app_state.bgm_voice);
                    const auto sfx_res       = app_state.audio_engine->play(app_state.sfx_orb_clip, aru::audio::AudioPlayDesc{
                        .volume   = 0.6f,
                        .spatial  = true,
                        .position = {3.0f, 1.0f, -2.0f}
                    });
                    const auto paused_ok  = app_state.audio_engine->pauseVoice(app_state.bgm_voice) && !app_state.audio_engine->isVoicePlaying(app_state.bgm_voice);
                    const auto resumed_ok = app_state.audio_engine->resumeVoice(app_state.bgm_voice) && app_state.audio_engine->isVoicePlaying(app_state.bgm_voice);
                    app_state.audio_engine->setMuted(true);
                    const auto mute_ok = app_state.audio_engine->isMuted();
                    app_state.audio_engine->setMuted(false);
                    app_state.audio_engine->stopAll();
                    smoke_audio_ok = bgm_playing_0 && sfx_res.has_value() && paused_ok && resumed_ok && mute_ok &&
                                     (app_state.audio_engine->stats().active_voice_count == 0u);
                }

                // Verify glTF 2.0 skeletal animation & LBS deformation at t = 0.6s.
                if (!materials.artifact_gltf_cpu.skeletons.empty() &&
                    !materials.artifact_gltf_cpu.animations.empty() &&
                    !materials.artifact_gltf_cpu.primitives.empty() &&
                    !materials.artifact_gltf_cpu.primitives[0].skin_weights.empty()) {
                    const auto& prim = materials.artifact_gltf_cpu.primitives[0];
                    const auto& skel = materials.artifact_gltf_cpu.skeletons[0];
                    const auto& clip = materials.artifact_gltf_cpu.animations[0];
                    auto gm = std::vector<aru::math::Mat4>{};
                    auto sm = std::vector<aru::math::Mat4>{};
                    auto deformed = aru::render3d::MeshData{};
                    aru::render3d::evaluateSkeletonPose(skel, &clip, 0.6f, gm, sm);
                    aru::render3d::applySkinningToMesh(prim.mesh, prim.skin_weights, sm, deformed);
                    auto max_delta = 0.0f;
                    for (auto vi = size_t{0u}; vi < prim.mesh.vertices.size(); ++vi) {
                        const auto& a = prim.mesh.vertices[vi].pos_u;
                        const auto& b = deformed.vertices[vi].pos_u;
                        const auto  d = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
                        max_delta = std::max(max_delta, d);
                    }
                    smoke_anim_ok = (max_delta > 0.1f);
                }

                // Verify CameraFollowRig3D smooth convergence + CameraShakeState trauma decay.
                {
                    auto test_cam = aru::render3d::Camera3D{};
                    auto test_rig = aru::engine::CameraFollowRig3D{};
                    test_rig.reset({0.0f, 0.0f, 0.0f});
                    test_rig.shake.addTrauma(0.8f);
                    const auto sample0 = test_rig.shake.update(0.016f);
                    const auto has_shake = (aru::math::length(sample0.offset) > 1.0e-4f);
                    for (auto i = 0; i < 60; ++i) {
                        test_rig.update(test_cam, {5.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.016f);
                    }
                    const auto converged = (std::abs(test_rig.smoothed_target.x - 5.0f) < 0.1f);
                    const auto decayed   = (test_rig.shake.trauma <= 1.0e-5f);
                    smoke_camrig_ok      = has_shake && converged && decayed;
                }

                // Verify ARUPAK bundle build, file mount, SPIR-V parity, AssetRegistry lookup, and CRC-32 corruption rejection.
                {
                    auto builder = aru::engine::PakBuilder{};
                    const auto mesh_path = resolveLooseShaderPath("mesh3d.spv");
                    const auto post_path = resolveLooseShaderPath("postfx.spv");
                    const auto r1 = builder.addFile("shaders/mesh3d.spv", static_cast<uint32_t>(aru::engine::AssetKind::ShaderSpirv), mesh_path);
                    const auto r2 = builder.addFile("shaders/postfx.spv", static_cast<uint32_t>(aru::engine::AssetKind::ShaderSpirv), post_path);
                    const auto r3 = builder.addText("scenes/default.arucsn", static_cast<uint32_t>(aru::engine::AssetKind::Scene), "ARUCSN 1\n[scene]\nname = PakSmoke\n");
                    if (r1 && r2 && r3) {
                        const auto tmp_pak = (std::filesystem::temp_directory_path() / "arunimesta_smoke.arupak").string();
                        if (builder.writeToFile(tmp_pak).has_value()) {
                            auto reg = aru::engine::AssetRegistry{};
                            auto pak = aru::engine::PakArchive{};
                            if (reg.mountPakFile(tmp_pak).has_value() && pak.openFile(tmp_pak).has_value()) {
                                const auto scene_id   = reg.loadSync(aru::engine::AssetKind::Scene, "scenes/default.arucsn");
                                const auto scene_ok   = (reg.status(scene_id) == aru::engine::AssetStatus::Ready) && (reg.text(scene_id).find("PakSmoke") != std::string_view::npos);
                                const auto loose_mesh = readSpirvFile(mesh_path);
                                const auto pak_mesh   = pak.readSpirvWords("shaders/mesh3d.spv", true);
                                const auto spirv_ok   = pak_mesh.has_value() && (*pak_mesh == loose_mesh);
                                auto       corrupt_ok = false;
                                if (auto blob = builder.buildToMemory(); blob.has_value() && blob->size() > 40u) {
                                    (*blob)[36u] = static_cast<std::byte>(std::to_integer<uint8_t>((*blob)[36u]) ^ 0xFFu);
                                    auto bad_pak = aru::engine::PakArchive{};
                                    if (bad_pak.openMemory(std::move(*blob)).has_value()) {
                                        corrupt_ok = !bad_pak.readSpirvWords("shaders/mesh3d.spv", true).has_value();
                                    }
                                }
                                smoke_pak_ok = scene_ok && spirv_ok && corrupt_ok;
                            }
                            reg.unmountAllPaks();
                            pak.close();
                            auto ec = std::error_code{};
                            std::filesystem::remove(tmp_pak, ec);
                        }
                    }
                }

                // Emit smoke particles (mixed alpha + additive) so 3D ParticleRenderer executes during smoke frames.
                static_cast<void>(app_state.particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position     = {0.0f, 1.2f, 0.0f},
                    .color_start  = {1.0f, 0.9f, 0.35f, 1.0f},
                    .color_end    = {1.0f, 0.3f, 0.1f, 0.0f},
                    .size_start   = 0.35f,
                    .size_end     = 0.05f,
                    .lifetime_min = 0.8f,
                    .lifetime_max = 1.2f,
                    .shape        = aru::renderer::ParticleShape::Spark,
                    .additive     = true
                }, 16u));
                static_cast<void>(app_state.particles.emitBurst(aru::renderer::ParticleEmitterDesc{
                    .position     = {0.0f, 0.6f, 0.0f},
                    .color_start  = {0.8f, 0.8f, 0.78f, 0.5f},
                    .color_end    = {0.7f, 0.7f, 0.7f, 0.0f},
                    .size_start   = 0.25f,
                    .size_end     = 0.45f,
                    .lifetime_min = 0.8f,
                    .lifetime_max = 1.2f,
                    .shape        = aru::renderer::ParticleShape::SoftCircle,
                    .additive     = false
                }, 8u));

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
            app_state.audio_engine.reset();
            if (const auto wait_res = device.waitIdle(); !wait_res.has_value()) {
                base::logError("Sandbox", "Arena waitIdle failed: {}", wait_res.error().format());
                exit_code = 1;
            }
            if (!smoke_mode) {
                if (const auto s_res = device.savePipelineCacheFile(cache_path); !s_res.has_value()) {
                    base::logWarn("Sandbox", "Failed to save pipeline cache '{}': {}", cache_path, s_res.error().format());
                }
            }
            auto smoke_cache_ok    = false;
            auto smoke_profiler_ok = false;
            auto smoke_gpu_ms      = 0.0;
            if (smoke_mode) {
                if (device.hasPipelineCache()) {
                    if (auto bytes = device.savePipelineCacheData(); bytes.has_value() && !bytes->empty()) {
                        smoke_cache_ok = device.loadPipelineCacheData(*bytes).has_value();
                    }
                }
                if (resources.frame_profiler_owner) {
                    const auto prev_slot = (frame_state.slot + max_frames_in_flight - 1u) % max_frames_in_flight;
                    const auto res_ok    = resources.frame_profiler_owner->resolveSlot(device, prev_slot, true);
                    const auto& snap     = resources.frame_profiler_owner->lastSnapshot();
                    smoke_gpu_ms         = snap.total_gpu_ms;
                    smoke_profiler_ok    = res_ok.has_value() &&
                                           (snap.passes.size() == 4u) &&
                                           std::isfinite(snap.total_cpu_ms) && snap.total_cpu_ms >= 0.0 &&
                                           std::isfinite(snap.total_gpu_ms) && snap.total_gpu_ms >= 0.0 &&
                                           (snap.gpu_timing_valid == device.isTimestampQuerySupported());
                }
            }
            const auto shadow_supported = resources.renderer3d_owner && resources.renderer3d_owner->isShadowMapSupported();
            const auto gltf_prim_count  = materials.artifact_gltf.primitives.size();
            destroyArenaMaterials(device, materials);
            destroySceneRuntimeResources(device, resources);

            const auto stats        = device.memoryStats();
            const auto val_errors   = instance.validationErrorCount();
            const auto val_warnings = instance.validationWarningCount();

            if (stress_frames > 0u) {
                const auto gpu_avg_ms = (stress_gpu_samples > 0u) ? (stress_gpu_sum_ms / static_cast<double>(stress_gpu_samples)) : 0.0;
                const auto drift_ok   = (end_alloc_count == warmup_alloc_count) && (end_alloc_bytes == warmup_alloc_bytes);
                const auto leak_count = device.imageCount() + device.samplerCount() + device.bindlessTextureCount() +
                                        device.pipelineCount() + device.shaderCount() + device.bufferCount() +
                                        device.queryPoolCount() + static_cast<size_t>(stats.allocation_count);
                if (!drift_ok || leak_count != 0u || val_errors > 0u || val_warnings > 0u || app_state.frames_completed < stress_frames) {
                    base::logError(
                        "StressTest",
                        "Long-run stress test FAILED (frames={}/{}, recreates={}, warmupAlloc={}/{}, endAlloc={}/{}, leaks={}, valErrors={}, valWarnings={})",
                        app_state.frames_completed,
                        stress_frames,
                        app_state.recreate_count,
                        warmup_alloc_count,
                        warmup_alloc_bytes,
                        end_alloc_count,
                        end_alloc_bytes,
                        leak_count,
                        val_errors,
                        val_warnings
                    );
                    exit_code = 1;
                }
                else {
                    base::logInfo(
                        "StressTest",
                        "Long-run stress test PASSED (frames={}, recreates={}, warmupAllocBytes={}, endAllocBytes={}, gpuAvgMs={:.3f}, gpuMaxMs={:.3f}, validationErrors={}, validationWarnings={}, leaks={})",
                        app_state.frames_completed,
                        app_state.recreate_count,
                        warmup_alloc_bytes,
                        end_alloc_bytes,
                        gpu_avg_ms,
                        stress_gpu_max_ms,
                        val_errors,
                        val_warnings,
                        leak_count
                    );
                }
            }
            else if (smoke_mode) {
                if (scene.customPoolCount() < 5u || !smoke_ray_ok || !smoke_hud_ok || !smoke_solid_ok ||
                    !smoke_slide_ok || !smoke_broadphase_ok || !smoke_contact_ok || !smoke_eventbus_ok ||
                    !smoke_prefab_ok || !smoke_audio_ok || !smoke_anim_ok || !smoke_camrig_ok || !smoke_pak_ok) {
                    base::logError(
                        "Sandbox",
                        "Arena smoke check failed (customPools={}, raycastOk={}, hud2dOk={}, solidOk={}, slideOk={}, broadphaseOk={}, contactOk={}, eventBusOk={}, prefabOk={}, audioOk={}, animOk={}, camRigOk={}, pakOk={})",
                        scene.customPoolCount(),
                        smoke_ray_ok,
                        smoke_hud_ok,
                        smoke_solid_ok,
                        smoke_slide_ok,
                        smoke_broadphase_ok,
                        smoke_contact_ok,
                        smoke_eventbus_ok,
                        smoke_prefab_ok,
                        smoke_audio_ok,
                        smoke_anim_ok,
                        smoke_camrig_ok,
                        smoke_pak_ok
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
                if (render_mode != SceneRenderMode::Only2D && app_state.last_particles_rendered == 0u) {
                    base::logError("Sandbox", "Arena smoke expected 3D particles rendered, got 0");
                    exit_code = 1;
                }
                const auto smoke_postfx_ok = (render_mode == SceneRenderMode::Only2D) || (app_state.last_postfx_draws == 4u);
                if (!smoke_postfx_ok) {
                    base::logError("Sandbox", "Arena smoke expected HDR PostFX 4 draw calls, got {}", app_state.last_postfx_draws);
                    exit_code = 1;
                }
                if (render_mode != SceneRenderMode::Only3D && app_state.last_sprites_rendered == 0u) {
                    base::logError("Sandbox", "Arena smoke expected 2D HUD sprites rendered, got 0");
                    exit_code = 1;
                }
                if (app_state.hud_coin_animator.current_frame == app_state.hud_coin_initial_frame) {
                    base::logError("Sandbox", "Arena smoke expected animated 2D HUD coin emblem to advance frames");
                    exit_code = 1;
                }
                if (device.imageCount() != 0u || device.samplerCount() != 0u || device.bindlessTextureCount() != 0u ||
                    device.pipelineCount() != 0u || device.shaderCount() != 0u || device.bufferCount() != 0u ||
                    device.queryPoolCount() != 0u || stats.allocation_count != 0u) {
                    base::logError(
                        "Sandbox",
                        "Arena smoke leak detected (images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, queryPools={}, allocations={})",
                        device.imageCount(),
                        device.samplerCount(),
                        device.bindlessTextureCount(),
                        device.pipelineCount(),
                        device.shaderCount(),
                        device.bufferCount(),
                        device.queryPoolCount(),
                        stats.allocation_count
                    );
                    exit_code = 1;
                }
                if (!smoke_cache_ok || !smoke_profiler_ok) {
                    base::logError("Sandbox", "Arena smoke cache/profiler check failed (cacheOk={}, profilerOk={})", smoke_cache_ok, smoke_profiler_ok);
                    exit_code = 1;
                }
                if (val_errors > 0u || val_warnings > 0u) {
                    base::logError("Sandbox", "Arena smoke failed with {} validation error(s) and {} warning(s)", val_errors, val_warnings);
                    exit_code = 1;
                }
                if (exit_code == 0) {
                    base::logInfo(
                        "Sandbox",
                        "ECS 2.0 + Collision Arena smoke passed (mode={}, entities={}, customPools={}, raycastOk={}, hud2dOk={}, solidOk={}, slideOk={}, broadphaseOk={}, contactOk={}, eventBusOk={}, prefabOk={}, audioOk={}, animOk={}, camRigOk={}, pakOk={}, postFxOk={}, postFxDraws={}, cacheOk={}, profilerOk={}, gpuMs={:.3f}, meshesRendered={}, shadowDraws={}, particlesRendered={}, pointLights={}, gltfPrimitives={}, texturedMaterials=true, spritesRendered={}, frames={}, recreates={}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, queryPools={}, allocations={}, validationErrors={}, validationWarnings={})",
                        sceneRenderModeName(render_mode),
                        scene.entityCount(),
                        scene.customPoolCount(),
                        smoke_ray_ok,
                        smoke_hud_ok,
                        smoke_solid_ok,
                        smoke_slide_ok,
                        smoke_broadphase_ok,
                        smoke_contact_ok,
                        smoke_eventbus_ok,
                        smoke_prefab_ok,
                        smoke_audio_ok,
                        smoke_anim_ok,
                        smoke_camrig_ok,
                        smoke_pak_ok,
                        smoke_postfx_ok,
                        app_state.last_postfx_draws,
                        smoke_cache_ok,
                        smoke_profiler_ok,
                        smoke_gpu_ms,
                        app_state.last_meshes_rendered,
                        app_state.last_shadow_draws,
                        app_state.last_particles_rendered,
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
                        device.queryPoolCount(),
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
    [[nodiscard]] int runDemo2DMode(bool smoke_mode) {
        namespace base     = aru::base;
        namespace win      = aru::windowing;
        namespace gfx      = aru::graphics;
        namespace render2d = aru::render2d;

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
            .title  = smoke_mode ? "Arunimesta 2D Demo Smoke" : "Arunimesta Phase 8C — 2D Tilemap & SpriteAnim",
            .extent = smoke_mode ? win::WindowExtent{.width = 640u, .height = 360u} : win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = window_flags
        });
        if (!window_res.has_value()) {
            base::logError("Sandbox", "Failed to create 2D demo window: {}", window_res.error().format());
            return 1;
        }
        auto  window_owner = std::move(window_res.value());
        auto& window       = *window_owner;

        auto exit_code = 0;

        {
            auto instance_res = gfx::createInstance(gfx::InstanceDesc{
                .application_name = smoke_mode ? "Arunimesta 2D Demo Smoke" : "Arunimesta 2D Demo"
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
                base::logError("Sandbox", "Failed to acquire queues for 2D demo");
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

            const auto sprite_spirv   = loadShaderSpirv("sprite2d.spv");
            const auto particle_spirv = loadShaderSpirv("particle.spv");
            if (sprite_spirv.empty() || particle_spirv.empty()) {
                base::logError("Sandbox", "Failed to load sprite2d.spv / particle.spv for 2D demo");
                return 1;
            }

            auto batch_res = render2d::createSpriteBatch(device, render2d::SpriteBatchDesc{
                .color_format            = swapchain.format(),
                .shader_spirv_words      = std::span{sprite_spirv},
                .max_frames_in_flight    = max_frames_in_flight,
                .initial_sprite_capacity = 2048u
            });
            if (!batch_res.has_value()) {
                base::logError("Sandbox", "Failed to create SpriteBatch for 2D demo: {}", batch_res.error().format());
                return 1;
            }
            auto  batch_owner  = std::move(batch_res.value());
            auto& sprite_batch = *batch_owner;

            auto part2d_res = aru::renderer::createParticleRenderer(device, aru::renderer::ParticleRendererDesc{
                .color_format              = swapchain.format(),
                .depth_format              = gfx::Format::Unknown,
                .shader_spirv_words        = std::span{particle_spirv},
                .max_frames_in_flight      = max_frames_in_flight,
                .initial_particle_capacity = 512u
            });
            if (!part2d_res.has_value()) {
                sprite_batch.destroy(device);
                base::logError("Sandbox", "Failed to create 2D ParticleRenderer: {}", part2d_res.error().format());
                return 1;
            }
            auto  part2d_owner = std::move(part2d_res.value());
            auto& particle_r2d = *part2d_owner;
            auto  particles_2d = aru::renderer::ParticleSystem{512u};

            auto sampler_res = device.createSampler(gfx::SamplerDesc{
                .min_filter = gfx::FilterMode::Nearest,
                .mag_filter = gfx::FilterMode::Nearest,
                .address_u  = gfx::AddressMode::ClampToEdge,
                .address_v  = gfx::AddressMode::ClampToEdge
            });
            if (!sampler_res.has_value()) {
                sprite_batch.destroy(device);
                base::logError("Sandbox", "Failed to create sampler for 2D demo: {}", sampler_res.error().format());
                return 1;
            }
            const auto pixel_sampler = *sampler_res;

            auto sheet_res = render2d::createTexture2D(device, pixel_sampler, makeProceduralSpriteSheet2D());
            if (!sheet_res.has_value()) {
                static_cast<void>(device.destroySampler(pixel_sampler));
                sprite_batch.destroy(device);
                base::logError("Sandbox", "Failed to create sprite sheet texture: {}", sheet_res.error().format());
                return 1;
            }
            auto sprite_sheet = *sheet_res;

            // Build 2-layer 32x24 tilemap world.
            constexpr auto map_w    = uint32_t{32u};
            constexpr auto map_h    = uint32_t{24u};
            constexpr auto tile_dim = 48.0f;
            const auto     origin   = aru::math::Vec2{-static_cast<float>(map_w) * tile_dim * 0.5f, -static_cast<float>(map_h) * tile_dim * 0.5f};

            auto ground_layer = render2d::TilemapLayer{
                .width                  = map_w,
                .height                 = map_h,
                .tile_size              = {tile_dim, tile_dim},
                .origin                 = origin,
                .atlas                  = demo2d_atlas,
                .bindless_texture_index = sprite_sheet.bindless_index,
                .sort_layer             = 0.0f
            };
            ground_layer.resize(map_w, map_h, 1u); // grass

            auto decor_layer = render2d::TilemapLayer{
                .width                  = map_w,
                .height                 = map_h,
                .tile_size              = {tile_dim, tile_dim},
                .origin                 = origin,
                .atlas                  = demo2d_atlas,
                .bindless_texture_index = sprite_sheet.bindless_index,
                .sort_layer             = 1.0f
            };
            decor_layer.resize(map_w, map_h, render2d::empty_tile_id);

            // Outer brick perimeter wall.
            for (auto x = uint32_t{0u}; x < map_w; ++x) {
                ground_layer.setTile(x, 0u, 4u);
                ground_layer.setTile(x, map_h - 1u, 4u);
            }
            for (auto y = uint32_t{0u}; y < map_h; ++y) {
                ground_layer.setTile(0u, y, 4u);
                ground_layer.setTile(map_w - 1u, y, 4u);
            }
            // Central stone courtyard & crossroads.
            for (auto y = uint32_t{8u}; y < 16u; ++y) {
                for (auto x = uint32_t{11u}; x < 21u; ++x) {
                    ground_layer.setTile(x, y, 2u);
                }
            }
            for (auto x = uint32_t{1u}; x < map_w - 1u; ++x) {
                ground_layer.setTile(x, 11u, 2u);
                ground_layer.setTile(x, 12u, 2u);
            }
            for (auto y = uint32_t{1u}; y < map_h - 1u; ++y) {
                ground_layer.setTile(15u, y, 2u);
                ground_layer.setTile(16u, y, 2u);
            }
            // Scenic water ponds.
            for (auto y = uint32_t{3u}; y < 7u; ++y) {
                for (auto x = uint32_t{3u}; x < 9u; ++x) {
                    ground_layer.setTile(x, y, 3u);
                }
            }
            for (auto y = uint32_t{17u}; y < 21u; ++y) {
                for (auto x = uint32_t{23u}; x < 29u; ++x) {
                    ground_layer.setTile(x, y, 3u);
                }
            }
            // Decor layer: brick pillars, wooden crates, bushes, flowers, crystal pedestals.
            constexpr auto pillars = std::array<std::pair<uint32_t, uint32_t>, 4>{{{11u, 8u}, {20u, 8u}, {11u, 15u}, {20u, 15u}}};
            for (const auto& [px, py] : pillars) {
                decor_layer.setTile(px, py, 4u);
            }
            constexpr auto crates = std::array<std::pair<uint32_t, uint32_t>, 6>{{{12u, 10u}, {19u, 13u}, {5u, 15u}, {6u, 15u}, {25u, 7u}, {26u, 8u}}};
            for (const auto& [cx, cy] : crates) {
                decor_layer.setTile(cx, cy, 6u);
            }
            constexpr auto crystals = std::array<std::pair<uint32_t, uint32_t>, 2>{{{15u, 9u}, {16u, 14u}}};
            for (const auto& [cx, cy] : crystals) {
                decor_layer.setTile(cx, cy, 8u);
            }
            for (auto y = uint32_t{2u}; y < map_h - 2u; ++y) {
                for (auto x = uint32_t{2u}; x < map_w - 2u; ++x) {
                    if (ground_layer.tileAt(static_cast<int32_t>(x), static_cast<int32_t>(y)) == 1u &&
                        decor_layer.tileAt(static_cast<int32_t>(x), static_cast<int32_t>(y)) == render2d::empty_tile_id) {
                        const auto h = (x * 29u + y * 53u) % 19u;
                        if (h == 0u) {
                            decor_layer.setTile(x, y, 5u); // Bush
                        }
                        else if (h == 7u) {
                            decor_layer.setTile(x, y, 7u); // Flowers
                        }
                    }
                }
            }

            auto count_non_empty = [](const render2d::TilemapLayer& layer) -> uint32_t {
                auto total = uint32_t{0u};
                for (const auto id : layer.tiles) {
                    if (id != render2d::empty_tile_id) {
                        ++total;
                    }
                }
                return total;
            };
            const auto total_tiles = count_non_empty(ground_layer) + count_non_empty(decor_layer);

            auto is_solid = [&](aru::math::Vec2 pos) -> bool {
                const auto cell = ground_layer.worldToCell(pos);
                if (!cell.has_value()) {
                    return true;
                }
                const auto g = ground_layer.tileAt(cell->x, cell->y);
                const auto d = decor_layer.tileAt(cell->x, cell->y);
                return g == 3u || g == 4u || d == 4u || d == 6u;
            };

            struct DemoCoin {
                aru::math::Vec2          position{};
                render2d::SpriteAnimator animator{};
                bool                     collected{false};
            };

            constexpr auto idle_clip = render2d::SpriteAnimClip{.start_frame = 8u, .frame_count = 2u, .fps = 3.5f, .playback = render2d::SpriteAnimPlayback::Loop};
            constexpr auto walk_clip = render2d::SpriteAnimClip{.start_frame = 10u, .frame_count = 2u, .fps = 8.0f, .playback = render2d::SpriteAnimPlayback::Loop};

            constexpr auto coin_cells = std::array<std::pair<uint32_t, uint32_t>, 10>{{
                {13u, 11u}, {18u, 12u}, {14u, 9u}, {17u, 14u}, {9u, 11u},
                {22u, 12u}, {15u, 5u}, {16u, 18u}, {10u, 6u}, {24u, 14u}
            }};

            auto coins = std::vector<DemoCoin>{};
            coins.reserve(coin_cells.size());
            auto init_coins = [&]() {
                coins.clear();
                for (auto i = size_t{0u}; i < coin_cells.size(); ++i) {
                    auto anim = render2d::SpriteAnimator{};
                    anim.play(demo2d_coin_clip, true);
                    static_cast<void>(anim.update(static_cast<float>(i) * 0.08f));
                    coins.push_back(DemoCoin{
                        .position  = ground_layer.cellToWorldCenter(coin_cells[i].first, coin_cells[i].second),
                        .animator  = anim,
                        .collected = false
                    });
                }
            };

            auto hero_pos     = aru::math::Vec2{0.0f, 0.0f};
            auto hero_flip_x  = false;
            auto hero_anim    = render2d::SpriteAnimator{};
            hero_anim.play(idle_clip, true);
            auto camera       = render2d::Camera2D{.position = {0.0f, 0.0f}, .rotation_radians = 0.0f, .zoom = 1.15f, .viewport_size = {static_cast<float>(swapchain.extent().width), static_cast<float>(swapchain.extent().height)}};
            auto rig2d        = aru::engine::CameraFollowRig2D{
                .smooth_time         = 0.14f,
                .look_ahead_distance = 34.0f
            };
            rig2d.shake.max_offset        = 14.0f;
            rig2d.shake.max_angle_radians = 0.03f;
            rig2d.reset(hero_pos, 0.0f);
            auto frustum_cull = true;
            auto coins_got     = uint32_t{0u};
            auto elapsed_2d    = 0.0f;
            auto best_time_2d  = 0.0f;
            auto victory_2d    = false;
            auto last_title    = std::string{};
            init_coins();

            auto update_title = [&](uint32_t submitted_tiles, uint32_t draws) {
                if (smoke_mode) {
                    return;
                }
                const auto status_str = victory_2d
                                            ? std::format(" | VICTORY! Time:{:.2f}s (Best:{:.2f}s) R:Replay", elapsed_2d, best_time_2d)
                                            : std::format(" | Time:{:.1f}s", elapsed_2d);
                const auto title = std::string{"Arunimesta Phase 11C 2D | Coins: "} + std::to_string(coins_got) + "/" + std::to_string(coins.size()) +
                                   status_str +
                                   " | Tiles: " + std::to_string(submitted_tiles) + "/" + std::to_string(total_tiles) +
                                   " | [C]Cull:" + (frustum_cull ? "On" : "Off") +
                                   " | Draws: " + std::to_string(draws) +
                                   " | WASD:Move Q/E:Rot Scroll:Zoom R:Reset";
                if (title != last_title) {
                    last_title = title;
                    static_cast<void>(window.setTitle(title));
                }
            };

            auto needs_recreate      = false;
            auto frames_completed    = uint32_t{0u};
            auto recreate_count      = uint32_t{0u};
            auto last_submitted_tile = uint32_t{0u};
            auto last_draws          = uint32_t{0u};
            auto initial_hero_frame  = hero_anim.current_frame;
            auto initial_coin_frame  = coins.front().animator.current_frame;
            auto hero_frame_changed  = false;
            auto coin_frame_changed  = false;

            auto render_demo_frame = [&]() -> FrameOutcome {
                const auto slot = frame_state.slot;
                if (frame_state.slot_timeline_values[slot] > 0u) {
                    if (const auto w_res = frame_timeline.wait(frame_state.slot_timeline_values[slot]); !w_res.has_value()) {
                        base::logError("Sandbox", "2D demo timeline wait failed: {}", w_res.error().format());
                        return FrameOutcome::Failed;
                    }
                }
                auto acq_res = swapchain.acquireNextImage(*frame_state.acquire_semaphores[slot]);
                if (!acq_res.has_value()) {
                    base::logError("Sandbox", "2D demo acquireNextImage failed: {}", acq_res.error().format());
                    return FrameOutcome::Failed;
                }
                const auto acq = acq_res.value();
                if (acq.status == gfx::SwapchainStatus::OutOfDate) {
                    needs_recreate = true;
                    return FrameOutcome::NeedsRecreate;
                }
                const auto suboptimal = (acq.status == gfx::SwapchainStatus::Suboptimal);
                auto rf_res = swapchain.renderFinishedSemaphore(acq.image_index);
                if (!rf_res.has_value()) {
                    return FrameOutcome::Failed;
                }
                const auto& render_finished = rf_res.value().get();

                if (!frame_state.command_pools[slot]->reset().has_value()) {
                    return FrameOutcome::Failed;
                }
                const auto& cmd = *frame_state.command_buffers[slot];
                if (!cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit).has_value()) {
                    return FrameOutcome::Failed;
                }
                if (!cmd.transitionSwapchainImage(swapchain, acq.image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment).has_value()) {
                    return FrameOutcome::Failed;
                }

                const auto extent = swapchain.extent();
                camera.viewport_size = {static_cast<float>(extent.width), static_cast<float>(extent.height)};

                const auto clear_att = gfx::ColorAttachmentDesc{
                    .load_op     = gfx::LoadOp::Clear,
                    .store_op    = gfx::StoreOp::Store,
                    .clear_color = {0.08f, 0.11f, 0.16f, 1.0f}
                };
                if (!cmd.beginSwapchainRendering(swapchain, acq.image_index, clear_att).has_value()) {
                    return FrameOutcome::Failed;
                }

                sprite_batch.begin(camera);
                const auto ground_tiles = render2d::submitTilemapToBatch(sprite_batch, ground_layer, camera, frustum_cull);
                const auto decor_tiles  = render2d::submitTilemapToBatch(sprite_batch, decor_layer, camera, frustum_cull);
                last_submitted_tile     = ground_tiles + decor_tiles;

                for (const auto& coin : coins) {
                    if (coin.collected) {
                        continue;
                    }
                    const auto cuv = coin.animator.currentUv(demo2d_atlas);
                    sprite_batch.drawSprite(render2d::SpriteDesc{
                        .position               = coin.position,
                        .size                   = {30.0f, 30.0f},
                        .origin                 = {0.5f, 0.5f},
                        .rotation_radians       = 0.0f,
                        .uv_min                 = cuv.uv_min,
                        .uv_max                 = cuv.uv_max,
                        .color                  = {1.0f, 1.0f, 1.0f, 1.0f},
                        .bindless_texture_index = sprite_sheet.bindless_index,
                        .sort_layer             = 1.5f
                    });
                }

                const auto huv = hero_anim.currentUv(demo2d_atlas, hero_flip_x, false);
                sprite_batch.drawSprite(render2d::SpriteDesc{
                    .position               = hero_pos,
                    .size                   = {44.0f, 44.0f},
                    .origin                 = {0.5f, 0.5f},
                    .rotation_radians       = 0.0f,
                    .uv_min                 = huv.uv_min,
                    .uv_max                 = huv.uv_max,
                    .color                  = {1.0f, 1.0f, 1.0f, 1.0f},
                    .bindless_texture_index = sprite_sheet.bindless_index,
                    .sort_layer             = 2.0f
                });
                sprite_batch.end();

                const auto flush_res = sprite_batch.flush(device, cmd, slot, extent);
                if (flush_res.has_value() && particles_2d.activeCount() > 0u) {
                    static_cast<void>(particle_r2d.flush2D(device, cmd, slot, extent, camera, particles_2d));
                }
                cmd.endRendering();
                if (!flush_res.has_value()) {
                    base::logError("Sandbox", "2D demo SpriteBatch::flush failed: {}", flush_res.error().format());
                    return FrameOutcome::Failed;
                }
                last_draws = flush_res.value();

                if (!cmd.transitionSwapchainImage(swapchain, acq.image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc).has_value()) {
                    return FrameOutcome::Failed;
                }
                if (!cmd.end().has_value()) {
                    return FrameOutcome::Failed;
                }

                const auto signal_val = frame_state.next_timeline_value++;
                const auto wait_sems  = std::array<gfx::BinarySemaphoreOp, 1>{
                    gfx::BinarySemaphoreOp{.semaphore = frame_state.acquire_semaphores[slot].get(), .stage = gfx::PipelineStageFlag::ColorAttachmentOutput}
                };
                const auto sig_bin    = std::array<gfx::BinarySemaphoreOp, 1>{
                    gfx::BinarySemaphoreOp{.semaphore = &render_finished, .stage = gfx::PipelineStageFlag::AllCommands}
                };
                const auto sig_tl     = std::array<gfx::TimelineSemaphoreOp, 1>{
                    gfx::TimelineSemaphoreOp{.semaphore = &frame_timeline, .value = signal_val, .stage = gfx::PipelineStageFlag::AllCommands}
                };
                const auto cmds       = std::array<const gfx::CommandBuffer*, 1>{&cmd};
                if (!graphics_queue.submit(gfx::QueueSubmitDesc{
                        .command_buffers            = cmds,
                        .wait_binary_semaphores     = wait_sems,
                        .signal_binary_semaphores   = sig_bin,
                        .signal_timeline_semaphores = sig_tl
                    }).has_value()) {
                    return FrameOutcome::Failed;
                }
                frame_state.slot_timeline_values[slot] = signal_val;
                frame_state.slot                       = (slot + 1u) % max_frames_in_flight;

                const auto pres_wait = std::array<const gfx::BinarySemaphore*, 1>{&render_finished};
                auto pres_res        = present_queue.present(gfx::QueuePresentDesc{
                    .swapchain       = &swapchain,
                    .image_index     = acq.image_index,
                    .wait_semaphores = pres_wait
                });
                if (!pres_res.has_value()) {
                    return FrameOutcome::Failed;
                }
                if (suboptimal || pres_res.value() == gfx::SwapchainStatus::OutOfDate || pres_res.value() == gfx::SwapchainStatus::Suboptimal) {
                    needs_recreate = true;
                }
                ++frames_completed;
                return FrameOutcome::Presented;
            };

            if (smoke_mode) {
                camera.zoom             = 1.45f;
                camera.rotation_radians = 0.35f;
                hero_anim.play(walk_clip, true);
                initial_hero_frame = hero_anim.current_frame;
                initial_coin_frame = coins.front().animator.current_frame;

                // Exercise Once and PingPong clips in smoke verification.
                auto once_anim = render2d::SpriteAnimator{};
                once_anim.play(render2d::SpriteAnimClip{.start_frame = 0u, .frame_count = 3u, .fps = 10.0f, .playback = render2d::SpriteAnimPlayback::Once}, true);
                static_cast<void>(once_anim.update(1.0f));
                auto ping_anim = render2d::SpriteAnimator{};
                ping_anim.play(render2d::SpriteAnimClip{.start_frame = 0u, .frame_count = 3u, .fps = 10.0f, .playback = render2d::SpriteAnimPlayback::PingPong}, true);
                const auto pp_frame = ping_anim.update(0.32f);
                const auto anim_modes_ok = once_anim.finished && once_anim.current_frame == 2u && pp_frame == 1u;

                auto retries = uint32_t{0u};
                while (frames_completed < 8u) {
                    context.pollEvents();
                    device.collectDeferredDestructions();
                    if (frames_completed == 5u && recreate_count == 0u) {
                        swapchain_desc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (!swapchain.recreate(swapchain_desc).has_value()) {
                            base::logError("Sandbox", "2D demo smoke recreate failed");
                            exit_code = 1;
                            break;
                        }
                        ++recreate_count;
                        needs_recreate = false;
                    }
                    else if (needs_recreate) {
                        swapchain_desc.desired_extent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (!swapchain.recreate(swapchain_desc).has_value()) {
                            exit_code = 1;
                            break;
                        }
                        ++recreate_count;
                        needs_recreate = false;
                    }

                    static_cast<void>(hero_anim.update(0.08f));
                    for (auto& coin : coins) {
                        static_cast<void>(coin.animator.update(0.08f));
                    }
                    if (hero_anim.current_frame != initial_hero_frame) {
                        hero_frame_changed = true;
                    }
                    if (coins.front().animator.current_frame != initial_coin_frame) {
                        coin_frame_changed = true;
                    }

                    const auto before  = frames_completed;
                    const auto outcome = render_demo_frame();
                    if (outcome == FrameOutcome::Failed) {
                        exit_code = 1;
                        break;
                    }
                    if (frames_completed == before && ++retries > 8u) {
                        exit_code = 1;
                        break;
                    }
                    if (frames_completed > before) {
                        retries = 0u;
                    }
                }

                if (!anim_modes_ok || !hero_frame_changed || !coin_frame_changed ||
                    last_submitted_tile == 0u || last_submitted_tile >= total_tiles ||
                    last_draws != 1u) {
                    base::logError(
                        "Sandbox",
                        "2D demo smoke assertion failed (animModesOk={}, heroChanged={}, coinChanged={}, tiles={}/{}, draws={})",
                        anim_modes_ok,
                        hero_frame_changed,
                        coin_frame_changed,
                        last_submitted_tile,
                        total_tiles,
                        last_draws
                    );
                    exit_code = 1;
                }
            }
            else {
                auto prev_time = std::chrono::steady_clock::now();
                while (!window.shouldClose()) {
                    context.pollEvents();
                    device.collectDeferredDestructions();
                    const auto& input = window.input();
                    if (input.isKeyPressed(win::KeyCode::Escape)) {
                        window.requestClose();
                        break;
                    }
                    if (input.isKeyPressed(win::KeyCode::C)) {
                        frustum_cull = !frustum_cull;
                    }
                    if (input.isKeyPressed(win::KeyCode::R)) {
                        hero_pos                = {0.0f, 0.0f};
                        hero_flip_x             = false;
                        camera.position         = {0.0f, 0.0f};
                        camera.rotation_radians = 0.0f;
                        camera.zoom             = 1.15f;
                        rig2d.reset(hero_pos, 0.0f);
                        coins_got               = 0u;
                        elapsed_2d              = 0.0f;
                        victory_2d              = false;
                        init_coins();
                    }

                    const auto now = std::chrono::steady_clock::now();
                    const auto dt  = std::min(std::chrono::duration<float>(now - prev_time).count(), 0.05f);
                    prev_time      = now;
                    if (!victory_2d) {
                        elapsed_2d += dt;
                    }

                    auto mx = 0.0f;
                    auto my = 0.0f;
                    if (input.isKeyDown(win::KeyCode::A) || input.isKeyDown(win::KeyCode::Left)) {
                        mx -= 1.0f;
                    }
                    if (input.isKeyDown(win::KeyCode::D) || input.isKeyDown(win::KeyCode::Right)) {
                        mx += 1.0f;
                    }
                    if (input.isKeyDown(win::KeyCode::W) || input.isKeyDown(win::KeyCode::Up)) {
                        my += 1.0f;
                    }
                    if (input.isKeyDown(win::KeyCode::S) || input.isKeyDown(win::KeyCode::Down)) {
                        my -= 1.0f;
                    }
                    if (input.isKeyDown(win::KeyCode::Q)) {
                        rig2d.base_rotation_radians += dt * 1.1f;
                    }
                    if (input.isKeyDown(win::KeyCode::E)) {
                        rig2d.base_rotation_radians -= dt * 1.1f;
                    }
                    if (input.scrollDeltaY() != 0.0f) {
                        camera.zoom = std::clamp(camera.zoom * std::pow(1.12f, input.scrollDeltaY()), 0.35f, 2.5f);
                    }

                    const auto prev_hero_pos = hero_pos;
                    const auto moving        = (mx != 0.0f || my != 0.0f);
                    if (moving) {
                        if (mx < 0.0f) {
                            hero_flip_x = true;
                        }
                        else if (mx > 0.0f) {
                            hero_flip_x = false;
                        }
                        const auto len  = std::sqrt(mx * mx + my * my);
                        const auto step = aru::math::Vec2{mx / len, my / len} * (210.0f * dt);
                        const auto try_x = aru::math::Vec2{hero_pos.x + step.x, hero_pos.y};
                        if (!is_solid(try_x)) {
                            hero_pos.x = try_x.x;
                        }
                        const auto try_y = aru::math::Vec2{hero_pos.x, hero_pos.y + step.y};
                        if (!is_solid(try_y)) {
                            hero_pos.y = try_y.y;
                        }
                        hero_anim.play(walk_clip, false);
                    }
                    else {
                        hero_anim.play(idle_clip, false);
                    }
                    static_cast<void>(hero_anim.update(dt));

                    for (auto& coin : coins) {
                        if (coin.collected) {
                            continue;
                        }
                        static_cast<void>(coin.animator.update(dt));
                        const auto diff = coin.position - hero_pos;
                        if (diff.x * diff.x + diff.y * diff.y <= 32.0f * 32.0f) {
                            coin.collected = true;
                            ++coins_got;
                            rig2d.shake.addTrauma(0.28f);
                            static_cast<void>(particles_2d.emitBurst(aru::renderer::ParticleEmitterDesc{
                                .position        = {coin.position.x, coin.position.y, 0.0f},
                                .position_jitter = {6.0f, 6.0f, 0.0f},
                                .velocity_min    = {-140.0f, -140.0f, 0.0f},
                                .velocity_max    = {140.0f, 140.0f, 0.0f},
                                .gravity         = {0.0f, -180.0f, 0.0f},
                                .drag            = 1.5f,
                                .color_start     = {1.0f, 0.94f, 0.35f, 1.0f},
                                .color_end       = {1.0f, 0.55f, 0.05f, 0.0f},
                                .size_start      = 18.0f,
                                .size_end        = 4.0f,
                                .lifetime_min    = 0.35f,
                                .lifetime_max    = 0.65f,
                                .shape           = aru::renderer::ParticleShape::Spark,
                                .additive        = true
                            }, 18u));
                            if (coins_got >= static_cast<uint32_t>(coins.size()) && !victory_2d) {
                                victory_2d   = true;
                                best_time_2d = (best_time_2d <= 0.0f) ? elapsed_2d : std::min(best_time_2d, elapsed_2d);
                                rig2d.shake.addTrauma(0.55f);
                                static_cast<void>(particles_2d.emitBurst(aru::renderer::ParticleEmitterDesc{
                                    .position        = {hero_pos.x, hero_pos.y, 0.0f},
                                    .position_jitter = {18.0f, 18.0f, 0.0f},
                                    .velocity_min    = {-220.0f, -120.0f, 0.0f},
                                    .velocity_max    = {220.0f, 260.0f, 0.0f},
                                    .gravity         = {0.0f, -220.0f, 0.0f},
                                    .drag            = 1.2f,
                                    .color_start     = {0.45f, 0.98f, 1.0f, 1.0f},
                                    .color_end       = {1.0f, 0.88f, 0.25f, 0.0f},
                                    .size_start      = 24.0f,
                                    .size_end        = 4.0f,
                                    .lifetime_min    = 0.60f,
                                    .lifetime_max    = 1.15f,
                                    .shape           = aru::renderer::ParticleShape::Spark,
                                    .additive        = true
                                }, 48u));
                            }
                        }
                    }
                    particles_2d.update(dt);

                    const auto hero_vel = (dt > 1.0e-5f) ? ((hero_pos - prev_hero_pos) / dt) : aru::math::Vec2{};
                    rig2d.update(camera, hero_pos, hero_vel, dt);

                    const auto win_ext = window.extent();
                    if (window.isMinimized() || win_ext.width == 0u || win_ext.height == 0u) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(16));
                        continue;
                    }
                    const auto swap_ext = swapchain.extent();
                    if (needs_recreate || win_ext.width != swap_ext.width || win_ext.height != swap_ext.height) {
                        swapchain_desc.desired_extent = gfx::Extent2D{.width = win_ext.width, .height = win_ext.height};
                        const auto rec_res            = swapchain.recreate(swapchain_desc);
                        if (!rec_res.has_value()) {
                            needs_recreate = true;
                            std::this_thread::sleep_for(std::chrono::milliseconds(16));
                            continue;
                        }
                        needs_recreate = false;
                    }

                    if (render_demo_frame() == FrameOutcome::Failed) {
                        exit_code = 1;
                        break;
                    }
                    update_title(last_submitted_tile, last_draws);
                }
            }

            if (const auto wait_res = device.waitIdle(); !wait_res.has_value()) {
                base::logError("Sandbox", "2D demo waitIdle failed: {}", wait_res.error().format());
                exit_code = 1;
            }
            render2d::destroyTexture2D(device, sprite_sheet);
            static_cast<void>(device.destroySampler(pixel_sampler));
            particle_r2d.destroy(device);
            sprite_batch.destroy(device);

            const auto stats        = device.memoryStats();
            const auto val_errors   = instance.validationErrorCount();
            const auto val_warnings = instance.validationWarningCount();

            if (smoke_mode) {
                if (device.imageCount() != 0u || device.samplerCount() != 0u || device.bindlessTextureCount() != 0u ||
                    device.pipelineCount() != 0u || device.shaderCount() != 0u || device.bufferCount() != 0u ||
                    stats.allocation_count != 0u) {
                    base::logError(
                        "Sandbox",
                        "2D demo smoke leak detected (images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={})",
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
                    base::logError("Sandbox", "2D demo smoke failed with {} validation error(s) and {} warning(s)", val_errors, val_warnings);
                    exit_code = 1;
                }
                if (exit_code == 0) {
                    base::logInfo(
                        "Sandbox",
                        "Phase 8C 2D Tilemap + SpriteAnim smoke passed (tiles={}/{}, heroFrameChanged={}, coinFrameChanged={}, draws={}, frames={}, recreates={}, images={}, samplers={}, bindless={}, pipelines={}, shaders={}, buffers={}, allocations={}, validationErrors={}, validationWarnings={})",
                        last_submitted_tile,
                        total_tiles,
                        hero_frame_changed,
                        coin_frame_changed,
                        last_draws,
                        frames_completed,
                        recreate_count,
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
                base::logError("Sandbox", "2D demo exiting with {} Vulkan validation error(s)", val_errors);
                exit_code = 1;
            }
        }

        window_owner.reset();
        if (context.windowCount() != 0u) {
            base::logError("Sandbox", "Failed to destroy 2D demo window cleanly");
            return 1;
        }
        return exit_code;
    }
    [[nodiscard]] int runPackCommand(std::string_view output_path) {
        auto builder = aru::engine::PakBuilder{};
        constexpr auto shader_names = std::array<std::string_view, 8>{
            "mesh3d.spv", "shadow3d.spv", "grid3d.spv", "gizmo3d.spv",
            "sprite2d.spv", "particle.spv", "postfx.spv", "triangle.spv"
        };
        for (const auto name : shader_names) {
            const auto full_path = resolveLooseShaderPath(name);
            if (std::filesystem::exists(full_path)) {
                if (const auto res = builder.addFile(std::string{"shaders/"} + std::string{name}, static_cast<uint32_t>(aru::engine::AssetKind::ShaderSpirv), full_path); !res) {
                    aru::base::logError("Pack", "Failed adding shader '{}': {}", name, res.error().format());
                    return 1;
                }
            }
        }
        if (std::filesystem::exists("scene_default.arucsn")) {
            static_cast<void>(builder.addFile("scenes/scene_default.arucsn", static_cast<uint32_t>(aru::engine::AssetKind::Scene), "scene_default.arucsn"));
        }
#if defined(ARU_ASSETS_DIR)
        const auto icon_path = std::string{ARU_ASSETS_DIR} + "/icon.png";
        const auto bgm_path  = std::string{ARU_ASSETS_DIR} + "/T-KT.mp3";
#else
        const auto icon_path = std::string{"assets/icon.png"};
        const auto bgm_path  = std::string{"assets/T-KT.mp3"};
#endif
        if (std::filesystem::exists(icon_path)) {
            static_cast<void>(builder.addFile("assets/icon.png", static_cast<uint32_t>(aru::engine::AssetKind::Image), icon_path));
        }
        if (std::filesystem::exists(bgm_path)) {
            static_cast<void>(builder.addFile("assets/T-KT.mp3", static_cast<uint32_t>(aru::engine::AssetKind::Audio), bgm_path));
        }

        if (const auto w_res = builder.writeToFile(output_path); !w_res) {
            aru::base::logError("Pack", "Failed writing ARUPAK '{}': {}", output_path, w_res.error().format());
            return 1;
        }
        auto verify = aru::engine::PakArchive{};
        if (const auto o_res = verify.openFile(output_path); !o_res) {
            aru::base::logError("Pack", "Failed verifying ARUPAK '{}': {}", output_path, o_res.error().format());
            return 1;
        }
        for (const auto& entry : verify.entries()) {
            if (!verify.readEntry(entry.virtual_path, true).has_value()) {
                aru::base::logError("Pack", "CRC-32 verification failed for '{}'", entry.virtual_path);
                return 1;
            }
        }
        const auto file_size = std::filesystem::file_size(std::filesystem::path{output_path});
        aru::base::logInfo("Pack", "ARUPAK bundle built & verified: '{}' (entries={}, bytes={}, verified=true)", output_path, verify.entryCount(), file_size);
        return 0;
    }
}

int main(int argc, char* argv[]) {
    auto smoke_mode  = false;
    auto demo_2d     = false;
    auto scene_path  = std::string_view{};
    auto gltf_path   = std::string_view{};
    auto bgm_path    = std::string_view{};
    auto pack_path     = std::string_view{};
    auto pak_path      = std::string_view{};
    auto stress_frames = uint32_t{0u};
    auto render_mode   = SceneRenderMode::Auto;
    for (auto i = 1; i < argc; ++i) {
        const auto arg = std::string_view{argv[i]};
        if (arg == "--smoke") {
            smoke_mode = true;
        }
        else if (arg == "--demo-2d") {
            demo_2d = true;
        }
        else if (arg == "--stress-test") {
            stress_frames = 180u;
            if (i + 1 < argc) {
                const auto next = std::string_view{argv[i + 1]};
                auto parsed     = uint32_t{0u};
                auto valid_num  = !next.empty();
                for (const auto ch : next) {
                    if (ch < '0' || ch > '9') {
                        valid_num = false;
                        break;
                    }
                    parsed = parsed * 10u + static_cast<uint32_t>(ch - '0');
                }
                if (valid_num) {
                    stress_frames = std::clamp(parsed, uint32_t{30u}, uint32_t{3600u});
                    ++i;
                }
            }
        }
        else if (arg == "--pack") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing output .arupak path after --pack");
                return 1;
            }
            pack_path = std::string_view{argv[++i]};
        }
        else if (arg == "--pak") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing bundle .arupak path after --pak");
                return 1;
            }
            pak_path = std::string_view{argv[++i]};
        }
        else if (arg == "--bgm") {
            if (i + 1 >= argc) {
                aru::base::logError("Sandbox", "Missing audio path after --bgm");
                return 1;
            }
            bgm_path = std::string_view{argv[++i]};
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

    if (!pack_path.empty()) {
        return runPackCommand(pack_path);
    }

    auto mounted_pak = aru::engine::PakArchive{};
    if (!pak_path.empty()) {
        if (const auto res = mounted_pak.openFile(pak_path); !res) {
            aru::base::logError("Sandbox", "Failed to mount ARUPAK '{}': {}", pak_path, res.error().format());
            return 1;
        }
        g_active_pak = &mounted_pak;
        aru::base::logInfo("Sandbox", "Mounted ARUPAK '{}' ({} entries)", pak_path, mounted_pak.entryCount());
    }

    auto exit_code = 0;
    if (!scene_path.empty()) {
        exit_code = runSceneRuntimeMode(scene_path, smoke_mode, render_mode, pak_path);
    }
    else if (demo_2d) {
        exit_code = runDemo2DMode(smoke_mode);
    }
    else {
        exit_code = runEcsArenaMode(smoke_mode || (stress_frames > 0u), render_mode, gltf_path, bgm_path, stress_frames);
    }
    g_active_pak = nullptr;
    return exit_code;
}
