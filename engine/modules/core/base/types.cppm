module;
#include <cstdint>
#include <limits>
#include <string_view>

export module aru.core:base.Types;

export namespace aru::base {
    inline constexpr auto invalid_index      = std::numeric_limits<uint32_t>::max();
    inline constexpr auto invalid_generation = uint32_t{0u};

    // Transitional aliases kept until Stages 3-5 finish migrating to snake_case.
    inline constexpr auto invalidIndex      = invalid_index;
    inline constexpr auto invalidGeneration = invalid_generation;

    enum class Platform : uint32_t {
        Unknown = 0,
        Windows = 1,
        Linux   = 2
    };

    [[nodiscard]] consteval Platform currentPlatform() noexcept {
#if defined(_WIN32)
        return Platform::Windows;
#elif defined(__linux__)
        return Platform::Linux;
#else
        return Platform::Unknown;
#endif
    }

    [[nodiscard]] constexpr std::string_view platformName(Platform platform) noexcept {
        switch (platform) {
            case Platform::Windows:
                return "Windows";
            case Platform::Linux:
                return "Linux";
            case Platform::Unknown:
            default:
                return "Unknown";
        }
    }
}
