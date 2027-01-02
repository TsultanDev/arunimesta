module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

module aru.engine;

import aru.core;
import aru.renderer;
import :Asset;
import :Behavior;
import :CameraRig;
import :Components;
import :Prefab;
import :Scene;
import :Runtime;

namespace {
    [[nodiscard]] constexpr uint64_t entityKey(aru::engine::EntityId entity) noexcept {
        return (static_cast<uint64_t>(entity.generation) << 32u) | static_cast<uint64_t>(entity.index);
    }

    [[nodiscard]] constexpr aru::render2d::SpriteAnimPlayback toSpriteAnimPlayback(aru::engine::SpritePlaybackMode mode) noexcept {
        switch (mode) {
            case aru::engine::SpritePlaybackMode::Once:
                return aru::render2d::SpriteAnimPlayback::Once;
            case aru::engine::SpritePlaybackMode::PingPong:
                return aru::render2d::SpriteAnimPlayback::PingPong;
            case aru::engine::SpritePlaybackMode::Loop:
            default:
                return aru::render2d::SpriteAnimPlayback::Loop;
        }
    }

    [[nodiscard]] constexpr aru::renderer::ParticleShape toParticleShape(aru::engine::ParticleShapeKind shape) noexcept {
        switch (shape) {
            case aru::engine::ParticleShapeKind::Spark:
                return aru::renderer::ParticleShape::Spark;
            case aru::engine::ParticleShapeKind::Quad:
                return aru::renderer::ParticleShape::Quad;
            case aru::engine::ParticleShapeKind::SoftCircle:
            default:
                return aru::renderer::ParticleShape::SoftCircle;
        }
    }

    [[nodiscard]] bool readBinaryFile(const std::filesystem::path& path, std::vector<std::byte>& out_bytes) {
        auto file = std::ifstream{path, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return false;
        }
        const auto end_pos = file.tellg();
        if (end_pos <= 0) {
            return false;
        }
        const auto file_size = static_cast<size_t>(end_pos);
        file.seekg(0, std::ios::beg);
        if (!file.good()) {
            return false;
        }
        out_bytes.resize(file_size);
        file.read(reinterpret_cast<char*>(out_bytes.data()), static_cast<std::streamsize>(file_size));
        if (file.bad() || static_cast<size_t>(file.gcount()) != file_size) {
            out_bytes.clear();
            return false;
        }
        return true;
    }

    [[nodiscard]] std::string joinPathString(std::string_view base_dir, std::string_view rel_path) {
        if (rel_path.empty()) {
            return {};
        }
        const auto rel = std::filesystem::path{rel_path};
        if (rel.is_absolute() || base_dir.empty()) {
            return rel.generic_string();
        }
        return (std::filesystem::path{base_dir} / rel).generic_string();
    }

    [[nodiscard]] bool tryReadFromRegistry(
        aru::engine::AssetRegistry* assets,
        aru::engine::AssetKind      kind,
        std::string_view            uri,
        std::vector<std::byte>&     out_bytes
    ) {
        if (assets == nullptr || uri.empty()) {
            return false;
        }
        const auto id = assets->loadSync(kind, uri);
        if (!id.isValid() || assets->status(id) != aru::engine::AssetStatus::Ready) {
            return false;
        }
        const auto data = assets->bytes(id);
        if (data.empty()) {
            return false;
        }
        out_bytes.assign(data.begin(), data.end());
        return true;
    }

    [[nodiscard]] bool readShaderSpirv(
        aru::engine::AssetRegistry* assets,
        std::string_view            shader_dir,
        std::string_view            filename,
        std::vector<uint32_t>&      out_words
    ) {
        auto bytes = std::vector<std::byte>{};
        auto found = false;

        if (assets != nullptr && assets->mountedPakCount() > 0u) {
            const auto candidates = std::array<std::string, 3>{
                std::string{"shaders/"} + std::string{filename},
                std::string{filename},
                joinPathString(shader_dir, filename)
            };
            for (const auto& uri : candidates) {
                if (!uri.empty() && tryReadFromRegistry(assets, aru::engine::AssetKind::ShaderSpirv, uri, bytes)) {
                    found = true;
                    break;
                }
            }
        }

        if (!found) {
            const auto disk_candidates = std::array<std::filesystem::path, 4>{
                !shader_dir.empty() ? (std::filesystem::path{shader_dir} / filename) : std::filesystem::path{},
                std::filesystem::path{"shaders"} / filename,
                std::filesystem::path{"../shaders"} / filename,
                std::filesystem::path{"../../shaders"} / filename
            };
            for (const auto& path : disk_candidates) {
                if (!path.empty() && readBinaryFile(path, bytes)) {
                    found = true;
                    break;
                }
            }
        }

        if (!found && assets != nullptr) {
            const auto fallback_uri = std::string{"shaders/"} + std::string{filename};
            found                   = tryReadFromRegistry(assets, aru::engine::AssetKind::ShaderSpirv, fallback_uri, bytes);
        }

        if (!found || bytes.empty() || (bytes.size() % sizeof(uint32_t)) != 0u) {
            out_words.clear();
            return false;
        }

        const auto word_count = bytes.size() / sizeof(uint32_t);
        out_words.resize(word_count);
        std::memcpy(out_words.data(), bytes.data(), word_count * sizeof(uint32_t));
        return true;
    }

