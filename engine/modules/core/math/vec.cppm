module;
#include <cmath>

export module aru.core:math.Vec;

import :math.Types;

export namespace aru::math {
    struct Vec2 {
        float x{0.0f};
        float y{0.0f};

        [[nodiscard]] constexpr bool operator==(const Vec2&) const noexcept = default;

        constexpr Vec2& operator+=(const Vec2& rhs) noexcept {
            x += rhs.x;
            y += rhs.y;
            return *this;
        }

        constexpr Vec2& operator-=(const Vec2& rhs) noexcept {
            x -= rhs.x;
            y -= rhs.y;
            return *this;
        }

        constexpr Vec2& operator*=(float scalar) noexcept {
            x *= scalar;
            y *= scalar;
            return *this;
        }

        constexpr Vec2& operator/=(float scalar) noexcept {
            x /= scalar;
            y /= scalar;
            return *this;
        }
    };

    struct Vec3 {
        float x{0.0f};
        float y{0.0f};
        float z{0.0f};

        [[nodiscard]] constexpr bool operator==(const Vec3&) const noexcept = default;

        constexpr Vec3& operator+=(const Vec3& rhs) noexcept {
            x += rhs.x;
            y += rhs.y;
            z += rhs.z;
            return *this;
        }

        constexpr Vec3& operator-=(const Vec3& rhs) noexcept {
            x -= rhs.x;
            y -= rhs.y;
            z -= rhs.z;
            return *this;
        }

        constexpr Vec3& operator*=(float scalar) noexcept {
            x *= scalar;
            y *= scalar;
            z *= scalar;
            return *this;
        }

        constexpr Vec3& operator/=(float scalar) noexcept {
            x /= scalar;
            y /= scalar;
            z /= scalar;
            return *this;
        }
    };

    struct Vec4 {
        float x{0.0f};
        float y{0.0f};
        float z{0.0f};
        float w{0.0f};

        [[nodiscard]] constexpr bool operator==(const Vec4&) const noexcept = default;

        constexpr Vec4& operator+=(const Vec4& rhs) noexcept {
            x += rhs.x;
            y += rhs.y;
            z += rhs.z;
            w += rhs.w;
            return *this;
        }

        constexpr Vec4& operator-=(const Vec4& rhs) noexcept {
            x -= rhs.x;
            y -= rhs.y;
            z -= rhs.z;
            w -= rhs.w;
            return *this;
        }

        constexpr Vec4& operator*=(float scalar) noexcept {
            x *= scalar;
            y *= scalar;
            z *= scalar;
            w *= scalar;
            return *this;
        }

        constexpr Vec4& operator/=(float scalar) noexcept {
            x /= scalar;
            y /= scalar;
            z /= scalar;
            w /= scalar;
            return *this;
        }
    };

