module;
#include <cstdint>
#include <limits>
#include <string_view>

export module aru.core:base.Types;

export namespace aru::base {
    inline constexpr auto invalid_index      = std::numeric_limits<uint32_t>::max();
    inline constexpr auto invalid_generation = uint32_t{0u};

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