    [[nodiscard]] bool readAssetBytes(
        aru::engine::AssetRegistry* assets,
        aru::engine::AssetKind      kind,
        std::string_view            base_dir,
        std::string_view            raw_path,
        std::vector<std::byte>&     out_bytes,
        std::string&                out_resolved_path
    ) {
        if (raw_path.empty()) {
            return false;
        }

        const auto normalized_raw = std::filesystem::path{raw_path}.generic_string();
        const auto joined         = joinPathString(base_dir, raw_path);

        if (assets != nullptr && assets->mountedPakCount() > 0u) {
            if (!joined.empty() && tryReadFromRegistry(assets, kind, joined, out_bytes)) {
                out_resolved_path = joined;
                return true;
            }
            if (tryReadFromRegistry(assets, kind, normalized_raw, out_bytes)) {
                out_resolved_path = normalized_raw;
                return true;
            }
        }

        const auto disk_candidates = std::array<std::string, 2>{joined, normalized_raw};
        for (const auto& candidate : disk_candidates) {
            if (candidate.empty()) {
                continue;
            }
            const auto path = std::filesystem::path{candidate};
            if (readBinaryFile(path, out_bytes)) {
                out_resolved_path = path.generic_string();
                return true;
            }
        }

        if (assets != nullptr) {
            if (tryReadFromRegistry(assets, kind, normalized_raw, out_bytes)) {
                out_resolved_path = normalized_raw;
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] std::string resolveDiskPath(std::string_view base_dir, std::string_view raw_path) {
        if (raw_path.empty()) {
            return {};
        }
        const auto joined = joinPathString(base_dir, raw_path);
        auto ec = std::error_code{};
        if (!joined.empty() && std::filesystem::exists(std::filesystem::path{joined}, ec) && !ec) {
            return joined;
        }
        ec.clear();
        const auto direct = std::filesystem::path{raw_path};
        if (std::filesystem::exists(direct, ec) && !ec) {
            return direct.generic_string();
        }
        return !joined.empty() ? joined : direct.generic_string();
    }

    struct BoundModelPrimitive {
        uint32_t                                      material_index{aru::render3d::invalid_gltf_index};
        aru::math::Mat4                               node_matrix{aru::math::Mat4::identity()};
        aru::render3d::GpuMesh                        gpu_mesh{};
        bool                                          is_dynamic{false};
        uint32_t                                      skin_index{aru::render3d::invalid_gltf_index};
        aru::render3d::MeshData                       rest_mesh{};
        aru::render3d::MeshData                       skinned_mesh{};
        std::vector<aru::render3d::SkinVertexWeights> skin_weights{};
    };

    struct BoundModel {
        aru::engine::EntityId                        entity{};
        std::string                                  asset_path{};
        std::vector<BoundModelPrimitive>             primitives{};
        std::vector<aru::render3d::GltfMaterialData> materials{};
        std::vector<aru::render2d::Texture2D>        textures{};
        std::vector<aru::render3d::SkeletonData>     skeletons{};
        std::vector<aru::render3d::AnimationClip>    animations{};
        aru::render3d::AnimationPlayer               anim_player{};
        std::vector<aru::math::Mat4>                 global_matrices_scratch{};
        std::vector<aru::math::Mat4>                 skin_matrices_scratch{};
        bool                                         dirty_skin_upload{false};
        uint32_t                                     override_albedo{aru::graphics::invalid_bindless_index};
        uint32_t                                     override_normal{aru::graphics::invalid_bindless_index};
        uint32_t                                     override_roughness{aru::graphics::invalid_bindless_index};
    };

    struct BoundMeshMaterial {
        aru::engine::EntityId entity{};
        uint32_t              albedo_idx{aru::graphics::invalid_bindless_index};
        uint32_t              normal_idx{aru::graphics::invalid_bindless_index};
        uint32_t              roughness_idx{aru::graphics::invalid_bindless_index};
    };

    struct BoundSpriteAnim {
        aru::engine::EntityId          entity{};
        uint32_t                       bindless_texture_index{aru::graphics::invalid_bindless_index};
        aru::render2d::SpriteAtlasGrid atlas{};
        aru::render2d::SpriteAnimator  animator{};
        bool                           flip_x{false};
        bool                           flip_y{false};
    };

    struct BoundTilemap {
        aru::engine::EntityId       entity{};
        aru::render2d::TilemapLayer layer{};
        bool                        frustum_cull{true};
    };

    struct BoundParticleEmitter {
        aru::engine::EntityId              entity{};
        bool                               is_2d{false};
        bool                               emitting{true};
        aru::renderer::ParticleEmitterDesc desc{};
    };

    struct BoundAudioSource {
        aru::engine::EntityId        entity{};
        aru::audio::AudioClipHandle  clip{};
        aru::audio::AudioVoiceHandle voice{};
        bool                         spatial{false};
        bool                         loop{false};
        bool                         streaming_bgm{false};
        bool                         started{false};
        float                        volume{1.0f};
        float                        pitch{1.0f};
        float                        pan{0.0f};
        float                        min_distance{1.5f};
        float                        max_distance{24.0f};
        float                        rolloff{1.0f};
        aru::audio::AttenuationModel attenuation{aru::audio::AttenuationModel::Inverse};
    };

    struct RuntimeState {
        aru::engine::SceneRuntimeDesc desc{};
        aru::engine::AssetRegistry*   assets{nullptr};
        aru::graphics::Format         swapchain_format{aru::graphics::Format::B8G8R8A8Srgb};
        aru::graphics::Extent2D       extent{1280u, 720u};
        uint32_t                      max_frames_in_flight{2u};
        bool                          gpu_alive{false};

        std::vector<uint32_t> spv_mesh3d{};
        std::vector<uint32_t> spv_shadow3d{};
        std::vector<uint32_t> spv_grid3d{};
        std::vector<uint32_t> spv_gizmo3d{};
        std::vector<uint32_t> spv_sprite2d{};
        std::vector<uint32_t> spv_particle{};
        std::vector<uint32_t> spv_postfx{};

        aru::graphics::SamplerHandle          linear_sampler{};
        aru::render2d::Texture2D              fallback_texture{};
        aru::render2d::Texture2D              icon_texture{};
        aru::render3d::GpuMesh                mesh_pyramid{};
        aru::render3d::GpuMesh                mesh_cube{};
        aru::render3d::GpuMesh                mesh_sphere{};
        aru::render3d::GpuMesh                mesh_plane{};
        aru::graphics::ImageHandle            depth_image{};
        bool                                  depth_initialized{false};
        aru::render3d::Renderer3DHandle       renderer_3d{};
        aru::render2d::SpriteBatchHandle      sprite_batch{};
        aru::renderer::ParticleRendererHandle particle_renderer_3d{};
        aru::renderer::ParticleRendererHandle particle_renderer_2d{};
        aru::renderer::PostProcessorHandle    postfx{};
        aru::renderer::FrameProfilerHandle    profiler{};

        std::unordered_map<std::string, aru::render2d::Texture2D> texture_cache{};
        std::unordered_map<uint64_t, BoundMeshMaterial>           mesh_materials{};
        std::vector<BoundModel>                                   models{};
        std::vector<BoundSpriteAnim>                              sprite_anims{};
        std::unordered_map<uint64_t, size_t>                      sprite_anim_lookup{};
        std::vector<BoundTilemap>                                 tilemaps{};
        std::vector<BoundParticleEmitter>                         emitters{};
        aru::renderer::ParticleSystem                             particles_3d{8192u, 0xA511E9B3u};
        aru::renderer::ParticleSystem                             particles_2d{8192u, 0xC3D2E1F0u};

        aru::audio::AudioEngineHandle                                 audio{};
        std::unordered_map<std::string, aru::audio::AudioClipHandle>  audio_clip_cache{};
        std::vector<BoundAudioSource>                                 audio_sources{};
        bool                                                          audio_muted{false};

        aru::render3d::Camera3D         camera_3d{};
        aru::render2d::Camera2D         camera_2d{};
        bool                            has_camera_rig{false};
        aru::engine::CameraRigComponent camera_rig_cfg{};
        aru::engine::EntityId           camera_rig_entity{};
        aru::engine::EntityId           camera_rig_target{};
        aru::math::Vec3                 prev_rig_target_pos{};
        bool                            has_prev_rig_target_pos{false};
        aru::engine::CameraFollowRig3D  follow_rig_3d{};
        aru::engine::CameraFollowRig2D  follow_rig_2d{};
        float                           pending_shake_trauma{0.0f};

        float                          elapsed_seconds{0.0f};
        bool                           first_step{true};
        aru::engine::SceneRuntimeStats stats{};

        [[nodiscard]] const aru::render3d::GpuMesh* primitiveMesh(aru::engine::PrimitiveMeshKind kind) const noexcept {
            switch (kind) {
                case aru::engine::PrimitiveMeshKind::Pyramid:
                    return mesh_pyramid.isValid() ? &mesh_pyramid : nullptr;
                case aru::engine::PrimitiveMeshKind::Cube:
                    return mesh_cube.isValid() ? &mesh_cube : nullptr;
                case aru::engine::PrimitiveMeshKind::Sphere:
                    return mesh_sphere.isValid() ? &mesh_sphere : nullptr;
                case aru::engine::PrimitiveMeshKind::Plane:
                    return mesh_plane.isValid() ? &mesh_plane : nullptr;
                case aru::engine::PrimitiveMeshKind::None:
                default:
                    return nullptr;
            }
        }
    };

    [[nodiscard]] RuntimeState* asState(void* ptr) noexcept {
        return static_cast<RuntimeState*>(ptr);
    }

    [[nodiscard]] aru::base::Result<void> createDepthImage(RuntimeState& state, aru::graphics::Device& device) {
        if (state.depth_image.isValid()) {
            static_cast<void>(device.destroyImage(state.depth_image));
            state.depth_image = {};
        }
        state.depth_initialized = false;

        const auto safe_extent = aru::graphics::Extent2D{
            .width  = std::max(state.extent.width, 1u),
            .height = std::max(state.extent.height, 1u)
        };
        auto depth_res = device.createImage(aru::graphics::ImageDesc{
            .extent = safe_extent,
            .format = aru::graphics::Format::D32Sfloat,
            .usage  = aru::base::Flags<aru::graphics::ImageUsageFlag>{aru::graphics::ImageUsageFlag::DepthStencilAttachment}
        });
        if (!depth_res) {
            return std::unexpected(std::move(depth_res.error()));
        }
        state.depth_image = *depth_res;
        return {};
    }

    [[nodiscard]] aru::base::Result<void> createPostProcessorIfEnabled(RuntimeState& state, aru::graphics::Device& device) {
        if (state.postfx) {
            state.postfx->destroy(device);
            state.postfx.reset();
        }
        if (!state.desc.enable_postfx || state.spv_postfx.empty()) {
            return {};
        }
        const auto safe_extent = aru::graphics::Extent2D{
            .width  = std::max(state.extent.width, 1u),
            .height = std::max(state.extent.height, 1u)
        };
        auto pf_res = aru::renderer::createPostProcessor(device, aru::renderer::PostProcessorDesc{
            .output_format      = state.swapchain_format,
            .extent             = safe_extent,
            .shader_spirv_words = state.spv_postfx
        });
        if (!pf_res) {
            aru::base::logWarn("Runtime", "PostProcessor creation failed ({}); continuing without PostFX.", pf_res.error().message);
            return {};
        }
        state.postfx = std::move(*pf_res);
        return {};
    }

    [[nodiscard]] aru::base::Result<void> createRenderer3DPipelines(RuntimeState& state, aru::graphics::Device& device) {
        if (state.renderer_3d) {
            state.renderer_3d->destroy(device);
            state.renderer_3d.reset();
        }
        if (state.particle_renderer_3d) {
            state.particle_renderer_3d->destroy(device);
            state.particle_renderer_3d.reset();
        }

        const auto scene_color_format = state.postfx ? aru::graphics::Format::R16G16B16A16Sfloat : state.swapchain_format;

        if (!state.spv_mesh3d.empty() && !state.spv_grid3d.empty() && !state.spv_gizmo3d.empty()) {
            const auto shadow_words = (state.desc.enable_shadows && !state.spv_shadow3d.empty())
                                          ? std::span<const uint32_t>{state.spv_shadow3d}
                                          : std::span<const uint32_t>{};
            auto r3d_res            = aru::render3d::createRenderer3D(device, aru::render3d::Renderer3DDesc{
                .color_format          = scene_color_format,
                .depth_format          = aru::graphics::Format::D32Sfloat,
                .mesh_spirv_words      = state.spv_mesh3d,
                .grid_spirv_words      = state.spv_grid3d,
                .gizmo_spirv_words     = state.spv_gizmo3d,
                .max_frames_in_flight  = state.max_frames_in_flight,
                .initial_draw_capacity = 256u,
                .shadow_spirv_words    = shadow_words,
                .shadow_map_resolution = 2048u
            });
            if (!r3d_res) {
                return std::unexpected(std::move(r3d_res.error()));
            }
            state.renderer_3d = std::move(*r3d_res);
        }

        if (state.desc.enable_particles && !state.spv_particle.empty()) {
            auto p3d_res = aru::renderer::createParticleRenderer(device, aru::renderer::ParticleRendererDesc{
                .color_format              = scene_color_format,
                .depth_format              = aru::graphics::Format::D32Sfloat,
                .shader_spirv_words        = state.spv_particle,
                .max_frames_in_flight      = state.max_frames_in_flight,
                .initial_particle_capacity = 1024u
            });
            if (!p3d_res) {
                aru::base::logWarn("Runtime", "3D ParticleRenderer creation failed ({}).", p3d_res.error().message);
            }
            else {
                state.particle_renderer_3d = std::move(*p3d_res);
            }
        }

        return {};
    }

    [[nodiscard]] aru::base::Result<void> createRenderer2DPipelines(RuntimeState& state, aru::graphics::Device& device) {
        if (state.sprite_batch) {
            state.sprite_batch->destroy(device);
            state.sprite_batch.reset();
        }
        if (state.particle_renderer_2d) {
            state.particle_renderer_2d->destroy(device);
            state.particle_renderer_2d.reset();
        }

        if (!state.spv_sprite2d.empty()) {
            auto sb_res = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
                .color_format            = state.swapchain_format,
                .shader_spirv_words      = state.spv_sprite2d,
                .max_frames_in_flight    = state.max_frames_in_flight,
                .initial_sprite_capacity = 1024u
            });
            if (!sb_res) {
                return std::unexpected(std::move(sb_res.error()));
            }
            state.sprite_batch = std::move(*sb_res);
        }

        if (state.desc.enable_particles && !state.spv_particle.empty()) {
            auto p2d_res = aru::renderer::createParticleRenderer(device, aru::renderer::ParticleRendererDesc{
                .color_format              = state.swapchain_format,
                .depth_format              = aru::graphics::Format::Unknown,
                .shader_spirv_words        = state.spv_particle,
                .max_frames_in_flight      = state.max_frames_in_flight,
                .initial_particle_capacity = 1024u
            });
            if (!p2d_res) {
                aru::base::logWarn("Runtime", "2D ParticleRenderer creation failed ({}).", p2d_res.error().message);
            }
            else {
                state.particle_renderer_2d = std::move(*p2d_res);
            }
        }

        return {};
    }

    [[nodiscard]] uint32_t loadOrCacheTexture(
        RuntimeState&          state,
        aru::graphics::Device& device,
        std::string_view       raw_path
    ) {
        if (raw_path.empty() || !state.linear_sampler.isValid()) {
            return aru::graphics::invalid_bindless_index;
        }
        const auto key = std::string{raw_path};
        if (const auto it = state.texture_cache.find(key); it != state.texture_cache.end()) {
            if (it->second.isValid() && device.isImageAlive(it->second.image)) {
                return it->second.bindless_index;
            }
            state.texture_cache.erase(it);
        }

        auto bytes    = std::vector<std::byte>{};
        auto resolved = std::string{};
        if (!readAssetBytes(state.assets, aru::engine::AssetKind::Image, state.desc.asset_base_dir, raw_path, bytes, resolved)) {
            aru::base::logWarn("Runtime", "Texture asset not found: '{}'.", raw_path);
            return aru::graphics::invalid_bindless_index;
        }

        auto decoded_res = aru::render2d::decodeImageMemory(bytes);
        if (!decoded_res) {
            aru::base::logWarn("Runtime", "Failed to decode texture '{}': {}.", raw_path, decoded_res.error().message);
            return aru::graphics::invalid_bindless_index;
        }

        auto tex_res = aru::render2d::createTexture2D(device, state.linear_sampler, *decoded_res, aru::graphics::Format::R8G8B8A8Unorm);
        if (!tex_res) {
            aru::base::logWarn("Runtime", "Failed to upload texture '{}': {}.", raw_path, tex_res.error().message);
            return aru::graphics::invalid_bindless_index;
        }

        const auto idx = tex_res->bindless_index;
        state.texture_cache.emplace(key, std::move(*tex_res));
        return idx;
    }

    void releaseBoundModels(RuntimeState& state, aru::graphics::Device& device) noexcept {
        for (auto& model : state.models) {
            for (auto& prim : model.primitives) {
                aru::render3d::destroyMesh(device, prim.gpu_mesh);
            }
            for (auto& tex : model.textures) {
                aru::render2d::destroyTexture2D(device, tex);
            }
        }
        state.models.clear();
    }

    void releaseAudioSources(RuntimeState& state) noexcept {
        if (state.audio) {
            state.audio->stopAll();
            for (const auto& entry : state.audio_clip_cache) {
                if (entry.second.isValid()) {
                    static_cast<void>(state.audio->destroyClip(entry.second));
                }
            }
        }
        state.audio_clip_cache.clear();
        state.audio_sources.clear();
    }

