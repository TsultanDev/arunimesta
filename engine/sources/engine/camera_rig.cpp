module;
#include <algorithm>
#include <cmath>

module aru.engine;

import aru.core;
import aru.renderer;
import :CameraRig;

namespace {
    [[nodiscard]] bool isFiniteVec2(const aru::math::Vec2& v) noexcept {
        return std::isfinite(v.x) && std::isfinite(v.y);
    }

    [[nodiscard]] bool isFiniteVec3(const aru::math::Vec3& v) noexcept {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    [[nodiscard]] float smoothAlpha(float delta_seconds, float smooth_time) noexcept {
        if (!(delta_seconds > 0.0f) || !std::isfinite(delta_seconds)) {
            return 0.0f;
        }
        if (!(smooth_time > 1.0e-4f) || !std::isfinite(smooth_time)) {
            return 1.0f;
        }
        return 1.0f - std::exp(-delta_seconds / smooth_time);
    }
}

namespace aru::engine {
    void CameraShakeState::addTrauma(float amount) noexcept {
        if (!(amount > 0.0f) || !std::isfinite(amount)) {
            return;
        }
        const auto current = std::isfinite(trauma) ? std::clamp(trauma, 0.0f, 1.0f) : 0.0f;
        trauma             = std::clamp(current + amount, 0.0f, 1.0f);
    }

    void CameraShakeState::reset() noexcept {
        trauma  = 0.0f;
        elapsed = 0.0f;
    }

    CameraShakeSample CameraShakeState::update(float delta_seconds) noexcept {
        if (!std::isfinite(trauma)) {
            trauma = 0.0f;
        }
        else {
            trauma = std::clamp(trauma, 0.0f, 1.0f);
        }

        if (delta_seconds > 0.0f && std::isfinite(delta_seconds)) {
            elapsed += delta_seconds;
            if (!std::isfinite(elapsed) || elapsed > 10000.0f) {
                elapsed = std::fmod(elapsed, 62.831853f);
                if (!std::isfinite(elapsed)) {
                    elapsed = 0.0f;
                }
            }
            const auto safe_decay = (decay_rate > 0.0f && std::isfinite(decay_rate)) ? decay_rate : 0.0f;
            trauma                = std::max(0.0f, trauma - safe_decay * delta_seconds);
        }

        if (trauma <= 1.0e-5f) {
            return CameraShakeSample{};
        }

        const auto amp       = trauma * trauma;
        const auto safe_freq = (frequency > 0.0f && std::isfinite(frequency)) ? frequency : 26.0f;
        const auto t         = elapsed * safe_freq;

        // Irrational-ratio multi-frequency waves avoid repetitive linear shake patterns.
        const auto nx = 0.65f * std::sin(t * 1.000f + 0.7f) + 0.35f * std::sin(t * 1.732f + 2.1f);
        const auto ny = 0.65f * std::sin(t * 1.273f + 1.3f) + 0.35f * std::cos(t * 2.091f + 0.4f);
        const auto nz = 0.60f * std::cos(t * 0.893f + 2.8f) + 0.40f * std::sin(t * 1.519f + 1.1f);
        const auto nr = 0.70f * std::sin(t * 1.414f + 0.2f) + 0.30f * std::cos(t * 2.317f + 1.9f);

        const auto safe_offset = (max_offset > 0.0f && std::isfinite(max_offset)) ? max_offset : 0.0f;
        const auto safe_angle  = (max_angle_radians > 0.0f && std::isfinite(max_angle_radians)) ? max_angle_radians : 0.0f;

        return CameraShakeSample{
            .offset       = {nx * safe_offset * amp, ny * safe_offset * amp, nz * safe_offset * amp},
            .roll_radians = nr * safe_angle * amp
        };
    }

