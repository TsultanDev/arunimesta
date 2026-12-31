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
        float           yawRadians{0.62f};
        float           pitchRadians{0.40f};
        float           fovYRadians{0.78539816f};
        float           nearPlane{0.1f};
        float           farPlane{200.0f};
        aru::math::Vec2 viewportSize{1280.0f, 720.0f};

        static constexpr float minDistance = 0.8f;
        static constexpr float maxDistance = 80.0f;
        static constexpr float maxPitch    = 1.48f;

        [[nodiscard]] float safeDistance() const noexcept {
            if (!std::isfinite(distance)) {
                return 5.8f;
            }
            return std::clamp(distance, minDistance, maxDistance);
        }

        [[nodiscard]] float aspectRatio() const noexcept {
            const float width  = std::max(viewportSize.x, 1.0f);
            const float height = std::max(viewportSize.y, 1.0f);
            return width / height;
        }

        [[nodiscard]] aru::math::Vec3 position() const noexcept {
            const float pitch  = std::clamp(std::isfinite(pitchRadians) ? pitchRadians : 0.40f, -maxPitch, maxPitch);
            const float yaw    = std::isfinite(yawRadians) ? yawRadians : 0.62f;
            const float cosP   = std::cos(pitch);
            const float dist   = safeDistance();
            const aru::math::Vec3 offset{
                cosP * std::sin(yaw) * dist,
                std::sin(pitch) * dist,
                cosP * std::cos(yaw) * dist
            };
            return target + offset;
        }

        [[nodiscard]] aru::math::Vec3 forward() const noexcept {
            const aru::math::Vec3 dir = aru::math::normalize(target - position());
            if (aru::math::lengthSquared(dir) <= aru::math::epsilon) {
                return {0.0f, 0.0f, -1.0f};
            }
            return dir;
        }

        [[nodiscard]] aru::math::Vec3 right() const noexcept {
            const aru::math::Vec3 r = aru::math::cross(forward(), {0.0f, 1.0f, 0.0f});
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
            const float safeNear = std::max(std::isfinite(nearPlane) ? nearPlane : 0.1f, 0.01f);
            const float safeFar  = std::max(std::isfinite(farPlane) ? farPlane : 200.0f, safeNear + 1.0f);
            const float safeFov  = std::clamp(std::isfinite(fovYRadians) ? fovYRadians : 0.78539816f, 0.05f, 3.0f);
            return aru::math::Mat4::perspective(safeFov, aspectRatio(), safeNear, safeFar, true);
        }

        [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept {
            return projectionMatrix() * viewMatrix();
        }

        [[nodiscard]] Ray3D screenPointToRay(aru::math::Vec2 localPixel) const noexcept {
            const float w       = std::max(viewportSize.x, 1.0f);
            const float h       = std::max(viewportSize.y, 1.0f);
            const float ndcX    = (2.0f * localPixel.x / w) - 1.0f;
            const float ndcY    = 1.0f - (2.0f * localPixel.y / h);
            const float safeFov = std::clamp(std::isfinite(fovYRadians) ? fovYRadians : 0.78539816f, 0.05f, 3.0f);
            const float tanHalf = std::tan(safeFov * 0.5f);
            const aru::math::Vec3 dir = aru::math::normalize(
                forward() + right() * (ndcX * aspectRatio() * tanHalf) + up() * (ndcY * tanHalf)
            );
            return Ray3D{
                .origin    = position(),
                .direction = (aru::math::lengthSquared(dir) > aru::math::epsilon) ? dir : forward()
            };
        }

        void orbit(float deltaYaw, float deltaPitch) noexcept {
            if (std::isfinite(deltaYaw)) {
                yawRadians += deltaYaw;
            }
            if (std::isfinite(deltaPitch)) {
                pitchRadians = std::clamp(pitchRadians + deltaPitch, -maxPitch, maxPitch);
            }
        }

        void pan(float deltaRight, float deltaUp) noexcept {
            const float dr = std::isfinite(deltaRight) ? deltaRight : 0.0f;
            const float du = std::isfinite(deltaUp) ? deltaUp : 0.0f;
            target += right() * dr + up() * du;
        }

        void zoom(float factor) noexcept {
            if (!(factor > 0.0f) || !std::isfinite(factor)) {
                return;
            }
            distance = std::clamp(safeDistance() * factor, minDistance, maxDistance);
        }

        constexpr void reset() noexcept {
            target       = {0.0f, 0.5f, 0.0f};
            distance     = 5.8f;
            yawRadians   = 0.62f;
            pitchRadians = 0.40f;
            fovYRadians  = 0.78539816f;
            nearPlane    = 0.1f;
            farPlane     = 200.0f;
        }
    };

    static_assert(std::is_trivially_copyable_v<Camera3D>);
}