    [[nodiscard]] bool hasBound3DContent(const RuntimeState& state, const aru::engine::Scene& scene) noexcept {
        auto has_mesh = false;
        scene.forEach<aru::engine::TransformComponent, aru::engine::MeshRendererComponent>(
            [&](aru::engine::EntityId, const aru::engine::TransformComponent&, const aru::engine::MeshRendererComponent& mr) noexcept {
                if (mr.visible && mr.mesh_kind != aru::engine::PrimitiveMeshKind::None) {
                    has_mesh = true;
                }
            }
        );
        if (has_mesh) {
            return true;
        }
        for (const auto& model : state.models) {
            if (!model.primitives.empty() && scene.isAlive(model.entity)) {
                const auto* comp = scene.get<aru::engine::ModelComponent>(model.entity);
                if (comp != nullptr && comp->visible) {
                    return true;
                }
            }
        }
        return state.particles_3d.activeCount() > 0u;
    }

    [[nodiscard]] bool hasBound2DContent(const RuntimeState& state, const aru::engine::Scene& scene) noexcept {
        auto has_sprite = false;
        scene.forEach<aru::engine::TransformComponent, aru::engine::SpriteRendererComponent>(
            [&](aru::engine::EntityId, const aru::engine::TransformComponent&, const aru::engine::SpriteRendererComponent& sr) noexcept {
                if (sr.visible) {
                    has_sprite = true;
                }
            }
        );
        if (has_sprite) {
            return true;
        }
        if (!state.tilemaps.empty() || !state.sprite_anims.empty()) {
            return true;
        }
        return state.particles_2d.activeCount() > 0u;
    }

    void emitEmitterParticles(
        RuntimeState&              state,
        const aru::engine::Scene&  scene,
        const BoundParticleEmitter& emitter,
        float                      dt,
        uint32_t                   burst_override
    ) {
        if (!scene.isAlive(emitter.entity)) {
            return;
        }
        auto desc     = emitter.desc;
        desc.position = scene.worldPosition(emitter.entity);
        auto& target  = emitter.is_2d ? state.particles_2d : state.particles_3d;
        if (burst_override > 0u) {
            static_cast<void>(target.emitBurst(desc, burst_override));
        }
        if (emitter.emitting && dt > 0.0f) {
            static_cast<void>(target.emitStream(desc, dt));
        }
    }

    void syncCameraFromScene(RuntimeState& state, const aru::engine::Scene& scene) noexcept {
        auto primary_entity = aru::engine::EntityId{};
        const aru::engine::CameraComponent* primary_cam = nullptr;
        scene.forEach<aru::engine::CameraComponent>(
            [&](aru::engine::EntityId entity, const aru::engine::CameraComponent& cam) noexcept {
                if (primary_cam == nullptr || (cam.primary && (primary_cam == nullptr || !primary_cam->primary))) {
                    primary_entity = entity;
                    primary_cam    = &cam;
                }
            }
        );

        if (primary_cam != nullptr) {
            state.camera_3d.fov_y_radians = primary_cam->fov_y_radians;
            state.camera_3d.near_plane    = primary_cam->near_plane;
            state.camera_3d.far_plane     = primary_cam->far_plane;

            if (!state.has_camera_rig && primary_entity.isValid()) {
                const auto* tr = scene.get<aru::engine::TransformComponent>(primary_entity);
                if (tr != nullptr) {
                    const auto world_pos = scene.worldPosition(primary_entity);
                    const auto q         = aru::math::Quat::fromEuler(tr->rotation_euler.x, tr->rotation_euler.y, tr->rotation_euler.z);
                    const auto forward   = aru::math::normalize(q.rotate({0.0f, 0.0f, -1.0f}));
                    if (aru::math::lengthSquared(world_pos) > 1.0e-4f) {
                        const auto dist = std::clamp(aru::math::length(world_pos), aru::render3d::Camera3D::min_distance, aru::render3d::Camera3D::max_distance);
                        if (aru::math::lengthSquared(forward) > 1.0e-4f) {
                            const auto dir_from_target    = -forward;
                            state.camera_3d.distance      = dist;
                            state.camera_3d.pitch_radians = std::clamp(std::asin(std::clamp(dir_from_target.y, -1.0f, 1.0f)), -aru::render3d::Camera3D::max_pitch, aru::render3d::Camera3D::max_pitch);
                            state.camera_3d.yaw_radians   = std::atan2(dir_from_target.x, dir_from_target.z);
                            state.camera_3d.target        = world_pos + forward * dist;
                        }
                    }
                }
            }
        }
    }

    void updateAudioListenerAndVoices(RuntimeState& state, const aru::engine::Scene& scene) noexcept {
        if (!state.audio) {
            return;
        }
        const auto is_only_2d = (state.desc.render_mode == aru::engine::RuntimeRenderMode::Only2D);
        if (is_only_2d) {
            state.audio->setListener2D(state.camera_2d.position);
        }
        else {
            state.audio->setListener(aru::audio::AudioListenerDesc{
                .position = state.camera_3d.position(),
                .forward  = state.camera_3d.forward(),
                .up       = state.camera_3d.up(),
                .velocity = {0.0f, 0.0f, 0.0f}
            });
        }

        for (auto& src : state.audio_sources) {
            if (!src.voice.isValid() || !src.spatial || !scene.isAlive(src.entity)) {
                continue;
            }
            const auto pos = scene.worldPosition(src.entity);
            if (is_only_2d) {
                static_cast<void>(state.audio->setVoicePosition2D(src.voice, {pos.x, pos.y}));
            }
            else {
                static_cast<void>(state.audio->setVoicePosition(src.voice, pos));
            }
        }
        state.audio->update();
    }

    void refreshResourceStats(RuntimeState& state) noexcept {
        state.stats.loaded_textures     = static_cast<uint32_t>(state.texture_cache.size());
        state.stats.loaded_models       = static_cast<uint32_t>(state.models.size());
        state.stats.loaded_audio_clips  = static_cast<uint32_t>(state.audio_clip_cache.size());
        state.stats.camera_rig_active   = state.has_camera_rig;
        if (state.audio) {
            const auto astats               = state.audio->stats();
            state.stats.active_audio_voices = static_cast<uint32_t>(astats.active_voice_count);
        }
        else {
            state.stats.active_audio_voices = 0u;
        }
    }

    void bindModelEntity(
        RuntimeState&                     state,
        aru::graphics::Device&            device,
        aru::engine::EntityId             entity,
        const aru::engine::ModelComponent& comp
    ) {
        if (comp.asset_path.empty()) {
            return;
        }

        auto bytes    = std::vector<std::byte>{};
        auto resolved = std::string{};
        auto gltf_res = aru::base::Result<aru::render3d::GltfAsset>{};

        if (readAssetBytes(state.assets, aru::engine::AssetKind::Model, state.desc.asset_base_dir, comp.asset_path, bytes, resolved)) {
            const auto parent_dir = std::filesystem::path{resolved}.parent_path().generic_string();
            const auto ext        = std::filesystem::path{resolved}.extension().generic_string();
            if (ext == ".gltf" || ext == ".GLTF") {
                const auto disk_path = resolveDiskPath(state.desc.asset_base_dir, comp.asset_path);
                gltf_res             = aru::render3d::loadGltfFile(disk_path);
            }
            else {
                gltf_res = aru::render3d::loadGlbMemory(bytes, parent_dir);
            }
        }
        else {
            const auto disk_path = resolveDiskPath(state.desc.asset_base_dir, comp.asset_path);
            gltf_res             = aru::render3d::loadGltfFile(disk_path);
        }

        if (!gltf_res) {
            aru::base::logWarn("Runtime", "Failed to load model '{}': {}.", comp.asset_path, gltf_res.error().message);
            return;
        }

        auto bound        = BoundModel{};
        bound.entity      = entity;
        bound.asset_path  = comp.asset_path;
        bound.materials   = std::move(gltf_res->materials);
        bound.skeletons   = std::move(gltf_res->skeletons);
        bound.animations  = std::move(gltf_res->animations);

        bound.textures.reserve(gltf_res->images.size());
        for (const auto& img : gltf_res->images) {
            auto tex_res = aru::render2d::createTexture2D(device, state.linear_sampler, img, aru::graphics::Format::R8G8B8A8Unorm);
            if (tex_res) {
                bound.textures.push_back(std::move(*tex_res));
            }
            else {
                bound.textures.push_back(aru::render2d::Texture2D{});
            }
        }

        bound.primitives.reserve(gltf_res->primitives.size());
        for (auto& prim_data : gltf_res->primitives) {
            const auto is_skinned = !prim_data.skin_weights.empty() &&
                                    prim_data.skin_index != aru::render3d::invalid_gltf_index &&
                                    prim_data.skin_index < bound.skeletons.size();
            auto gpu_res = is_skinned
                               ? aru::render3d::uploadDynamicMesh(device, prim_data.mesh)
                               : aru::render3d::uploadMesh(device, prim_data.mesh);
            if (!gpu_res) {
                aru::base::logWarn("Runtime", "Failed to upload model primitive '{}': {}.", prim_data.name, gpu_res.error().message);
                continue;
            }

            auto bound_prim           = BoundModelPrimitive{};
            bound_prim.material_index = prim_data.material_index;
            bound_prim.node_matrix    = prim_data.node_matrix;
            bound_prim.gpu_mesh       = std::move(*gpu_res);
            bound_prim.is_dynamic     = is_skinned;
            bound_prim.skin_index     = prim_data.skin_index;
            if (is_skinned) {
                bound_prim.rest_mesh    = std::move(prim_data.mesh);
                bound_prim.skinned_mesh = bound_prim.rest_mesh;
                bound_prim.skin_weights = std::move(prim_data.skin_weights);
            }
            bound.primitives.push_back(std::move(bound_prim));
        }

        if (bound.primitives.empty()) {
            for (auto& tex : bound.textures) {
                aru::render2d::destroyTexture2D(device, tex);
            }
            return;
        }

        if (!bound.animations.empty()) {
            const auto clip_idx = std::min(comp.animation_clip_index, static_cast<uint32_t>(bound.animations.size() - 1u));
            bound.anim_player.play(clip_idx, comp.animation_loop, true);
            bound.anim_player.speed   = comp.animation_speed;
            bound.anim_player.playing = comp.animation_playing;
        }

        if (!comp.albedo_texture_path.empty()) {
            bound.override_albedo = loadOrCacheTexture(state, device, comp.albedo_texture_path);
        }
        if (!comp.normal_texture_path.empty()) {
            bound.override_normal = loadOrCacheTexture(state, device, comp.normal_texture_path);
        }
        if (!comp.roughness_texture_path.empty()) {
            bound.override_roughness = loadOrCacheTexture(state, device, comp.roughness_texture_path);
        }

        state.models.push_back(std::move(bound));
    }

