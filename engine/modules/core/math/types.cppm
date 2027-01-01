module;
#include <cstdint>

export module aru.core:math.Types;

export namespace aru::math {
    inline constexpr auto pi      = float{3.14159265358979323846f};
    inline constexpr auto two_pi  = float{pi * 2.0f};
    inline constexpr auto half_pi = float{pi * 0.5f};
    inline constexpr auto epsilon = float{1.0e-5f};

    [[nodiscard]] constexpr float toRadians(float deg) noexcept {
        return deg * (pi / 180.0f);
    }

    [[nodiscard]] constexpr float toDegrees(float rad) noexcept {
        return rad * (180.0f / pi);
    }

    template <typename T>
    [[nodiscard]] constexpr T clamp(T value, T min_val, T max_val) noexcept {
        return (value < min_val) ? min_val : ((value > max_val) ? max_val : value);
    }

    [[nodiscard]] constexpr float lerp(float a, float b, float t) noexcept {
        return a + (b - a) * t;
    }

    [[nodiscard]] constexpr bool approxEqual(float a, float b, float eps = epsilon) noexcept {
        const auto diff = (a > b) ? (a - b) : (b - a);
        return diff <= eps;
    }
}
