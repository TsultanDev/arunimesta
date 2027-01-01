module;
#include <cmath>

export module aru.core:math.Quat;

import :math.Types;
import :math.Vec;
import :math.Mat;

export namespace aru::math {
    struct Quat {
        float x{0.0f};
        float y{0.0f};
        float z{0.0f};
        float w{1.0f};

        [[nodiscard]] constexpr bool operator==(const Quat&) const noexcept = default;

        [[nodiscard]] static constexpr Quat identity() noexcept {
            return {0.0f, 0.0f, 0.0f, 1.0f};
        }

        [[nodiscard]] constexpr float lengthSquared() const noexcept {
            return x * x + y * y + z * z + w * w;
        }

        [[nodiscard]] inline float length() const noexcept {
            return std::sqrt(lengthSquared());
        }

        [[nodiscard]] inline Quat normalize() const noexcept {
            const auto len = length();
            if (len <= epsilon) {
                return identity();
            }
            const auto inv = 1.0f / len;
            return {x * inv, y * inv, z * inv, w * inv};
        }

        [[nodiscard]] constexpr Quat conjugate() const noexcept {
            return {-x, -y, -z, w};
        }

        [[nodiscard]] inline Vec3 rotate(const Vec3& v) const noexcept {
            const auto n = normalize();
            const auto u = Vec3{n.x, n.y, n.z};
            const auto t = cross(u, v) * 2.0f;
            return v + t * n.w + cross(u, t);
        }

        [[nodiscard]] inline Mat4 toMat4() const noexcept {
            const auto n  = normalize();
            const auto xx = n.x * n.x;
            const auto yy = n.y * n.y;
            const auto zz = n.z * n.z;
            const auto xy = n.x * n.y;
            const auto xz = n.x * n.z;
            const auto yz = n.y * n.z;
            const auto wx = n.w * n.x;
            const auto wy = n.w * n.y;
            const auto wz = n.w * n.z;

            auto result       = Mat4{};
            result.columns[0] = {1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy), 0.0f};
            result.columns[1] = {2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx), 0.0f};
            result.columns[2] = {2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy), 0.0f};
            result.columns[3] = {0.0f, 0.0f, 0.0f, 1.0f};
            return result;
        }

        [[nodiscard]] static inline Quat fromAxisAngle(const Vec3& axis, float radians) noexcept {
            const auto unit_axis = aru::math::normalize(axis);
            if (aru::math::lengthSquared(unit_axis) <= epsilon) {
                return identity();
            }
            const auto half = radians * 0.5f;
            const auto s    = std::sin(half);
            const auto c    = std::cos(half);
            return {unit_axis.x * s, unit_axis.y * s, unit_axis.z * s, c};
        }

        [[nodiscard]] static inline Quat fromEuler(float pitch_x, float yaw_y, float roll_z) noexcept {
            const auto qx = fromAxisAngle({1.0f, 0.0f, 0.0f}, pitch_x);
            const auto qy = fromAxisAngle({0.0f, 1.0f, 0.0f}, yaw_y);
            const auto qz = fromAxisAngle({0.0f, 0.0f, 1.0f}, roll_z);
            // Yaw (Y) * Pitch (X) * Roll (Z)
            const auto qyx = Quat{
                qy.w * qx.x + qy.x * qx.w + qy.y * qx.z - qy.z * qx.y,
                qy.w * qx.y - qy.x * qx.z + qy.y * qx.w + qy.z * qx.x,
                qy.w * qx.z + qy.x * qx.y - qy.y * qx.x + qy.z * qx.w,
                qy.w * qx.w - qy.x * qx.x - qy.y * qx.y - qy.z * qx.z
            };
            return Quat{
                qyx.w * qz.x + qyx.x * qz.w + qyx.y * qz.z - qyx.z * qz.y,
                qyx.w * qz.y - qyx.x * qz.z + qyx.y * qz.w + qyx.z * qz.x,
                qyx.w * qz.z + qyx.x * qz.y - qyx.y * qz.x + qyx.z * qz.w,
                qyx.w * qz.w - qyx.x * qz.x - qyx.y * qz.y - qyx.z * qz.z
            }.normalize();
        }
    };

    [[nodiscard]] constexpr Quat operator*(const Quat& a, const Quat& b) noexcept {
        return {
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
        };
    }

    [[nodiscard]] inline Quat slerp(const Quat& a, const Quat& b, float t) noexcept {
        const auto qa        = a.normalize();
        auto       qb        = b.normalize();
        auto       cos_theta = qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w;

        if (cos_theta < 0.0f) {
            qb        = {-qb.x, -qb.y, -qb.z, -qb.w};
            cos_theta = -cos_theta;
        }

        if (cos_theta > 0.9995f) {
            return Quat{
                lerp(qa.x, qb.x, t),
                lerp(qa.y, qb.y, t),
                lerp(qa.z, qb.z, t),
                lerp(qa.w, qb.w, t)
            }.normalize();
        }

        const auto theta     = std::acos(clamp(cos_theta, -1.0f, 1.0f));
        const auto sin_theta = std::sin(theta);
        if (sin_theta <= epsilon) {
            return qa;
        }
        const auto w0 = std::sin((1.0f - t) * theta) / sin_theta;
        const auto w1 = std::sin(t * theta) / sin_theta;

        return Quat{
            qa.x * w0 + qb.x * w1,
            qa.y * w0 + qb.y * w1,
            qa.z * w0 + qb.z * w1,
            qa.w * w0 + qb.w * w1
        }.normalize();
    }
}
