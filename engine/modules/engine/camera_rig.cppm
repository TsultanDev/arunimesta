module;
#include <type_traits>

export module aru.engine:CameraRig;

import aru.core;
import aru.renderer;

export namespace aru::engine {
    struct CameraShakeSample {
        aru::math::Vec3 offset{};
        float           roll_radians{0.0f};
    };

    struct CameraShakeState {
        float trauma{0.0f};
        float decay_rate{1.8f};
        float max_offset{0.45f};
        float max_angle_radians{0.045f};
        float frequency{26.0f};
        float elapsed{0.0f};

        void                            addTrauma(float amount) noexcept;
        void                            reset() noexcept;
        [[nodiscard]] CameraShakeSample update(float delta_seconds) noexcept;
    };

    struct CameraFollowRig3D {
        aru::math::Vec3  target_offset{0.0f, 0.55f, 0.0f};
        float            smooth_time{0.16f};
        float            look_ahead_distance{0.65f};
        aru::math::Vec3  smoothed_target{};
        aru::math::Vec3  last_shake_offset{};
        bool             initialized{false};
        CameraShakeState shake{};

        void reset(const aru::math::Vec3& target_pos) noexcept;
        void update(
            aru::render3d::Camera3D& camera,
            const aru::math::Vec3&   target_pos,
            const aru::math::Vec3&   target_velocity,
            float                    delta_seconds
        ) noexcept;
    };

    struct CameraFollowRig2D {
        aru::math::Vec2  target_offset{0.0f, 0.0f};
        float            smooth_time{0.14f};
        float            look_ahead_distance{36.0f};
        aru::math::Vec2  smoothed_position{};
        aru::math::Vec2  last_shake_offset{};
        float            base_rotation_radians{0.0f};
        bool             initialized{false};
        CameraShakeState shake{};

        void reset(const aru::math::Vec2& target_pos, float base_rotation = 0.0f) noexcept;
        void update(
            aru::render2d::Camera2D& camera,
            const aru::math::Vec2&   target_pos,
            const aru::math::Vec2&   target_velocity,
            float                    delta_seconds
        ) noexcept;
    };

    static_assert(std::is_trivially_copyable_v<CameraShakeSample>);
    static_assert(std::is_trivially_copyable_v<CameraShakeState>);
    static_assert(std::is_trivially_copyable_v<CameraFollowRig3D>);
    static_assert(std::is_trivially_copyable_v<CameraFollowRig2D>);
}
