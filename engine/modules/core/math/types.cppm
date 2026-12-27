module;
#include <cstdint>

export module aru.core:math.Types;

export namespace aru::math {
    inline constexpr float pi      = 3.14159265358979323846f;
    inline constexpr float twoPi   = pi * 2.0f;
    inline constexpr float halfPi  = pi * 0.5f;
    inline constexpr float epsilon = 1.0e-5f;

    [[nodiscard]] constexpr float toRadians(float deg) noexcept {
        return deg * (pi / 180.0f);
    }

    [[nodiscard]] constexpr float toDegrees(float rad) noexcept {
        return rad * (180.0f / pi);
    }

    template <typename T>
    [[nodiscard]] constexpr T clamp(T value, T minVal, T maxVal) noexcept {
        return (value < minVal) ? minVal : ((value > maxVal) ? maxVal : value);
    }

    [[nodiscard]] constexpr float lerp(float a, float b, float t) noexcept {
        return a + (b - a) * t;
    }

    [[nodiscard]] constexpr bool approxEqual(float a, float b, float eps = epsilon) noexcept {
        const float diff = (a > b) ? (a - b) : (b - a);
        return diff <= eps;
    }
}
