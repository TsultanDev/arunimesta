module;
#include <cstddef>
#include <cstdint>
#include <string_view>

export module aru.ui:Types;

import aru.core;

export namespace aru::ui {
    struct WidgetId {
        uint64_t value{0u};

        [[nodiscard]] constexpr bool isValid() const noexcept { return value != 0u; }
        [[nodiscard]] constexpr bool operator==(const WidgetId&) const noexcept = default;
    };

    [[nodiscard]] constexpr WidgetId makeWidgetId(std::string_view label, WidgetId scope = {}) noexcept {
        if (label.empty()) {
            return scope;
        }
        constexpr uint64_t fnvOffsetBasis = 14695981039346656037ull;
        constexpr uint64_t fnvPrime       = 1099511628211ull;

        uint64_t hash = fnvOffsetBasis;
        if (scope.isValid()) {
            for (uint32_t byteIndex = 0u; byteIndex < 8u; ++byteIndex) {
                const uint64_t byteVal = (scope.value >> (byteIndex * 8u)) & 0xFFull;
                hash ^= byteVal;
                hash *= fnvPrime;
            }
        }
        for (const char ch : label) {
            hash ^= static_cast<uint64_t>(static_cast<uint8_t>(ch));
            hash *= fnvPrime;
        }
        return {(hash == 0u) ? 1u : hash};
    }

    [[nodiscard]] constexpr WidgetId combineWidgetId(WidgetId parent, uint64_t childKey) noexcept {
        constexpr uint64_t fnvOffsetBasis = 14695981039346656037ull;
        constexpr uint64_t fnvPrime       = 1099511628211ull;

        uint64_t hash = parent.isValid() ? parent.value : fnvOffsetBasis;
        for (uint32_t byteIndex = 0u; byteIndex < 8u; ++byteIndex) {
            const uint64_t byteVal = (childKey >> (byteIndex * 8u)) & 0xFFull;
            hash ^= byteVal;
            hash *= fnvPrime;
        }
        return {(hash == 0u) ? 1u : hash};
    }

    struct Color {
        float r{0.0f};
        float g{0.0f};
        float b{0.0f};
        float a{1.0f};

        [[nodiscard]] static constexpr Color fromRgba8(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255u) noexcept {
            constexpr float inv255 = 1.0f / 255.0f;
            return {
                static_cast<float>(red) * inv255,
                static_cast<float>(green) * inv255,
                static_cast<float>(blue) * inv255,
                static_cast<float>(alpha) * inv255
            };
        }

        [[nodiscard]] constexpr Color withAlpha(float alpha) const noexcept {
            return {r, g, b, alpha};
        }

        [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
    };

    enum class DrawPrimitiveKind : uint32_t {
        Rect            = 0,
        RoundedRect     = 1,
        Border          = 2,
        BezierEdge      = 3,
        TextGlyph       = 4,
        ViewportTexture = 5
    };

    struct UiDrawCommand {
        DrawPrimitiveKind kind{DrawPrimitiveKind::Rect};
        aru::math::Rect   bounds{};
        aru::math::Rect   clipRect{};
        Color             color{};
        float             cornerRadius{0.0f};
        float             thickness{1.0f};
        aru::math::Vec2   p0{};
        aru::math::Vec2   p1{};
        aru::math::Vec2   p2{};
        aru::math::Vec2   p3{};
        uint64_t          resourceHandleId{0u};
        uint32_t          textOffset{0u};
        uint32_t          textLength{0u};
    };

    enum class UiRefreshMode : uint32_t {
        Auto       = 0,
        PowerSaver = 1,
        Uncapped   = 2
    };

    enum class FrameRefreshHint : uint32_t {
        Idle       = 0,
        RedrawOnce = 1,
        Continuous = 2
    };

    struct TextMetrics {
        float charWidth{8.0f};
        float lineHeight{16.0f};

        [[nodiscard]] constexpr aru::math::Vec2 measureText(std::string_view text) const noexcept {
            if (text.empty()) {
                return {0.0f, 0.0f};
            }
            size_t maxLineChars = 0u;
            size_t currentChars = 0u;
            size_t lineCount    = 1u;
            for (const char ch : text) {
                if (ch == '\n') {
                    if (currentChars > maxLineChars) {
                        maxLineChars = currentChars;
                    }
                    currentChars = 0u;
                    ++lineCount;
                }
                else if (ch != '\r') {
                    ++currentChars;
                }
            }
            if (currentChars > maxLineChars) {
                maxLineChars = currentChars;
            }
            return {
                static_cast<float>(maxLineChars) * charWidth,
                static_cast<float>(lineCount) * lineHeight
            };
        }
    };
}