    void bindAudioEntity(
        RuntimeState&                           state,
        const aru::engine::Scene&               scene,
        aru::engine::EntityId                   entity,
        const aru::engine::AudioSourceComponent& comp
    ) {
        if (!state.audio || comp.clip_path.empty()) {
            return;
        }
        const auto resolved = resolveDiskPath(state.desc.asset_base_dir, comp.clip_path);
        const auto cache_key = resolved + (comp.streaming_bgm ? "|stream" : "|mem");

        auto clip = aru::audio::AudioClipHandle{};
        if (const auto it = state.audio_clip_cache.find(cache_key); it != state.audio_clip_cache.end()) {
            if (state.audio->isClipAlive(it->second)) {
                clip = it->second;
            }
            else {
                state.audio_clip_cache.erase(it);
            }
        }

        if (!clip.isValid()) {
            auto load_res = state.audio->loadClipFile(resolved, comp.streaming_bgm);
            if (!load_res) {
                aru::base::logWarn("Runtime", "Failed to load audio clip '{}': {}.", resolved, load_res.error().message);
                return;
            }
            clip = *load_res;
            state.audio_clip_cache.emplace(cache_key, clip);
        }

        auto bound          = BoundAudioSource{};
        bound.entity        = entity;
        bound.clip          = clip;
        bound.spatial       = comp.spatial;
        bound.loop          = comp.loop;
        bound.streaming_bgm = comp.streaming_bgm;
        bound.volume        = comp.volume;
        bound.pitch         = comp.pitch;
        bound.pan           = comp.pan;
        bound.min_distance  = comp.min_distance;
        bound.max_distance  = comp.max_distance;
        bound.rolloff       = comp.rolloff;
        bound.attenuation   = comp.attenuation;

        if (comp.play_on_start) {
            const auto pos = scene.worldPosition(entity);
            auto play_res  = state.audio->play(clip, aru::audio::AudioPlayDesc{
                .volume       = comp.volume,
                .pitch        = comp.pitch,
                .pan          = comp.pan,
                .loop         = comp.loop,
                .spatial      = comp.spatial,
                .position     = pos,
                .min_distance = comp.min_distance,
                .max_distance = comp.max_distance,
                .rolloff      = comp.rolloff,
                .attenuation  = comp.attenuation
            });
            if (play_res) {
                bound.voice   = *play_res;
                bound.started = true;
            }
        }

        state.audio_sources.push_back(bound);
    }

    [[nodiscard]] bool hookPlayAudio(
        void*                            user_data,
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& node
    ) noexcept {
        auto* state = static_cast<RuntimeState*>(user_data);
        if (state == nullptr || !state->audio) {
            return false;
        }

        const auto  target = scene.findEntityByUid(node.target_entity_uid);
        const auto* comp   = target.isValid() ? scene.get<aru::engine::AudioSourceComponent>(target) : nullptr;
        const auto  has_override_path = !node.string_param.empty();
        if (comp == nullptr && !has_override_path) {
            return false;
        }

        const auto clip_path     = has_override_path ? std::string_view{node.string_param} : std::string_view{comp->clip_path};
        const auto streaming_bgm = has_override_path ? false : comp->streaming_bgm;
        if (clip_path.empty()) {
            return false;
        }

        const auto resolved  = resolveDiskPath(state->desc.asset_base_dir, clip_path);
        const auto cache_key = resolved + (streaming_bgm ? "|stream" : "|mem");

        auto clip = aru::audio::AudioClipHandle{};
        if (const auto it = state->audio_clip_cache.find(cache_key); it != state->audio_clip_cache.end()) {
            if (state->audio->isClipAlive(it->second)) {
                clip = it->second;
            }
            else {
                state->audio_clip_cache.erase(it);
            }
        }
        if (!clip.isValid()) {
            auto load_res = state->audio->loadClipFile(resolved, streaming_bgm);
            if (!load_res) {
                return false;
            }
            clip = *load_res;
            state->audio_clip_cache.emplace(cache_key, clip);
        }

        const auto vol_mult   = (std::isfinite(node.scalar_a) && node.scalar_a > 0.0f) ? std::clamp(node.scalar_a, 0.0f, 4.0f) : 1.0f;
        const auto pitch_mult = (std::isfinite(node.scalar_b) && node.scalar_b > 0.0f) ? std::clamp(node.scalar_b, 0.25f, 4.0f) : 1.0f;
        const auto base_vol   = (comp != nullptr) ? comp->volume : 1.0f;
        const auto base_pitch = (comp != nullptr) ? comp->pitch : 1.0f;
        const auto spatial    = (comp != nullptr) ? comp->spatial : false;
        const auto pos        = target.isValid() ? scene.worldPosition(target) : node.vec_param;

        const auto play_res = state->audio->play(clip, aru::audio::AudioPlayDesc{
            .volume       = std::clamp(base_vol * vol_mult, 0.0f, 4.0f),
            .pitch        = std::clamp(base_pitch * pitch_mult, 0.25f, 4.0f),
            .pan          = (comp != nullptr) ? comp->pan : 0.0f,
            .loop         = false,
            .spatial      = spatial,
            .position     = pos,
            .min_distance = (comp != nullptr) ? comp->min_distance : 1.5f,
            .max_distance = (comp != nullptr) ? comp->max_distance : 24.0f,
            .rolloff      = (comp != nullptr) ? comp->rolloff : 1.0f,
            .attenuation  = (comp != nullptr) ? comp->attenuation : aru::audio::AttenuationModel::Inverse
        });
        return play_res.has_value();
    }

    [[nodiscard]] bool hookEmitParticles(
        void*                            user_data,
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& node
    ) noexcept {
        auto* state = static_cast<RuntimeState*>(user_data);
        if (state == nullptr) {
            return false;
        }

        const auto target = scene.findEntityByUid(node.target_entity_uid);
        if (target.isValid()) {
            for (const auto& emitter : state->emitters) {
                if (emitter.entity != target) {
                    continue;
                }
                const auto* comp          = scene.get<aru::engine::ParticleEmitterComponent>(target);
                const auto  default_burst = (comp != nullptr && comp->burst_count > 0u) ? comp->burst_count : 16u;
                const auto  count         = (std::isfinite(node.scalar_a) && node.scalar_a >= 1.0f)
                                                ? static_cast<uint32_t>(std::min(node.scalar_a, 512.0f))
                                                : default_burst;
                auto desc     = emitter.desc;
                desc.position = scene.worldPosition(target) + node.vec_param;
                auto& sys     = emitter.is_2d ? state->particles_2d : state->particles_3d;
                static_cast<void>(sys.emitBurst(desc, count));
                return true;
            }
            return false;
        }

        const auto count = (std::isfinite(node.scalar_a) && node.scalar_a >= 1.0f)
                               ? static_cast<uint32_t>(std::min(node.scalar_a, 512.0f))
                               : 16u;
        const auto desc = aru::renderer::ParticleEmitterDesc{
            .position               = node.vec_param,
            .shape                  = aru::renderer::ParticleShape::Spark,
            .bindless_texture_index = aru::graphics::invalid_bindless_index,
            .additive               = true
        };
        static_cast<void>(state->particles_3d.emitBurst(desc, count));
        return true;
    }

    [[nodiscard]] bool hookSetAnimation(
        void*                            user_data,
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& node
    ) noexcept {
        auto* state = static_cast<RuntimeState*>(user_data);
        if (state == nullptr) {
            return false;
        }

        const auto target = scene.findEntityByUid(node.target_entity_uid);
        if (!target.isValid()) {
            return false;
        }

        const auto key = entityKey(target);
        if (const auto it = state->sprite_anim_lookup.find(key); it != state->sprite_anim_lookup.end() && it->second < state->sprite_anims.size()) {
            if (const auto* comp = scene.get<aru::engine::SpriteAnimComponent>(target)) {
                auto& bound     = state->sprite_anims[it->second];
                auto  next_clip = bound.animator.clip;
                next_clip.start_frame = comp->start_frame;
                next_clip.frame_count = (comp->frame_count > 0u) ? comp->frame_count : 1u;
                bound.animator.speed   = comp->speed;
                bound.animator.playing = comp->playing;
                bound.animator.play(next_clip, true);
            }
        }

        for (auto& model : state->models) {
            if (model.entity != target) {
                continue;
            }
            if (const auto* comp = scene.get<aru::engine::ModelComponent>(target)) {
                if (!model.animations.empty()) {
                    const auto clip_idx = std::min(comp->animation_clip_index, static_cast<uint32_t>(model.animations.size() - 1u));
                    model.anim_player.play(clip_idx, comp->animation_loop, true);
                    model.anim_player.time_seconds = 0.0f;
                }
                model.anim_player.speed   = comp->animation_speed;
                model.anim_player.playing = comp->animation_playing;
            }
        }
        return true;
    }

    [[nodiscard]] bool hookCameraShake(
        void*                            user_data,
        aru::engine::Scene&,
        const aru::engine::BehaviorNode& node
    ) noexcept {
        auto* state = static_cast<RuntimeState*>(user_data);
        if (state == nullptr) {
            return false;
        }
        const auto trauma = (std::isfinite(node.scalar_a) && node.scalar_a > 0.0f)
                                ? std::clamp(node.scalar_a, 0.0f, 1.0f)
                                : 0.45f;
        state->pending_shake_trauma = std::clamp(state->pending_shake_trauma + trauma, 0.0f, 1.0f);
        return true;
    }

    [[nodiscard]] bool hookSpawnPrefab(
        void*                            user_data,
        aru::engine::Scene&              scene,
        const aru::engine::BehaviorNode& node
    ) noexcept {
        auto* state = static_cast<RuntimeState*>(user_data);
        if (state == nullptr) {
            return false;
        }

        auto prefab_res = aru::base::Result<aru::engine::Prefab>{};
        if (!node.string_param.empty()) {
            auto bytes    = std::vector<std::byte>{};
            auto resolved = std::string{};
            if (readAssetBytes(state->assets, aru::engine::AssetKind::Scene, state->desc.asset_base_dir, node.string_param, bytes, resolved)) {
                const auto text = std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
                prefab_res      = aru::engine::makePrefabFromText(text, node.string_param);
            }
            else {
                const auto disk_path = resolveDiskPath(state->desc.asset_base_dir, node.string_param);
                prefab_res           = aru::engine::loadPrefabFile(disk_path);
            }
        }
        else {
            const auto target = scene.findEntityByUid(node.target_entity_uid);
            if (!target.isValid()) {
                return false;
            }
            prefab_res = aru::engine::captureSubtreeAsPrefab(scene, target);
        }

        if (!prefab_res.has_value()) {
            return false;
        }

        const auto inst_res = aru::engine::instantiatePrefab(scene, *prefab_res, aru::engine::PrefabInstantiateDesc{
            .position_offset  = node.vec_param,
            .include_behavior = false
        });
        if (!inst_res.has_value()) {
            return false;
        }

        for (const auto entity : inst_res->spawned_entities) {
            if (const auto* pe = scene.get<aru::engine::ParticleEmitterComponent>(entity)) {
                auto tex_idx = aru::graphics::invalid_bindless_index;
                if (!pe->texture_path.empty()) {
                    const auto key = resolveDiskPath(state->desc.asset_base_dir, pe->texture_path);
                    if (const auto it = state->texture_cache.find(key); it != state->texture_cache.end()) {
                        tex_idx = it->second.bindless_index;
                    }
                }
                auto bound     = BoundParticleEmitter{};
                bound.entity   = entity;
                bound.is_2d    = pe->is_2d;
                bound.emitting = pe->emitting;
                bound.desc     = aru::renderer::ParticleEmitterDesc{
                    .position               = scene.worldPosition(entity),
                    .position_jitter        = pe->position_jitter,
                    .velocity_min           = pe->velocity_min,
                    .velocity_max           = pe->velocity_max,
                    .gravity                = pe->gravity,
                    .drag                   = pe->drag,
                    .color_start            = pe->color_start,
                    .color_end              = pe->color_end,
                    .size_start             = pe->size_start,
                    .size_end               = pe->size_end,
                    .aspect                 = pe->aspect,
                    .softness               = pe->softness,
                    .rotation_min           = 0.0f,
                    .rotation_max           = 6.2831853f,
                    .angular_velocity_min   = -2.0f,
                    .angular_velocity_max   = 2.0f,
                    .lifetime_min           = pe->lifetime_min,
                    .lifetime_max           = pe->lifetime_max,
                    .emit_rate              = pe->emit_rate,
                    .shape                  = toParticleShape(pe->shape),
                    .bindless_texture_index = tex_idx,
                    .additive               = pe->additive
                };
                if (pe->burst_count > 0u) {
                    emitEmitterParticles(*state, scene, bound, 0.0f, pe->burst_count);
                }
                state->emitters.push_back(bound);
            }
            if (const auto* au = scene.get<aru::engine::AudioSourceComponent>(entity)) {
                bindAudioEntity(*state, scene, entity, *au);
            }
        }
        return true;
    }

