module;
#include <array>
#include <cmath>
#include <cstddef>

export module aru.core:math.Mat;

import :math.Types;
import :math.Vec;

export namespace aru::math {
    struct Mat3 {
        std::array<Vec3, 3> columns{};

        [[nodiscard]] constexpr Vec3&       operator[](size_t col) noexcept { return columns[col]; }
        [[nodiscard]] constexpr const Vec3& operator[](size_t col) const noexcept { return columns[col]; }
        [[nodiscard]] constexpr bool        operator==(const Mat3&) const noexcept = default;

        [[nodiscard]] static constexpr Mat3 identity() noexcept {
            Mat3 result{};
            result.columns[0] = {1.0f, 0.0f, 0.0f};
            result.columns[1] = {0.0f, 1.0f, 0.0f};
            result.columns[2] = {0.0f, 0.0f, 1.0f};
            return result;
        }
    };

    [[nodiscard]] constexpr Vec3 operator*(const Mat3& m, const Vec3& v) noexcept {
        return {
            m[0].x * v.x + m[1].x * v.y + m[2].x * v.z,
            m[0].y * v.x + m[1].y * v.y + m[2].y * v.z,
            m[0].z * v.x + m[1].z * v.y + m[2].z * v.z
        };
    }

    [[nodiscard]] constexpr Mat3 operator*(const Mat3& a, const Mat3& b) noexcept {
        Mat3 result{};
        result.columns[0] = a * b.columns[0];
        result.columns[1] = a * b.columns[1];
        result.columns[2] = a * b.columns[2];
        return result;
    }

    struct Mat4 {
        std::array<Vec4, 4> columns{};

        [[nodiscard]] constexpr Vec4&       operator[](size_t col) noexcept { return columns[col]; }
        [[nodiscard]] constexpr const Vec4& operator[](size_t col) const noexcept { return columns[col]; }
        [[nodiscard]] constexpr bool        operator==(const Mat4&) const noexcept = default;

        [[nodiscard]] constexpr Mat4 transpose() const noexcept {
            Mat4 result{};
            result.columns[0] = {columns[0].x, columns[1].x, columns[2].x, columns[3].x};
            result.columns[1] = {columns[0].y, columns[1].y, columns[2].y, columns[3].y};
            result.columns[2] = {columns[0].z, columns[1].z, columns[2].z, columns[3].z};
            result.columns[3] = {columns[0].w, columns[1].w, columns[2].w, columns[3].w};
            return result;
        }

        [[nodiscard]] static constexpr Mat4 identity() noexcept {
            Mat4 result{};
            result.columns[0] = {1.0f, 0.0f, 0.0f, 0.0f};
            result.columns[1] = {0.0f, 1.0f, 0.0f, 0.0f};
            result.columns[2] = {0.0f, 0.0f, 1.0f, 0.0f};
            result.columns[3] = {0.0f, 0.0f, 0.0f, 1.0f};
            return result;
        }

        [[nodiscard]] static constexpr Mat4 translate(const Vec3& offset) noexcept {
            Mat4 result       = identity();
            result.columns[3] = {offset.x, offset.y, offset.z, 1.0f};
            return result;
        }

        [[nodiscard]] static constexpr Mat4 scale(const Vec3& factor) noexcept {
            Mat4 result{};
            result.columns[0] = {factor.x, 0.0f, 0.0f, 0.0f};
            result.columns[1] = {0.0f, factor.y, 0.0f, 0.0f};
            result.columns[2] = {0.0f, 0.0f, factor.z, 0.0f};
            result.columns[3] = {0.0f, 0.0f, 0.0f, 1.0f};
            return result;
        }

        [[nodiscard]] static inline Mat4 rotateX(float radians) noexcept {
            const float c     = std::cos(radians);
            const float s     = std::sin(radians);
            Mat4        result = identity();
            result.columns[1]  = {0.0f, c, s, 0.0f};
            result.columns[2]  = {0.0f, -s, c, 0.0f};
            return result;
        }

