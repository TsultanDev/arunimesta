module;
#include <algorithm>
#include <cmath>
#include <type_traits>

export module aru.renderer:render3d.Camera3D;

import aru.core;

export namespace aru::render3d {
    struct Ray3D {
        aru::math::Vec3 origin{};
        aru::math::Vec3 direction{0.0f, 0.0f, -1.0f};
    };

    static_assert(std::is_trivially_copyable_v<Ray3D>);

    struct Camera3D {
        aru::math::Vec3 target{0.0f, 0.5f, 0.0f};
        float           distance{5.8f};
        float           yaw_radians{0.62f};
        float           pitch_radians{0.40f};
        float           fov_y_radians{0.78539816f};
        float           near_plane{0.1f};
        float           far_plane{200.0f};
        aru::math::Vec2 viewport_size{1280.0f, 720.0f};

        static constexpr auto min_distance = 0.8f;
        static constexpr auto max_distance = 80.0f;
        static constexpr auto max_pitch    = 1.48f;

        [[nodiscard]] float safeDistance() const noexcept {
            if (!std::isfinite(distance)) {
                return 5.8f;
            }
            return std::clamp(distance, min_distance, max_distance);
        }

        [[nodiscard]] float aspectRatio() const noexcept {
            const auto width  = std::max(viewport_size.x, 1.0f);
            const auto height = std::max(viewport_size.y, 1.0f);
            return width / height;
        }

        [[nodiscard]] aru::math::Vec3 position() const noexcept {
            const auto pitch  = std::clamp(std::isfinite(pitch_radians) ? pitch_radians : 0.40f, -max_pitch, max_pitch);
            const auto yaw    = std::isfinite(yaw_radians) ? yaw_radians : 0.62f;
            const auto cos_p  = std::cos(pitch);
            const auto dist   = safeDistance();
            const auto offset = aru::math::Vec3{
                cos_p * std::sin(yaw) * dist,
                std::sin(pitch) * dist,
                cos_p * std::cos(yaw) * dist
            };
            return target + offset;
        }

        [[nodiscard]] aru::math::Vec3 forward() const noexcept {
            const auto dir = aru::math::normalize(target - position());
            if (aru::math::lengthSquared(dir) <= aru::math::epsilon) {
                return {0.0f, 0.0f, -1.0f};
            }
            return dir;
        }

        [[nodiscard]] aru::math::Vec3 right() const noexcept {
            const auto r = aru::math::cross(forward(), {0.0f, 1.0f, 0.0f});
            if (aru::math::lengthSquared(r) <= aru::math::epsilon) {
                return {1.0f, 0.0f, 0.0f};
            }
            return aru::math::normalize(r);
        }

        [[nodiscard]] aru::math::Vec3 up() const noexcept {
            return aru::math::cross(right(), forward());
        }

        [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept {
            return aru::math::Mat4::lookAt(position(), target, {0.0f, 1.0f, 0.0f});
        }

        [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept {
            const auto safe_near = std::max(std::isfinite(near_plane) ? near_plane : 0.1f, 0.01f);
            const auto safe_far  = std::max(std::isfinite(far_plane) ? far_plane : 200.0f, safe_near + 1.0f);
            const auto safe_fov  = std::clamp(std::isfinite(fov_y_radians) ? fov_y_radians : 0.78539816f, 0.05f, 3.0f);
            return aru::math::Mat4::perspective(safe_fov, aspectRatio(), safe_near, safe_far, true);
        }

        [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept {
            return projectionMatrix() * viewMatrix();
        }

        [[nodiscard]] Ray3D screenPointToRay(aru::math::Vec2 local_pixel) const noexcept {
            const auto w        = std::max(viewport_size.x, 1.0f);
            const auto h        = std::max(viewport_size.y, 1.0f);
            const auto ndc_x    = (2.0f * local_pixel.x / w) - 1.0f;
            const auto ndc_y    = 1.0f - (2.0f * local_pixel.y / h);
            const auto safe_fov = std::clamp(std::isfinite(fov_y_radians) ? fov_y_radians : 0.78539816f, 0.05f, 3.0f);
            const auto tan_half = std::tan(safe_fov * 0.5f);
            const auto dir      = aru::math::normalize(
                forward() + right() * (ndc_x * aspectRatio() * tan_half) + up() * (ndc_y * tan_half)
            );
            return Ray3D{
                .origin    = position(),
                .direction = (aru::math::lengthSquared(dir) > aru::math::epsilon) ? dir : forward()
            };
        }

        void orbit(float delta_yaw, float delta_pitch) noexcept {
            if (std::isfinite(delta_yaw)) {
                yaw_radians += delta_yaw;
            }
            if (std::isfinite(delta_pitch)) {
                pitch_radians = std::clamp(pitch_radians + delta_pitch, -max_pitch, max_pitch);
            }
        }

        void pan(float delta_right, float delta_up) noexcept {
            const auto dr = std::isfinite(delta_right) ? delta_right : 0.0f;
            const auto du = std::isfinite(delta_up) ? delta_up : 0.0f;
            target += right() * dr + up() * du;
        }

        void zoom(float factor) noexcept {
            if (!(factor > 0.0f) || !std::isfinite(factor)) {
                return;
            }
            distance = std::clamp(safeDistance() * factor, min_distance, max_distance);
        }

        constexpr void reset() noexcept {
            target        = {0.0f, 0.5f, 0.0f};
            distance      = 5.8f;
            yaw_radians   = 0.62f;
            pitch_radians = 0.40f;
            fov_y_radians = 0.78539816f;
            near_plane    = 0.1f;
            far_plane     = 200.0f;
        }
    };

    static_assert(std::is_trivially_copyable_v<Camera3D>);
}