    void bindCameraRigEntity(RuntimeState& state, const aru::engine::Scene& scene) noexcept {
        state.has_camera_rig          = false;
        state.camera_rig_entity       = {};
        state.camera_rig_target       = {};
        state.has_prev_rig_target_pos = false;
        state.follow_rig_3d           = {};
        state.follow_rig_2d           = {};

        scene.forEach<aru::engine::CameraRigComponent>(
            [&](aru::engine::EntityId entity, const aru::engine::CameraRigComponent& rig) noexcept {
                if (state.has_camera_rig || !rig.enabled) {
                    return;
                }
                state.has_camera_rig    = true;
                state.camera_rig_entity = entity;
                state.camera_rig_cfg    = rig;
                state.camera_rig_target = (rig.target_entity_uid != 0u) ? scene.findEntityByUid(rig.target_entity_uid) : entity;

                const auto has_target = state.camera_rig_target.isValid() && scene.isAlive(state.camera_rig_target);
                const auto target_pos = has_target ? scene.worldPosition(state.camera_rig_target) : aru::math::Vec3{};
                state.prev_rig_target_pos     = target_pos;
                state.has_prev_rig_target_pos = has_target;

                if (rig.mode == aru::engine::CameraRigMode::Follow2D) {
                    state.follow_rig_2d.target_offset          = {rig.target_offset.x, rig.target_offset.y};
                    state.follow_rig_2d.smooth_time            = rig.smooth_time;
                    state.follow_rig_2d.look_ahead_distance    = rig.look_ahead_distance;
                    state.follow_rig_2d.shake.decay_rate       = rig.shake_decay;
                    state.follow_rig_2d.shake.max_offset       = rig.shake_max_offset;
                    state.follow_rig_2d.shake.max_angle_radians = rig.shake_max_angle;
                    state.follow_rig_2d.shake.frequency        = rig.shake_frequency;
                    state.follow_rig_2d.reset({target_pos.x, target_pos.y}, state.camera_2d.rotation_radians);
                    state.camera_2d.position = state.follow_rig_2d.smoothed_position;
                }
                else {
                    state.follow_rig_3d.target_offset           = rig.target_offset;
                    state.follow_rig_3d.smooth_time             = rig.smooth_time;
                    state.follow_rig_3d.look_ahead_distance     = rig.look_ahead_distance;
                    state.follow_rig_3d.shake.decay_rate        = rig.shake_decay;
                    state.follow_rig_3d.shake.max_offset        = rig.shake_max_offset;
                    state.follow_rig_3d.shake.max_angle_radians = rig.shake_max_angle;
                    state.follow_rig_3d.shake.frequency         = rig.shake_frequency;
                    state.follow_rig_3d.reset(target_pos);
                    state.camera_3d.target        = state.follow_rig_3d.smoothed_target;
                    state.camera_3d.distance      = std::clamp(rig.orbit_distance, aru::render3d::Camera3D::min_distance, aru::render3d::Camera3D::max_distance);
                    state.camera_3d.yaw_radians   = rig.orbit_yaw;
                    state.camera_3d.pitch_radians = std::clamp(rig.orbit_pitch, -aru::render3d::Camera3D::max_pitch, aru::render3d::Camera3D::max_pitch);
                }
            }
        );
    }

    void resetFrameStats(aru::engine::SceneRuntimeStats& stats) noexcept {
        stats.meshes_rendered        = 0u;
        stats.shadow_draws           = 0u;
        stats.models_rendered        = 0u;
        stats.sprites_rendered       = 0u;
        stats.tilemap_tiles_rendered = 0u;
        stats.particles_3d_rendered  = 0u;
        stats.particles_2d_rendered  = 0u;
        stats.point_lights_active    = 0u;
        stats.postfx_draws           = 0u;
        stats.postfx_active          = false;
    }

    [[nodiscard]] aru::base::Result<void> record3DPass(
        RuntimeState&                       state,
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        const aru::graphics::Swapchain&     swapchain,
        uint32_t                            image_index,
        uint32_t                            frame_slot,
        const aru::engine::Scene&           scene,
        aru::graphics::Extent2D             target_extent
    ) {
        const auto& env = scene.environment();

        // Update any dirty skeletal mesh vertex buffers before recording draw commands.
        for (auto& model : state.models) {
            if (!model.dirty_skin_upload) {
                continue;
            }
            for (const auto& prim : model.primitives) {
                if (prim.is_dynamic && prim.gpu_mesh.isValid() && !prim.skinned_mesh.vertices.empty()) {
                    static_cast<void>(aru::render3d::updateDynamicMeshVertices(device, prim.gpu_mesh, prim.skinned_mesh.vertices));
                }
            }
            model.dirty_skin_upload = false;
        }

        auto lighting = aru::render3d::SceneLighting3D{};
        scene.forEach<aru::engine::LightComponent>(
            [&](aru::engine::EntityId, const aru::engine::LightComponent& light) noexcept {
                if (light.enabled) {
                    lighting.light_direction = light.direction;
                    lighting.light_intensity = light.intensity;
                    lighting.sky_color       = light.sky_color;
                    lighting.ground_color    = light.ground_color;
                }
            }
        );

        lighting.shadow = aru::render3d::ShadowConfig3D{
            .enabled           = state.desc.enable_shadows && env.shadow_enabled && state.renderer_3d->isShadowMapSupported(),
            .ortho_half_extent = env.shadow_ortho_half_extent,
            .near_plane        = env.shadow_near_plane,
            .far_plane         = env.shadow_far_plane,
            .depth_bias        = env.shadow_depth_bias,
            .shadow_strength   = env.shadow_strength,
            .focus_center      = env.shadow_focus_center
        };

        auto pl_count = uint32_t{0u};
        scene.forEach<aru::engine::TransformComponent, aru::engine::PointLightComponent>(
            [&](aru::engine::EntityId entity, const aru::engine::TransformComponent&, const aru::engine::PointLightComponent& pl) noexcept {
                if (!pl.enabled || pl_count >= aru::render3d::max_point_lights) {
                    return;
                }
                lighting.point_lights[pl_count] = aru::render3d::PointLight3D{
                    .position  = scene.worldPosition(entity),
                    .radius    = pl.radius,
                    .color     = pl.color,
                    .intensity = pl.intensity
                };
                ++pl_count;
            }
        );
        lighting.point_light_count      = pl_count;
        state.stats.point_lights_active = pl_count;

        auto cam3d          = state.camera_3d;
        cam3d.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};

        state.renderer_3d->begin(cam3d, lighting);

        auto mesh_count = uint32_t{0u};
        scene.forEach<aru::engine::TransformComponent, aru::engine::MeshRendererComponent>(
            [&](aru::engine::EntityId entity, const aru::engine::TransformComponent&, const aru::engine::MeshRendererComponent& mr) {
                if (!mr.visible) {
                    return;
                }
                const auto* gpu_mesh = state.primitiveMesh(mr.mesh_kind);
                if (gpu_mesh == nullptr) {
                    return;
                }

                auto draw_desc         = aru::render3d::MeshDrawDesc{};
                draw_desc.model_matrix = scene.worldMatrix(entity);
                draw_desc.base_color   = mr.color;
                draw_desc.rim_color    = mr.rim_color;
                draw_desc.rim_power    = mr.rim_power;

                if (const auto* mat = scene.get<aru::engine::MeshMaterialComponent>(entity)) {
                    draw_desc.roughness       = mat->roughness;
                    draw_desc.metallic        = mat->metallic;
                    draw_desc.normal_strength = mat->normal_strength;
                    draw_desc.uv_scale        = mat->uv_scale;
                    if (const auto it = state.mesh_materials.find(entityKey(entity)); it != state.mesh_materials.end()) {
                        draw_desc.albedo_texture_index    = it->second.albedo_idx;
                        draw_desc.normal_texture_index    = it->second.normal_idx;
                        draw_desc.roughness_texture_index = it->second.roughness_idx;
                    }
                }

                state.renderer_3d->drawMesh(*gpu_mesh, draw_desc);
                ++mesh_count;
            }
        );

        auto model_count = uint32_t{0u};
        for (const auto& model : state.models) {
            if (!scene.isAlive(model.entity)) {
                continue;
            }
            const auto* comp = scene.get<aru::engine::ModelComponent>(model.entity);
            if (comp == nullptr || !comp->visible) {
                continue;
            }
            const auto world = scene.worldMatrix(model.entity);
            for (const auto& prim : model.primitives) {
                if (!prim.gpu_mesh.isValid()) {
                    continue;
                }
                auto draw_desc         = aru::render3d::MeshDrawDesc{};
                draw_desc.model_matrix = world * prim.node_matrix;
                draw_desc.base_color   = comp->base_color;
                draw_desc.roughness    = comp->roughness;
                draw_desc.metallic     = comp->metallic;
                draw_desc.normal_strength = comp->normal_strength;
                draw_desc.uv_scale     = comp->uv_scale;

                if (prim.material_index != aru::render3d::invalid_gltf_index && prim.material_index < model.materials.size()) {
                    const auto& m         = model.materials[prim.material_index];
                    draw_desc.base_color  = {
                        m.base_color_factor.x * comp->base_color.x,
                        m.base_color_factor.y * comp->base_color.y,
                        m.base_color_factor.z * comp->base_color.z,
                        m.base_color_factor.w * comp->base_color.w
                    };
                    draw_desc.roughness       = m.roughness_factor;
                    draw_desc.metallic        = m.metallic_factor;
                    draw_desc.normal_strength = m.normal_scale;

                    if (m.albedo_image_index != aru::render3d::invalid_gltf_index && m.albedo_image_index < model.textures.size() && model.textures[m.albedo_image_index].isValid()) {
                        draw_desc.albedo_texture_index = model.textures[m.albedo_image_index].bindless_index;
                    }
                    if (m.normal_image_index != aru::render3d::invalid_gltf_index && m.normal_image_index < model.textures.size() && model.textures[m.normal_image_index].isValid()) {
                        draw_desc.normal_texture_index = model.textures[m.normal_image_index].bindless_index;
                    }
                    if (m.roughness_image_index != aru::render3d::invalid_gltf_index && m.roughness_image_index < model.textures.size() && model.textures[m.roughness_image_index].isValid()) {
                        draw_desc.roughness_texture_index = model.textures[m.roughness_image_index].bindless_index;
                    }
                }

                if (model.override_albedo != aru::graphics::invalid_bindless_index) {
                    draw_desc.albedo_texture_index = model.override_albedo;
                }
                if (model.override_normal != aru::graphics::invalid_bindless_index) {
                    draw_desc.normal_texture_index = model.override_normal;
                }
                if (model.override_roughness != aru::graphics::invalid_bindless_index) {
                    draw_desc.roughness_texture_index = model.override_roughness;
                }

                state.renderer_3d->drawMesh(prim.gpu_mesh, draw_desc);
            }
            ++model_count;
        }

        state.renderer_3d->end();
        state.stats.meshes_rendered = mesh_count;
        state.stats.models_rendered = model_count;