        [[nodiscard]] static inline Mat4 rotateY(float radians) noexcept {
            const float c     = std::cos(radians);
            const float s     = std::sin(radians);
            Mat4        result = identity();
            result.columns[0]  = {c, 0.0f, -s, 0.0f};
            result.columns[2]  = {s, 0.0f, c, 0.0f};
            return result;
        }

        [[nodiscard]] static inline Mat4 rotateZ(float radians) noexcept {
            const float c     = std::cos(radians);
            const float s     = std::sin(radians);
            Mat4        result = identity();
            result.columns[0]  = {c, s, 0.0f, 0.0f};
            result.columns[1]  = {-s, c, 0.0f, 0.0f};
            return result;
        }

        [[nodiscard]] static inline Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept {
            const Vec3 forward = normalize(target - eye);
            const Vec3 right   = normalize(cross(forward, up));
            const Vec3 camUp   = cross(right, forward);

            Mat4 result{};
            result.columns[0] = {right.x, camUp.x, -forward.x, 0.0f};
            result.columns[1] = {right.y, camUp.y, -forward.y, 0.0f};
            result.columns[2] = {right.z, camUp.z, -forward.z, 0.0f};
            result.columns[3] = {-dot(right, eye), -dot(camUp, eye), dot(forward, eye), 1.0f};
            return result;
        }

        [[nodiscard]] static inline Mat4 perspective(float fovYRadians, float aspect, float nearZ, float farZ, bool flipY = true) noexcept {
            const float zRange = nearZ - farZ;
            if (aspect == 0.0f || zRange == 0.0f) {
                return identity();
            }
            const float tanHalf = std::tan(fovYRadians * 0.5f);
            if (tanHalf == 0.0f) {
                return identity();
            }
            const float f = 1.0f / tanHalf;

            Mat4 result{};
            result.columns[0] = {f / aspect, 0.0f, 0.0f, 0.0f};
            result.columns[1] = {0.0f, flipY ? -f : f, 0.0f, 0.0f};
            result.columns[2] = {0.0f, 0.0f, farZ / zRange, -1.0f};
            result.columns[3] = {0.0f, 0.0f, (farZ * nearZ) / zRange, 0.0f};
            return result;
        }

        [[nodiscard]] static constexpr Mat4 ortho(float left, float right, float bottom, float top, float nearZ, float farZ) noexcept {
            const float width  = right - left;
            const float height = bottom - top;
            const float zRange = nearZ - farZ;
            if (width == 0.0f || height == 0.0f || zRange == 0.0f) {
                return identity();
            }

            Mat4 result{};
            result.columns[0] = {2.0f / width, 0.0f, 0.0f, 0.0f};
            result.columns[1] = {0.0f, 2.0f / height, 0.0f, 0.0f};
            result.columns[2] = {0.0f, 0.0f, 1.0f / zRange, 0.0f};
            result.columns[3] = {
                -(right + left) / width,
                -(bottom + top) / height,
                nearZ / zRange,
                1.0f
            };
            return result;
        }
    };

    [[nodiscard]] constexpr Vec4 operator*(const Mat4& m, const Vec4& v) noexcept {
        return {
            m[0].x * v.x + m[1].x * v.y + m[2].x * v.z + m[3].x * v.w,
            m[0].y * v.x + m[1].y * v.y + m[2].y * v.z + m[3].y * v.w,
            m[0].z * v.x + m[1].z * v.y + m[2].z * v.z + m[3].z * v.w,
            m[0].w * v.x + m[1].w * v.y + m[2].w * v.z + m[3].w * v.w
        };
    }

    [[nodiscard]] constexpr Mat4 operator*(const Mat4& a, const Mat4& b) noexcept {
        Mat4 result{};
        result.columns[0] = a * b.columns[0];
        result.columns[1] = a * b.columns[1];
        result.columns[2] = a * b.columns[2];
        result.columns[3] = a * b.columns[3];
        return result;
    }
}