    void CameraFollowRig3D::reset(const aru::math::Vec3& target_pos) noexcept {
        const auto safe_target = isFiniteVec3(target_pos) ? target_pos : aru::math::Vec3{};
        const auto safe_offset = isFiniteVec3(target_offset) ? target_offset : aru::math::Vec3{};
        smoothed_target        = safe_target + safe_offset;
        last_shake_offset      = {};
        initialized            = true;
        shake.reset();
    }

    void CameraFollowRig3D::update(
        aru::render3d::Camera3D& camera,
        const aru::math::Vec3&   target_pos,
        const aru::math::Vec3&   target_velocity,
        float                    delta_seconds
    ) noexcept {
        if (!isFiniteVec3(target_pos)) {
            return;
        }
        const auto safe_offset = isFiniteVec3(target_offset) ? target_offset : aru::math::Vec3{};
        auto       look_ahead  = aru::math::Vec3{};
        if (isFiniteVec3(target_velocity) && look_ahead_distance > 0.0f && std::isfinite(look_ahead_distance)) {
            const auto vel_len_sq = aru::math::lengthSquared(target_velocity);
            if (vel_len_sq > 1.0e-4f) {
                const auto scaled = target_velocity * 0.20f;
                const auto len    = aru::math::length(scaled);
                if (len > look_ahead_distance) {
                    look_ahead = (scaled / len) * look_ahead_distance;
                }
                else {
                    look_ahead = scaled;
                }
            }
        }

        const auto desired = target_pos + safe_offset + look_ahead;
        if (!initialized) {
            smoothed_target = desired;
            initialized     = true;
        }
        else {
            const auto alpha = smoothAlpha(delta_seconds, smooth_time);
            smoothed_target += (desired - smoothed_target) * alpha;
        }

        const auto sample = shake.update(delta_seconds);
        last_shake_offset = sample.offset;
        camera.target     = smoothed_target + last_shake_offset;
    }

    void CameraFollowRig2D::reset(const aru::math::Vec2& target_pos, float base_rotation) noexcept {
        const auto safe_target = isFiniteVec2(target_pos) ? target_pos : aru::math::Vec2{};
        const auto safe_offset = isFiniteVec2(target_offset) ? target_offset : aru::math::Vec2{};
        smoothed_position      = safe_target + safe_offset;
        last_shake_offset      = {};
        base_rotation_radians  = std::isfinite(base_rotation) ? base_rotation : 0.0f;
        initialized            = true;
        shake.reset();
    }

    void CameraFollowRig2D::update(
        aru::render2d::Camera2D& camera,
        const aru::math::Vec2&   target_pos,
        const aru::math::Vec2&   target_velocity,
        float                    delta_seconds
    ) noexcept {
        if (!isFiniteVec2(target_pos)) {
            return;
        }
        const auto safe_offset = isFiniteVec2(target_offset) ? target_offset : aru::math::Vec2{};
        auto       look_ahead  = aru::math::Vec2{};
        if (isFiniteVec2(target_velocity) && look_ahead_distance > 0.0f && std::isfinite(look_ahead_distance)) {
            const auto vel_len_sq = aru::math::lengthSquared(target_velocity);
            if (vel_len_sq > 1.0e-4f) {
                const auto scaled = target_velocity * 0.20f;
                const auto len    = aru::math::length(scaled);
                if (len > look_ahead_distance) {
                    look_ahead = (scaled / len) * look_ahead_distance;
                }
                else {
                    look_ahead = scaled;
                }
            }
        }

        const auto desired = target_pos + safe_offset + look_ahead;
        if (!initialized) {
            smoothed_position = desired;
            initialized       = true;
        }
        else {
            const auto alpha = smoothAlpha(delta_seconds, smooth_time);
            smoothed_position += (desired - smoothed_position) * alpha;
        }

        const auto sample       = shake.update(delta_seconds);
        last_shake_offset       = {sample.offset.x, sample.offset.y};
        camera.position         = smoothed_position + last_shake_offset;
        camera.rotation_radians = (std::isfinite(base_rotation_radians) ? base_rotation_radians : 0.0f) + sample.roll_radians;
    }
}