        if (!state.depth_initialized) {
            if (const auto t_res = cmd.transitionImage(state.depth_image, aru::graphics::ImageLayout::Undefined, aru::graphics::ImageLayout::DepthStencilAttachment); !t_res) {
                return std::unexpected(t_res.error());
            }
            state.depth_initialized = true;
        }

        if (lighting.shadow.enabled) {
            const auto shadow_res = state.renderer_3d->flushShadowMap(device, cmd, frame_slot);
            if (!shadow_res) {
                return std::unexpected(shadow_res.error());
            }
            state.stats.shadow_draws = *shadow_res;
        }
        else {
            if (const auto up_res = state.renderer_3d->uploadFrameData(device, frame_slot); !up_res) {
                return std::unexpected(up_res.error());
            }
            state.stats.shadow_draws = 0u;
        }

        const auto color_att = aru::graphics::ColorAttachmentDesc{
            .load_op     = aru::graphics::LoadOp::Clear,
            .store_op    = aru::graphics::StoreOp::Store,
            .clear_color = {env.clear_color.x, env.clear_color.y, env.clear_color.z, env.clear_color.w}
        };
        const auto depth_att = aru::graphics::DepthAttachmentDesc{
            .load_op     = aru::graphics::LoadOp::Clear,
            .store_op    = aru::graphics::StoreOp::DontCare,
            .clear_value = {.depth = 1.0f, .stencil = 0u}
        };

        if (state.postfx) {
            if (const auto b_res = state.postfx->beginHdrScenePass(cmd, state.depth_image, color_att, depth_att); !b_res) {
                return std::unexpected(b_res.error());
            }
        }
        else {
            if (const auto b_res = cmd.beginSwapchainRendering(swapchain, image_index, color_att, state.depth_image, depth_att); !b_res) {
                return std::unexpected(b_res.error());
            }
        }

        const auto mesh_res = state.renderer_3d->flushMeshes(device, cmd, frame_slot, target_extent, false);
        if (!mesh_res) {
            cmd.endRendering();
            return std::unexpected(mesh_res.error());
        }

        if (state.particle_renderer_3d && state.particles_3d.activeCount() > 0u) {
            const auto p_res = state.particle_renderer_3d->flush3D(device, cmd, frame_slot, target_extent, cam3d, state.particles_3d);
            if (!p_res) {
                cmd.endRendering();
                return std::unexpected(p_res.error());
            }
            state.stats.particles_3d_rendered = state.particle_renderer_3d->lastRenderedParticleCount();
        }

        cmd.endRendering();

        if (state.postfx) {
            const auto pf_settings = aru::renderer::PostFxSettings{
                .enabled         = env.postfx_enabled,
                .bloom_enabled   = env.bloom_enabled,
                .fxaa_enabled    = env.fxaa_enabled,
                .bloom_threshold = env.bloom_threshold,
                .bloom_knee      = env.bloom_knee,
                .bloom_intensity = env.bloom_intensity,
                .exposure        = env.exposure,
                .fxaa_span_max   = env.fxaa_span_max
            };
            const auto pf_res = state.postfx->executeToSwapchain(cmd, swapchain, image_index, pf_settings);
            if (!pf_res) {
                return std::unexpected(pf_res.error());
            }
            state.stats.postfx_draws  = *pf_res;
            state.stats.postfx_active = pf_settings.enabled;
        }

        return {};
    }

    [[nodiscard]] aru::base::Result<void> record2DPass(
        RuntimeState&                       state,
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        const aru::graphics::Swapchain&     swapchain,
        uint32_t                            image_index,
        uint32_t                            frame_slot,
        const aru::engine::Scene&           scene,
        aru::graphics::Extent2D             target_extent,
        bool                                preserve_existing_color
    ) {
        const auto& env = scene.environment();
        auto cam2d          = state.camera_2d;
        cam2d.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};

        state.sprite_batch->begin(cam2d);

        auto tile_count = uint32_t{0u};
        for (const auto& tm : state.tilemaps) {
            tile_count += aru::render2d::submitTilemapToBatch(*state.sprite_batch, tm.layer, cam2d, tm.frustum_cull);
        }
        state.stats.tilemap_tiles_rendered = tile_count;

        auto sprite_count = uint32_t{0u};
        scene.forEach<aru::engine::TransformComponent, aru::engine::SpriteRendererComponent>(
            [&](aru::engine::EntityId entity, const aru::engine::TransformComponent& tr, const aru::engine::SpriteRendererComponent& sr) {
                if (!sr.visible) {
                    return;
                }
                const auto world_pos = scene.worldPosition(entity);
                auto uv_min          = aru::math::Vec2{0.0f, 0.0f};
                auto uv_max          = aru::math::Vec2{1.0f, 1.0f};
                auto tex_index       = (sr.use_icon_texture && state.icon_texture.isValid())
                                           ? state.icon_texture.bindless_index
                                           : state.fallback_texture.bindless_index;

                if (const auto it = state.sprite_anim_lookup.find(entityKey(entity)); it != state.sprite_anim_lookup.end() && it->second < state.sprite_anims.size()) {
                    const auto& anim = state.sprite_anims[it->second];
                    const auto uv    = anim.animator.currentUv(anim.atlas, anim.flip_x, anim.flip_y);
                    uv_min           = uv.uv_min;
                    uv_max           = uv.uv_max;
                    if (anim.bindless_texture_index != aru::graphics::invalid_bindless_index) {
                        tex_index = anim.bindless_texture_index;
                    }
                }

                state.sprite_batch->drawSprite(aru::render2d::SpriteDesc{
                    .position               = {world_pos.x, world_pos.y},
                    .size                   = {sr.size.x * tr.scale.x, sr.size.y * tr.scale.y},
                    .origin                 = sr.origin,
                    .rotation_radians       = tr.rotation_euler.z,
                    .uv_min                 = uv_min,
                    .uv_max                 = uv_max,
                    .color                  = sr.color,
                    .bindless_texture_index = tex_index,
                    .sort_layer             = sr.sort_layer
                });
                ++sprite_count;
            }
        );

        for (const auto& anim : state.sprite_anims) {
            if (!scene.isAlive(anim.entity) || scene.has<aru::engine::SpriteRendererComponent>(anim.entity)) {
                continue;
            }
            const auto* tr = scene.get<aru::engine::TransformComponent>(anim.entity);
            if (tr == nullptr) {
                continue;
            }
            const auto world_pos = scene.worldPosition(anim.entity);
            const auto uv        = anim.animator.currentUv(anim.atlas, anim.flip_x, anim.flip_y);
            const auto tex_index = (anim.bindless_texture_index != aru::graphics::invalid_bindless_index)
                                       ? anim.bindless_texture_index
                                       : state.fallback_texture.bindless_index;
            state.sprite_batch->drawSprite(aru::render2d::SpriteDesc{
                .position               = {world_pos.x, world_pos.y},
                .size                   = {64.0f * tr->scale.x, 64.0f * tr->scale.y},
                .origin                 = {0.5f, 0.5f},
                .rotation_radians       = tr->rotation_euler.z,
                .uv_min                 = uv.uv_min,
                .uv_max                 = uv.uv_max,
                .color                  = {1.0f, 1.0f, 1.0f, 1.0f},
                .bindless_texture_index = tex_index,
                .sort_layer             = 0.0f
            });
            ++sprite_count;
        }

        state.sprite_batch->end();
        state.stats.sprites_rendered = sprite_count;

        const auto color_att = aru::graphics::ColorAttachmentDesc{
            .load_op     = preserve_existing_color ? aru::graphics::LoadOp::Load : aru::graphics::LoadOp::Clear,
            .store_op    = aru::graphics::StoreOp::Store,
            .clear_color = {env.clear_color.x, env.clear_color.y, env.clear_color.z, env.clear_color.w}
        };
        if (const auto b_res = cmd.beginSwapchainRendering(swapchain, image_index, color_att); !b_res) {
            return std::unexpected(b_res.error());
        }

        const auto sb_res = state.sprite_batch->flush(device, cmd, frame_slot, target_extent);
        if (!sb_res) {
            cmd.endRendering();
            return std::unexpected(sb_res.error());
        }

        if (state.particle_renderer_2d && state.particles_2d.activeCount() > 0u) {
            const auto p_res = state.particle_renderer_2d->flush2D(device, cmd, frame_slot, target_extent, cam2d, state.particles_2d);
            if (!p_res) {
                cmd.endRendering();
                return std::unexpected(p_res.error());
            }
            state.stats.particles_2d_rendered = state.particle_renderer_2d->lastRenderedParticleCount();
        }

        cmd.endRendering();
        return {};
    }
}

namespace aru::engine {
    SceneRuntime::~SceneRuntime() noexcept {
        if (native_state != nullptr) {
            auto* state = asState(native_state);
            releaseAudioSources(*state);
            state->audio.reset();
            delete state;
            native_state = nullptr;
        }
    }

    aru::base::Result<SceneRuntimeHandle> createSceneRuntime(
        aru::graphics::Device&  device,
        const SceneRuntimeDesc& desc,
        AssetRegistry*          assets
    ) {
        if (desc.swapchain_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SceneRuntime swapchain_format must not be Unknown.");
        }
        if (desc.extent.width == 0u || desc.extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SceneRuntime extent must be non-zero.");
        }
        if (desc.max_frames_in_flight == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "SceneRuntime max_frames_in_flight must be at least 1.");
        }

        auto* raw_state = new (std::nothrow) RuntimeState();
        if (raw_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate SceneRuntime state.");
        }
        raw_state->desc                 = desc;
        raw_state->assets               = assets;
        raw_state->swapchain_format     = desc.swapchain_format;
        raw_state->extent               = desc.extent;
        raw_state->max_frames_in_flight = desc.max_frames_in_flight;
        raw_state->gpu_alive            = true;
        raw_state->camera_3d.viewport_size = {static_cast<float>(desc.extent.width), static_cast<float>(desc.extent.height)};
        raw_state->camera_2d.viewport_size = {static_cast<float>(desc.extent.width), static_cast<float>(desc.extent.height)};

        auto* raw_runtime = new (std::nothrow) SceneRuntime();
        if (raw_runtime == nullptr) {
            delete raw_state;
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate SceneRuntime.");
        }
        raw_runtime->native_state = raw_state;
        auto runtime              = aru::base::adoptHandle(raw_runtime);

