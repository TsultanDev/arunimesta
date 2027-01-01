module;
#include <concepts>
#include <cstdint>
#include <type_traits>

export module aru.core:base.Flags;

export namespace aru::base {
    template <typename Enum>
    concept Uint32Enum = std::is_enum_v<Enum> && std::same_as<std::underlying_type_t<Enum>, uint32_t>;

    template <Uint32Enum Enum>
    [[nodiscard]] constexpr uint32_t toFlagBits(Enum value) noexcept {
        return static_cast<uint32_t>(value);
    }

    template <Uint32Enum Enum>
    [[nodiscard]] constexpr bool hasFlag(uint32_t bits, Enum flag) noexcept {
        const auto flag_bits = toFlagBits(flag);
        return (bits & flag_bits) == flag_bits;
    }

    [[nodiscard]] constexpr bool hasAllFlags(uint32_t bits, uint32_t required_bits) noexcept {
        return (bits & required_bits) == required_bits;
    }

    [[nodiscard]] constexpr bool hasAnyFlag(uint32_t bits, uint32_t mask_bits) noexcept {
        return (bits & mask_bits) != 0u;
    }

    template <Uint32Enum Enum>
    class Flags {
        uint32_t mask{0u};

        public:
        constexpr Flags() noexcept = default;
        constexpr Flags(Enum flag) noexcept : mask{toFlagBits(flag)} {}
        constexpr explicit Flags(uint32_t raw_bits) noexcept : mask{raw_bits} {}

        [[nodiscard]] constexpr uint32_t bits() const noexcept { return mask; }
        [[nodiscard]] constexpr bool     empty() const noexcept { return mask == 0u; }

        [[nodiscard]] constexpr explicit operator bool() const noexcept { return mask != 0u; }

        [[nodiscard]] constexpr bool has(Enum flag) const noexcept { return hasFlag(mask, flag); }
        [[nodiscard]] constexpr bool hasAll(Flags required) const noexcept { return hasAllFlags(mask, required.mask); }
        [[nodiscard]] constexpr bool hasAny(Flags query) const noexcept { return hasAnyFlag(mask, query.mask); }

        constexpr Flags& set(Enum flag) noexcept {
            mask |= toFlagBits(flag);
            return *this;
        }

        constexpr Flags& clear(Enum flag) noexcept {
            mask &= ~toFlagBits(flag);
            return *this;
        }

        [[nodiscard]] constexpr Flags operator|(Flags rhs) const noexcept { return Flags(mask | rhs.mask); }
        [[nodiscard]] constexpr Flags operator&(Flags rhs) const noexcept { return Flags(mask & rhs.mask); }
        [[nodiscard]] constexpr Flags operator^(Flags rhs) const noexcept { return Flags(mask ^ rhs.mask); }
        [[nodiscard]] constexpr Flags operator~() const noexcept { return Flags(static_cast<uint32_t>(~mask)); }

        constexpr Flags& operator|=(Flags rhs) noexcept {
            mask |= rhs.mask;
            return *this;
        }

        constexpr Flags& operator&=(Flags rhs) noexcept {
            mask &= rhs.mask;
            return *this;
        }

        constexpr Flags& operator^=(Flags rhs) noexcept {
            mask ^= rhs.mask;
            return *this;
        }

        [[nodiscard]] constexpr bool operator==(const Flags&) const noexcept = default;

        friend constexpr Flags operator|(Enum lhs, Flags rhs) noexcept { return Flags(lhs) | rhs; }
        friend constexpr Flags operator&(Enum lhs, Flags rhs) noexcept { return Flags(lhs) & rhs; }
        friend constexpr Flags operator^(Enum lhs, Flags rhs) noexcept { return Flags(lhs) ^ rhs; }
    };
}