    [[nodiscard]] constexpr Vec2 operator+(const Vec2& a, const Vec2& b) noexcept { return {a.x + b.x, a.y + b.y}; }
    [[nodiscard]] constexpr Vec2 operator-(const Vec2& a, const Vec2& b) noexcept { return {a.x - b.x, a.y - b.y}; }
    [[nodiscard]] constexpr Vec2 operator-(const Vec2& v) noexcept { return {-v.x, -v.y}; }
    [[nodiscard]] constexpr Vec2 operator*(const Vec2& v, float scalar) noexcept { return {v.x * scalar, v.y * scalar}; }
    [[nodiscard]] constexpr Vec2 operator*(float scalar, const Vec2& v) noexcept { return {scalar * v.x, scalar * v.y}; }
    [[nodiscard]] constexpr Vec2 operator/(const Vec2& v, float scalar) noexcept { return {v.x / scalar, v.y / scalar}; }

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& a, const Vec3& b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    [[nodiscard]] constexpr Vec3 operator-(const Vec3& a, const Vec3& b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    [[nodiscard]] constexpr Vec3 operator-(const Vec3& v) noexcept { return {-v.x, -v.y, -v.z}; }
    [[nodiscard]] constexpr Vec3 operator*(const Vec3& v, float scalar) noexcept { return {v.x * scalar, v.y * scalar, v.z * scalar}; }
    [[nodiscard]] constexpr Vec3 operator*(float scalar, const Vec3& v) noexcept { return {scalar * v.x, scalar * v.y, scalar * v.z}; }
    [[nodiscard]] constexpr Vec3 operator/(const Vec3& v, float scalar) noexcept { return {v.x / scalar, v.y / scalar, v.z / scalar}; }

    [[nodiscard]] constexpr Vec4 operator+(const Vec4& a, const Vec4& b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
    [[nodiscard]] constexpr Vec4 operator-(const Vec4& a, const Vec4& b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
    [[nodiscard]] constexpr Vec4 operator-(const Vec4& v) noexcept { return {-v.x, -v.y, -v.z, -v.w}; }
    [[nodiscard]] constexpr Vec4 operator*(const Vec4& v, float scalar) noexcept { return {v.x * scalar, v.y * scalar, v.z * scalar, v.w * scalar}; }
    [[nodiscard]] constexpr Vec4 operator*(float scalar, const Vec4& v) noexcept { return {scalar * v.x, scalar * v.y, scalar * v.z, scalar * v.w}; }
    [[nodiscard]] constexpr Vec4 operator/(const Vec4& v, float scalar) noexcept { return {v.x / scalar, v.y / scalar, v.z / scalar, v.w / scalar}; }

    [[nodiscard]] constexpr float dot(const Vec2& a, const Vec2& b) noexcept { return a.x * b.x + a.y * b.y; }
    [[nodiscard]] constexpr float dot(const Vec3& a, const Vec3& b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
    [[nodiscard]] constexpr float dot(const Vec4& a, const Vec4& b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

    [[nodiscard]] constexpr float lengthSquared(const Vec2& v) noexcept { return dot(v, v); }
    [[nodiscard]] constexpr float lengthSquared(const Vec3& v) noexcept { return dot(v, v); }
    [[nodiscard]] constexpr float lengthSquared(const Vec4& v) noexcept { return dot(v, v); }

    [[nodiscard]] inline float length(const Vec2& v) noexcept { return std::sqrt(lengthSquared(v)); }
    [[nodiscard]] inline float length(const Vec3& v) noexcept { return std::sqrt(lengthSquared(v)); }
    [[nodiscard]] inline float length(const Vec4& v) noexcept { return std::sqrt(lengthSquared(v)); }

    [[nodiscard]] inline Vec2 normalize(const Vec2& v) noexcept {
        const float len = length(v);
        if (len <= epsilon) {
            return {};
        }
        return v / len;
    }

    [[nodiscard]] inline Vec3 normalize(const Vec3& v) noexcept {
        const float len = length(v);
        if (len <= epsilon) {
            return {};
        }
        return v / len;
    }

    [[nodiscard]] inline Vec4 normalize(const Vec4& v) noexcept {
        const float len = length(v);
        if (len <= epsilon) {
            return {};
        }
        return v / len;
    }

    [[nodiscard]] constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    [[nodiscard]] constexpr Vec2 lerp(const Vec2& a, const Vec2& b, float t) noexcept {
        return {
            lerp(a.x, b.x, t),
            lerp(a.y, b.y, t)
        };
    }

    [[nodiscard]] constexpr Vec3 lerp(const Vec3& a, const Vec3& b, float t) noexcept {
        return {
            lerp(a.x, b.x, t),
            lerp(a.y, b.y, t),
            lerp(a.z, b.z, t)
        };
    }

    [[nodiscard]] constexpr Vec4 lerp(const Vec4& a, const Vec4& b, float t) noexcept {
        return {
            lerp(a.x, b.x, t),
            lerp(a.y, b.y, t),
            lerp(a.z, b.z, t),
            lerp(a.w, b.w, t)
        };
    }
}
