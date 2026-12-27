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
            const float len = length();
            if (len <= epsilon) {
                return identity();
            }
            const float inv = 1.0f / len;
            return {x * inv, y * inv, z * inv, w * inv};
        }

        [[nodiscard]] constexpr Quat conjugate() const noexcept {
            return {-x, -y, -z, w};
        }

        [[nodiscard]] inline Vec3 rotate(const Vec3& v) const noexcept {
            const Quat n = normalize();
            const Vec3 u{n.x, n.y, n.z};
            const Vec3 t = cross(u, v) * 2.0f;
            return v + t * n.w + cross(u, t);
        }

        [[nodiscard]] inline Mat4 toMat4() const noexcept {
            const Quat  n  = normalize();
            const float xx = n.x * n.x;
            const float yy = n.y * n.y;
            const float zz = n.z * n.z;
            const float xy = n.x * n.y;
            const float xz = n.x * n.z;
            const float yz = n.y * n.z;
            const float wx = n.w * n.x;
            const float wy = n.w * n.y;
            const float wz = n.w * n.z;

            Mat4 result{};
            result.columns[0] = {1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy), 0.0f};
            result.columns[1] = {2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx), 0.0f};
            result.columns[2] = {2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy), 0.0f};
            result.columns[3] = {0.0f, 0.0f, 0.0f, 1.0f};
            return result;
        }

        [[nodiscard]] static inline Quat fromAxisAngle(const Vec3& axis, float radians) noexcept {
            const Vec3 unitAxis = aru::math::normalize(axis);
            if (aru::math::lengthSquared(unitAxis) <= epsilon) {
                return identity();
            }
            const float half = radians * 0.5f;
            const float s    = std::sin(half);
            const float c    = std::cos(half);
            return {unitAxis.x * s, unitAxis.y * s, unitAxis.z * s, c};
        }

        [[nodiscard]] static inline Quat fromEuler(float pitchX, float yawY, float rollZ) noexcept {
            const Quat qx = fromAxisAngle({1.0f, 0.0f, 0.0f}, pitchX);
            const Quat qy = fromAxisAngle({0.0f, 1.0f, 0.0f}, yawY);
            const Quat qz = fromAxisAngle({0.0f, 0.0f, 1.0f}, rollZ);
            // Yaw (Y) * Pitch (X) * Roll (Z)
            const Quat qyx{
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
        const Quat qa       = a.normalize();
        Quat       qb       = b.normalize();
        float      cosTheta = qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w;

        if (cosTheta < 0.0f) {
            qb       = {-qb.x, -qb.y, -qb.z, -qb.w};
            cosTheta = -cosTheta;
        }

        if (cosTheta > 0.9995f) {
            return Quat{
                lerp(qa.x, qb.x, t),
                lerp(qa.y, qb.y, t),
                lerp(qa.z, qb.z, t),
                lerp(qa.w, qb.w, t)
            }.normalize();
        }

        const float theta    = std::acos(clamp(cosTheta, -1.0f, 1.0f));
        const float sinTheta = std::sin(theta);
        if (sinTheta <= epsilon) {
            return qa;
        }
        const float w0 = std::sin((1.0f - t) * theta) / sinTheta;
        const float w1 = std::sin(t * theta) / sinTheta;

        return Quat{
            qa.x * w0 + qb.x * w1,
            qa.y * w0 + qb.y * w1,
            qa.z * w0 + qb.z * w1,
            qa.w * w0 + qb.w * w1
        }.normalize();
    }
}
