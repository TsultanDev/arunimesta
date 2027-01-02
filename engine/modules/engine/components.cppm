module;
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.engine:Components;

import aru.core;

export namespace aru::engine {
    inline constexpr auto max_tilemap_dimension = uint32_t{1024u};
    inline constexpr auto max_tilemap_cells     = uint32_t{65536u};

    struct SceneEnvironment {
        aru::math::Vec4 clear_color{0.055f, 0.068f, 0.095f, 1.0f};

        bool            shadow_enabled{true};
        float           shadow_ortho_half_extent{10.0f};
        float           shadow_near_plane{0.5f};
        float           shadow_far_plane{40.0f};
        float           shadow_depth_bias{0.0015f};
        float           shadow_strength{0.68f};
        aru::math::Vec3 shadow_focus_center{0.0f, 0.0f, 0.0f};

        bool  postfx_enabled{true};
        bool  bloom_enabled{true};
        bool  fxaa_enabled{true};
        float bloom_threshold{0.75f};
        float bloom_knee{0.45f};
        float bloom_intensity{0.55f};
        float exposure{1.05f};
        float fxaa_span_max{8.0f};

        [[nodiscard]] constexpr bool operator==(const SceneEnvironment&) const noexcept = default;
    };

    struct PointLightComponent {
        aru::math::Vec3 color{1.0f, 0.85f, 0.65f};
        float           intensity{2.0f};
        float           radius{8.0f};
        bool            enabled{true};
    };

    struct MeshMaterialComponent {
        std::string albedo_texture_path{};
        std::string normal_texture_path{};
        std::string roughness_texture_path{};
        float       roughness{0.65f};
        float       metallic{0.0f};
        float       normal_strength{1.0f};
        float       uv_scale{1.0f};
        bool        cast_shadow{true};
    };

    struct ModelComponent {
        std::string     asset_path{};
        std::string     albedo_texture_path{};
        std::string     normal_texture_path{};
        std::string     roughness_texture_path{};
        aru::math::Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        float           roughness{0.65f};
        float           metallic{0.0f};
        float           normal_strength{1.0f};
        float           uv_scale{1.0f};
        uint32_t        animation_clip_index{0u};
        float           animation_speed{1.0f};
        bool            animation_loop{true};
        bool            animation_playing{true};
        bool            cast_shadow{true};
        bool            visible{true};
    };

    enum class SpritePlaybackMode : uint32_t {
        Loop     = 0,
        Once     = 1,
        PingPong = 2
    };

    [[nodiscard]] std::string_view spritePlaybackModeName(SpritePlaybackMode mode) noexcept;
    [[nodiscard]] bool             tryParseSpritePlaybackMode(std::string_view name, SpritePlaybackMode& out_mode) noexcept;

    struct SpriteAnimComponent {
        std::string        texture_path{};
        uint32_t           columns{1u};
        uint32_t           rows{1u};
        float              inset_uv{0.0f};
        uint32_t           start_frame{0u};
        uint32_t           frame_count{1u};
        float              fps{12.0f};
        SpritePlaybackMode playback{SpritePlaybackMode::Loop};
        float              speed{1.0f};
        bool               flip_x{false};
        bool               flip_y{false};
        bool               playing{true};
    };

    struct TilemapComponent {
        std::string           texture_path{};
        uint32_t              width{0u};
        uint32_t              height{0u};
        aru::math::Vec2       tile_size{32.0f, 32.0f};
        aru::math::Vec2       origin{0.0f, 0.0f};
        uint32_t              atlas_columns{1u};
        uint32_t              atlas_rows{1u};
        float                 inset_uv{0.0f};
        float                 sort_layer{0.0f};
        aru::math::Vec4       tint{1.0f, 1.0f, 1.0f, 1.0f};
        bool                  visible{true};
        bool                  frustum_cull{true};
        std::vector<uint32_t> tiles{};
    };

    enum class ParticleShapeKind : uint32_t {
        SoftCircle = 0,
        Spark      = 1,
        Quad       = 2
    };

    [[nodiscard]] std::string_view particleShapeKindName(ParticleShapeKind shape) noexcept;
    [[nodiscard]] bool             tryParseParticleShapeKind(std::string_view name, ParticleShapeKind& out_shape) noexcept;

    struct ParticleEmitterComponent {
        std::string       texture_path{};
        aru::math::Vec3   position_jitter{0.1f, 0.1f, 0.1f};
        aru::math::Vec3   velocity_min{-1.0f, 1.0f, -1.0f};
        aru::math::Vec3   velocity_max{1.0f, 3.0f, 1.0f};
        aru::math::Vec3   gravity{0.0f, -6.0f, 0.0f};
        float             drag{0.5f};
        aru::math::Vec4   color_start{1.0f, 0.9f, 0.4f, 1.0f};
        aru::math::Vec4   color_end{1.0f, 0.3f, 0.1f, 0.0f};
        float             size_start{0.25f};
        float             size_end{0.05f};
        float             aspect{1.0f};
        float             softness{0.75f};
        float             lifetime_min{0.35f};
        float             lifetime_max{0.75f};
        float             emit_rate{24.0f};
        uint32_t          burst_count{0u};
        ParticleShapeKind shape{ParticleShapeKind::SoftCircle};
        bool              additive{false};
        bool              emitting{true};
        bool              is_2d{false};
    };

    [[nodiscard]] std::string_view audioAttenuationName(aru::audio::AttenuationModel model) noexcept;
    [[nodiscard]] bool             tryParseAudioAttenuation(std::string_view name, aru::audio::AttenuationModel& out_model) noexcept;

    struct AudioSourceComponent {
        std::string                  clip_path{};
        float                        volume{1.0f};
        float                        pitch{1.0f};
        float                        pan{0.0f};
        bool                         loop{false};
        bool                         spatial{false};
        bool                         play_on_start{false};
        bool                         streaming_bgm{false};
        float                        min_distance{1.5f};
        float                        max_distance{24.0f};
        float                        rolloff{1.0f};
        aru::audio::AttenuationModel attenuation{aru::audio::AttenuationModel::Inverse};
    };

    enum class CameraRigMode : uint32_t {
        Follow3D = 0,
        Orbit3D  = 1,
        Follow2D = 2
    };

    [[nodiscard]] std::string_view cameraRigModeName(CameraRigMode mode) noexcept;
    [[nodiscard]] bool             tryParseCameraRigMode(std::string_view name, CameraRigMode& out_mode) noexcept;

    struct CameraRigComponent {
        CameraRigMode   mode{CameraRigMode::Follow3D};
        uint64_t        target_entity_uid{0u};
        aru::math::Vec3 target_offset{0.0f, 0.55f, 0.0f};
        float           smooth_time{0.16f};
        float           look_ahead_distance{0.65f};
        float           orbit_distance{11.5f};
        float           orbit_yaw{0.58f};
        float           orbit_pitch{0.46f};
        float           shake_decay{1.8f};
        float           shake_max_offset{0.45f};
        float           shake_max_angle{0.045f};
        float           shake_frequency{26.0f};
        bool            enabled{true};
    };
}