        // Load SPIR-V shaders (AssetRegistry pak -> desc.shader_dir -> shaders/ fallback).
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "mesh3d.spv", raw_state->spv_mesh3d));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "shadow3d.spv", raw_state->spv_shadow3d));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "grid3d.spv", raw_state->spv_grid3d));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "gizmo3d.spv", raw_state->spv_gizmo3d));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "sprite2d.spv", raw_state->spv_sprite2d));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "particle.spv", raw_state->spv_particle));
        static_cast<void>(readShaderSpirv(assets, desc.shader_dir, "postfx.spv", raw_state->spv_postfx));

        // Linear sampler.
        auto samp_res = device.createSampler(aru::graphics::SamplerDesc{
            .min_filter = aru::graphics::FilterMode::Linear,
            .mag_filter = aru::graphics::FilterMode::Linear,
            .address_u  = aru::graphics::AddressMode::Repeat,
            .address_v  = aru::graphics::AddressMode::Repeat
        });
        if (!samp_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(samp_res.error()));
        }
        raw_state->linear_sampler = *samp_res;

        // Fallback checkerboard texture & optional icon texture.
        const auto checker = aru::render2d::makeCheckerboardImage(64u, 64u, 8u);
        auto fb_tex_res    = aru::render2d::createTexture2D(device, raw_state->linear_sampler, checker, aru::graphics::Format::R8G8B8A8Unorm);
        if (!fb_tex_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(fb_tex_res.error()));
        }
        raw_state->fallback_texture = std::move(*fb_tex_res);

        auto icon_bytes    = std::vector<std::byte>{};
        auto icon_resolved = std::string{};
        if (readAssetBytes(assets, AssetKind::Image, desc.asset_base_dir, "assets/icon.png", icon_bytes, icon_resolved)) {
            if (auto icon_img = aru::render2d::decodeImageMemory(icon_bytes)) {
                if (auto icon_tex = aru::render2d::createTexture2D(device, raw_state->linear_sampler, *icon_img, aru::graphics::Format::R8G8B8A8Unorm)) {
                    raw_state->icon_texture = std::move(*icon_tex);
                }
            }
        }

        // Primitive meshes.
        auto pyr_res = aru::render3d::uploadMesh(device, aru::render3d::makePyramidMesh());
        if (!pyr_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(pyr_res.error()));
        }
        raw_state->mesh_pyramid = std::move(*pyr_res);

        auto cube_res = aru::render3d::uploadMesh(device, aru::render3d::makeCubeMesh());
        if (!cube_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(cube_res.error()));
        }
        raw_state->mesh_cube = std::move(*cube_res);

        auto sph_res = aru::render3d::uploadMesh(device, aru::render3d::makeUvSphereMesh());
        if (!sph_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(sph_res.error()));
        }
        raw_state->mesh_sphere = std::move(*sph_res);

        auto pln_res = aru::render3d::uploadMesh(device, aru::render3d::makePlaneMesh());
        if (!pln_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(pln_res.error()));
        }
        raw_state->mesh_plane = std::move(*pln_res);

        // Depth buffer, PostFX, 3D/2D renderers, optional profiler.
        if (const auto d_res = createDepthImage(*raw_state, device); !d_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(d_res.error()));
        }
        static_cast<void>(createPostProcessorIfEnabled(*raw_state, device));

        if (const auto r3d_res = createRenderer3DPipelines(*raw_state, device); !r3d_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(r3d_res.error()));
        }
        if (const auto r2d_res = createRenderer2DPipelines(*raw_state, device); !r2d_res) {
            runtime->destroy(device);
            return std::unexpected(std::move(r2d_res.error()));
        }

        if (desc.enable_profiler) {
            if (auto prof_res = aru::renderer::createFrameProfiler(device, aru::renderer::FrameProfilerDesc{
                    .max_frames_in_flight = desc.max_frames_in_flight,
                    .max_passes_per_frame = 8u
                })) {
                raw_state->profiler = std::move(*prof_res);
            }
        }

        if (desc.enable_audio) {
            auto audio_res = aru::audio::createAudioEngine(aru::audio::AudioEngineDesc{
                .backend       = desc.audio_null_backend ? aru::audio::AudioBackendMode::Null : aru::audio::AudioBackendMode::Auto,
                .sample_rate   = 48000u,
                .channels      = 2u,
                .max_voices    = 32u,
                .master_volume = 1.0f
            });
            if (!audio_res) {
                aru::base::logWarn("Runtime", "AudioEngine creation failed ({}); continuing silent.", audio_res.error().message);
            }
            else {
                raw_state->audio = std::move(*audio_res);
            }
        }

        return runtime;
    }

    aru::base::Result<void> SceneRuntime::bindScene(aru::graphics::Device& device, Scene& scene) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->gpu_alive) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "SceneRuntime is not active.");
        }

        unbindScene(device);

        // 1. MeshMaterialComponent textures.
        scene.forEach<MeshMaterialComponent>(
            [&](EntityId entity, const MeshMaterialComponent& mat) {
                auto bound   = BoundMeshMaterial{};
                bound.entity = entity;
                if (!mat.albedo_texture_path.empty()) {
                    bound.albedo_idx = loadOrCacheTexture(*state, device, mat.albedo_texture_path);
                }
                if (!mat.normal_texture_path.empty()) {
                    bound.normal_idx = loadOrCacheTexture(*state, device, mat.normal_texture_path);
                }
                if (!mat.roughness_texture_path.empty()) {
                    bound.roughness_idx = loadOrCacheTexture(*state, device, mat.roughness_texture_path);
                }
                state->mesh_materials.emplace(entityKey(entity), bound);
            }
        );

        // 2. ModelComponent (glTF/GLB + skeletal skinning + animation players).
        scene.forEach<ModelComponent>(
            [&](EntityId entity, const ModelComponent& comp) {
                bindModelEntity(*state, device, entity, comp);
            }
        );

        // 3. SpriteAnimComponent.
        scene.forEach<SpriteAnimComponent>(
            [&](EntityId entity, const SpriteAnimComponent& comp) {
                auto bound                   = BoundSpriteAnim{};
                bound.entity                 = entity;
                bound.bindless_texture_index = !comp.texture_path.empty()
                                                   ? loadOrCacheTexture(*state, device, comp.texture_path)
                                                   : state->fallback_texture.bindless_index;
                bound.atlas = aru::render2d::SpriteAtlasGrid{
                    .columns  = (comp.columns > 0u) ? comp.columns : 1u,
                    .rows     = (comp.rows > 0u) ? comp.rows : 1u,
                    .inset_uv = comp.inset_uv
                };
                bound.flip_x = comp.flip_x;
                bound.flip_y = comp.flip_y;
                const auto clip = aru::render2d::SpriteAnimClip{
                    .start_frame = comp.start_frame,
                    .frame_count = (comp.frame_count > 0u) ? comp.frame_count : 1u,
                    .fps         = comp.fps,
                    .playback    = toSpriteAnimPlayback(comp.playback)
                };
                bound.animator.play(clip, true);
                bound.animator.speed   = comp.speed;
                bound.animator.playing = comp.playing;

                const auto idx = state->sprite_anims.size();
                state->sprite_anims.push_back(bound);
                state->sprite_anim_lookup.emplace(entityKey(entity), idx);
            }
        );

        // 4. TilemapComponent.
        scene.forEach<TilemapComponent>(
            [&](EntityId entity, const TilemapComponent& comp) {
                if (comp.width == 0u || comp.height == 0u || comp.tiles.empty()) {
                    return;
                }
                auto bound         = BoundTilemap{};
                bound.entity       = entity;
                bound.frustum_cull = comp.frustum_cull;
                bound.layer.width  = comp.width;
                bound.layer.height = comp.height;
                bound.layer.tile_size = comp.tile_size;
                bound.layer.origin    = comp.origin;
                bound.layer.atlas     = aru::render2d::SpriteAtlasGrid{
                    .columns  = (comp.atlas_columns > 0u) ? comp.atlas_columns : 1u,
                    .rows     = (comp.atlas_rows > 0u) ? comp.atlas_rows : 1u,
                    .inset_uv = comp.inset_uv
                };
                bound.layer.bindless_texture_index = !comp.texture_path.empty()
                                                         ? loadOrCacheTexture(*state, device, comp.texture_path)
                                                         : state->fallback_texture.bindless_index;
                bound.layer.sort_layer = comp.sort_layer;
                bound.layer.tint       = comp.tint;
                bound.layer.visible    = comp.visible;
                bound.layer.tiles      = comp.tiles;
                state->tilemaps.push_back(std::move(bound));
            }
        );

        // 5. ParticleEmitterComponent.
        scene.forEach<ParticleEmitterComponent>(
            [&](EntityId entity, const ParticleEmitterComponent& comp) {
                const auto tex_idx = !comp.texture_path.empty()
                                         ? loadOrCacheTexture(*state, device, comp.texture_path)
                                         : aru::graphics::invalid_bindless_index;
                auto bound    = BoundParticleEmitter{};
                bound.entity  = entity;
                bound.is_2d   = comp.is_2d;
                bound.emitting = comp.emitting;
                bound.desc    = aru::renderer::ParticleEmitterDesc{
                    .position               = scene.worldPosition(entity),
                    .position_jitter        = comp.position_jitter,
                    .velocity_min           = comp.velocity_min,
                    .velocity_max           = comp.velocity_max,
                    .gravity                = comp.gravity,
                    .drag                   = comp.drag,
                    .color_start            = comp.color_start,
                    .color_end              = comp.color_end,
                    .size_start             = comp.size_start,
                    .size_end               = comp.size_end,
                    .aspect                 = comp.aspect,
                    .softness               = comp.softness,
                    .rotation_min           = 0.0f,
                    .rotation_max           = 6.2831853f,
                    .angular_velocity_min   = -2.0f,
                    .angular_velocity_max   = 2.0f,
                    .lifetime_min           = comp.lifetime_min,
                    .lifetime_max           = comp.lifetime_max,
                    .emit_rate              = comp.emit_rate,
                    .shape                  = toParticleShape(comp.shape),
                    .bindless_texture_index = tex_idx,
                    .additive               = comp.additive
                };
                if (comp.burst_count > 0u) {
                    emitEmitterParticles(*state, scene, bound, 0.0f, comp.burst_count);
                }
                state->emitters.push_back(bound);
            }
        );

        // 6. AudioSourceComponent.
        scene.forEach<AudioSourceComponent>(
            [&](EntityId entity, const AudioSourceComponent& comp) {
                bindAudioEntity(*state, scene, entity, comp);
            }
        );

        // 7. CameraRigComponent & primary CameraComponent.
        bindCameraRigEntity(*state, scene);
        syncCameraFromScene(*state, scene);
        updateAudioListenerAndVoices(*state, scene);
        refreshResourceStats(*state);
        return {};
    }

    void SceneRuntime::unbindScene(aru::graphics::Device& device) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return;
        }

        releaseAudioSources(*state);

        if (state->gpu_alive) {
            releaseBoundModels(*state, device);
            for (auto& entry : state->texture_cache) {
                aru::render2d::destroyTexture2D(device, entry.second);
            }
        }
        state->texture_cache.clear();
        state->mesh_materials.clear();
        state->sprite_anims.clear();
        state->sprite_anim_lookup.clear();
        state->tilemaps.clear();
        state->emitters.clear();
        state->particles_3d.clear();
        state->particles_2d.clear();

        state->has_camera_rig          = false;
        state->camera_rig_entity       = {};
        state->camera_rig_target       = {};
        state->has_prev_rig_target_pos = false;
        state->pending_shake_trauma    = 0.0f;
        state->elapsed_seconds         = 0.0f;
        state->first_step              = true;
        refreshResourceStats(*state);
    }

    aru::base::Result<void> SceneRuntime::onSwapchainChanged(
        aru::graphics::Device&  device,
        aru::graphics::Format   new_format,
        aru::graphics::Extent2D new_extent
    ) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->gpu_alive) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "SceneRuntime is not active.");
        }
        if (new_format == aru::graphics::Format::Unknown) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain format must not be Unknown.");
        }
        if (new_extent.width == 0u || new_extent.height == 0u) {
            return {};
        }

        const auto format_changed = (new_format != state->swapchain_format);
        const auto extent_changed = (new_extent != state->extent);
        state->swapchain_format   = new_format;
        state->extent             = new_extent;
        state->camera_3d.viewport_size = {static_cast<float>(new_extent.width), static_cast<float>(new_extent.height)};
        state->camera_2d.viewport_size = {static_cast<float>(new_extent.width), static_cast<float>(new_extent.height)};

        if (extent_changed) {
            if (const auto d_res = createDepthImage(*state, device); !d_res) {
                return std::unexpected(d_res.error());
            }
            if (state->postfx && !format_changed) {
                if (const auto pf_res = state->postfx->resize(device, new_extent); !pf_res) {
                    return std::unexpected(pf_res.error());
                }
            }
        }

        if (format_changed) {
            static_cast<void>(createPostProcessorIfEnabled(*state, device));
            if (const auto r3d_res = createRenderer3DPipelines(*state, device); !r3d_res) {
                return std::unexpected(r3d_res.error());
            }
            if (const auto r2d_res = createRenderer2DPipelines(*state, device); !r2d_res) {
                return std::unexpected(r2d_res.error());
            }
        }

        return {};
    }

    uint32_t SceneRuntime::fixedStep(Scene& scene, const BehaviorInputState& input, float fixed_dt) {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return 0u;
        }
        const auto dt = (std::isfinite(fixed_dt) && fixed_dt > 0.0f) ? fixed_dt : 0.0f;

        const auto just_entered = state->first_step;
        state->first_step       = false;
        state->elapsed_seconds += dt;

        // 1. Behavior graph with Phase 12C runtime hooks.
        const auto behavior_hooks = BehaviorRuntimeHooks{
            .user_data         = state,
            .on_play_audio     = hookPlayAudio,
            .on_emit_particles = hookEmitParticles,
            .on_set_animation  = hookSetAnimation,
            .on_camera_shake   = hookCameraShake,
            .on_spawn_prefab   = hookSpawnPrefab
        };
        const auto actions = evaluateBehaviorStep(scene, input, dt, state->elapsed_seconds, just_entered, &behavior_hooks);
        state->stats.behavior_actions_executed += static_cast<uint64_t>(actions);

        // 2. Sprite animators.
        for (auto& anim : state->sprite_anims) {
            if (const auto* comp = scene.get<SpriteAnimComponent>(anim.entity)) {
                anim.animator.speed   = comp->speed;
                anim.animator.playing = comp->playing;
                anim.flip_x           = comp->flip_x;
                anim.flip_y           = comp->flip_y;
            }
            static_cast<void>(anim.animator.update(dt));
        }

        // 3. Skeletal model animation + CPU skinning (GPU upload happens in recordFrame).
        for (auto& model : state->models) {
            if (!scene.isAlive(model.entity) || model.skeletons.empty()) {
                continue;
            }
            if (const auto* comp = scene.get<ModelComponent>(model.entity)) {
                model.anim_player.speed   = comp->animation_speed;
                model.anim_player.loop    = comp->animation_loop;
                model.anim_player.playing = comp->animation_playing;
            }

            const aru::render3d::AnimationClip* active_clip = nullptr;
            if (!model.animations.empty()) {
                const auto clip_idx = std::min(model.anim_player.clip_index, static_cast<uint32_t>(model.animations.size() - 1u));
                active_clip         = &model.animations[clip_idx];
                static_cast<void>(model.anim_player.update(dt, active_clip->duration));
            }

            auto updated_any = false;
            for (auto& prim : model.primitives) {
                if (!prim.is_dynamic || prim.skin_index >= model.skeletons.size()) {
                    continue;
                }
                const auto& skeleton = model.skeletons[prim.skin_index];
                aru::render3d::evaluateSkeletonPose(
                    skeleton,
                    active_clip,
                    model.anim_player.time_seconds,
                    model.global_matrices_scratch,
                    model.skin_matrices_scratch
                );
                aru::render3d::applySkinningToMesh(
                    prim.rest_mesh,
                    prim.skin_weights,
                    model.skin_matrices_scratch,
                    prim.skinned_mesh
                );
                updated_any = true;
            }
            if (updated_any) {
                model.dirty_skin_upload = true;
            }
        }

        // 4. Particles (3D + 2D).
        for (const auto& emitter : state->emitters) {
            emitEmitterParticles(*state, scene, emitter, dt, 0u);
        }
        state->particles_3d.update(dt);
        state->particles_2d.update(dt);

        // 5. Camera rig (follow + orbit + shake).
        if (state->has_camera_rig) {
            const auto target_alive = state->camera_rig_target.isValid() && scene.isAlive(state->camera_rig_target);
            if (target_alive) {
                const auto target_pos = scene.worldPosition(state->camera_rig_target);
                auto       velocity   = aru::math::Vec3{};
                if (state->has_prev_rig_target_pos && dt > 1.0e-5f) {
                    velocity = (target_pos - state->prev_rig_target_pos) / dt;
                }
                state->prev_rig_target_pos     = target_pos;
                state->has_prev_rig_target_pos = true;

                if (state->camera_rig_cfg.mode == CameraRigMode::Follow2D) {
                    if (state->pending_shake_trauma > 0.0f) {
                        state->follow_rig_2d.shake.addTrauma(state->pending_shake_trauma);
                        state->pending_shake_trauma = 0.0f;
                    }
                    state->follow_rig_2d.update(state->camera_2d, {target_pos.x, target_pos.y}, {velocity.x, velocity.y}, dt);
                }
                else {
                    if (state->pending_shake_trauma > 0.0f) {
                        state->follow_rig_3d.shake.addTrauma(state->pending_shake_trauma);
                        state->pending_shake_trauma = 0.0f;
                    }
                    state->follow_rig_3d.update(state->camera_3d, target_pos, velocity, dt);
                }
            }
        }
        else {
            state->pending_shake_trauma = 0.0f;
        }

        // 6. Audio listener & spatial voices.
        updateAudioListenerAndVoices(*state, scene);
        refreshResourceStats(*state);
        return actions;
    }

    aru::base::Result<void> SceneRuntime::recordFrame(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        const aru::graphics::Swapchain&     swapchain,
        uint32_t                            image_index,
        uint32_t                            frame_slot,
        const Scene&                        scene
    ) {
        auto* state = asState(native_state);
        if (state == nullptr || !state->gpu_alive) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "SceneRuntime is not active.");
        }

        resetFrameStats(state->stats);

        const auto target_extent = swapchain.extent();
        if (target_extent.width == 0u || target_extent.height == 0u) {
            return {};
        }

        // Transition swapchain image into ColorAttachment (caller owns acquire, ColorAttachment->PresentSrc, end, submit, present).
        if (const auto t_res = cmd.transitionSwapchainImage(swapchain, image_index, aru::graphics::ImageLayout::Undefined, aru::graphics::ImageLayout::ColorAttachment); !t_res) {
            return std::unexpected(t_res.error());
        }

        const auto has_3d = hasBound3DContent(*state, scene);
        const auto has_2d = hasBound2DContent(*state, scene);

        auto run_3d = false;
        auto run_2d = false;
        switch (state->desc.render_mode) {
            case RuntimeRenderMode::Only3D:
                run_3d = true;
                run_2d = false;
                break;
            case RuntimeRenderMode::Only2D:
                run_3d = false;
                run_2d = true;
                break;
            case RuntimeRenderMode::Auto:
            default:
                run_3d = has_3d;
                run_2d = has_2d;
                break;
        }

        if (run_3d && !state->renderer_3d) {
            run_3d = false;
        }
        if (run_2d && !state->sprite_batch) {
            run_2d = false;
        }

        auto wrote_swapchain = false;
        if (run_3d) {
            if (const auto r3d = record3DPass(*state, device, cmd, swapchain, image_index, frame_slot, scene, target_extent); !r3d) {
                return std::unexpected(r3d.error());
            }
            wrote_swapchain = true;
        }

        if (run_2d) {
            if (const auto r2d = record2DPass(*state, device, cmd, swapchain, image_index, frame_slot, scene, target_extent, wrote_swapchain); !r2d) {
                return std::unexpected(r2d.error());
            }
            wrote_swapchain = true;
        }

        if (!wrote_swapchain) {
            const auto& env      = scene.environment();
            const auto color_att = aru::graphics::ColorAttachmentDesc{
                .load_op     = aru::graphics::LoadOp::Clear,
                .store_op    = aru::graphics::StoreOp::Store,
                .clear_color = {env.clear_color.x, env.clear_color.y, env.clear_color.z, env.clear_color.w}
            };
            if (const auto b_res = cmd.beginSwapchainRendering(swapchain, image_index, color_att); !b_res) {
                return std::unexpected(b_res.error());
            }
            cmd.endRendering();
        }

        refreshResourceStats(*state);
        return {};
    }

    aru::render3d::Camera3D& SceneRuntime::camera3D() noexcept {
        return asState(native_state)->camera_3d;
    }

    const aru::render3d::Camera3D& SceneRuntime::camera3D() const noexcept {
        return asState(native_state)->camera_3d;
    }

    aru::render2d::Camera2D& SceneRuntime::camera2D() noexcept {
        return asState(native_state)->camera_2d;
    }

    const aru::render2d::Camera2D& SceneRuntime::camera2D() const noexcept {
        return asState(native_state)->camera_2d;
    }

    void SceneRuntime::addCameraShake(float trauma) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr || !(trauma > 0.0f) || !std::isfinite(trauma)) {
            return;
        }
        state->pending_shake_trauma = std::clamp(state->pending_shake_trauma + trauma, 0.0f, 1.0f);
    }

    void SceneRuntime::setAudioMuted(bool muted) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr) {
            return;
        }
        state->audio_muted = muted;
        if (state->audio) {
            state->audio->setMuted(muted);
        }
    }

    bool SceneRuntime::isAudioMuted() const noexcept {
        const auto* state = asState(native_state);
        if (state == nullptr) {
            return false;
        }
        if (state->audio) {
            return state->audio->isMuted();
        }
        return state->audio_muted;
    }

    SceneRuntimeStats SceneRuntime::stats() const noexcept {
        const auto* state = asState(native_state);
        return (state != nullptr) ? state->stats : SceneRuntimeStats{};
    }

    void SceneRuntime::destroy(aru::graphics::Device& device) noexcept {
        auto* state = asState(native_state);
        if (state == nullptr || !state->gpu_alive) {
            return;
        }

        unbindScene(device);

        if (state->profiler) {
            state->profiler->destroy(device);
            state->profiler.reset();
        }
        if (state->postfx) {
            state->postfx->destroy(device);
            state->postfx.reset();
        }
        if (state->particle_renderer_3d) {
            state->particle_renderer_3d->destroy(device);
            state->particle_renderer_3d.reset();
        }
        if (state->particle_renderer_2d) {
            state->particle_renderer_2d->destroy(device);
            state->particle_renderer_2d.reset();
        }
        if (state->sprite_batch) {
            state->sprite_batch->destroy(device);
            state->sprite_batch.reset();
        }
        if (state->renderer_3d) {
            state->renderer_3d->destroy(device);
            state->renderer_3d.reset();
        }

        if (state->depth_image.isValid()) {
            static_cast<void>(device.destroyImage(state->depth_image));
            state->depth_image = {};
        }
        state->depth_initialized = false;

        aru::render3d::destroyMesh(device, state->mesh_pyramid);
        aru::render3d::destroyMesh(device, state->mesh_cube);
        aru::render3d::destroyMesh(device, state->mesh_sphere);
        aru::render3d::destroyMesh(device, state->mesh_plane);

        aru::render2d::destroyTexture2D(device, state->icon_texture);
        aru::render2d::destroyTexture2D(device, state->fallback_texture);

        if (state->linear_sampler.isValid()) {
            static_cast<void>(device.destroySampler(state->linear_sampler));
            state->linear_sampler = {};
        }

        state->audio.reset();
        state->spv_mesh3d.clear();
        state->spv_shadow3d.clear();
        state->spv_grid3d.clear();
        state->spv_gizmo3d.clear();
        state->spv_sprite2d.clear();
        state->spv_particle.clear();
        state->spv_postfx.clear();
        state->gpu_alive = false;
        refreshResourceStats(*state);
    }
}
