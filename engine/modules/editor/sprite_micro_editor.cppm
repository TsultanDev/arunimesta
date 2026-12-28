module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

export module aru.editor:SpriteMicroEditor;

import aru.core;

export namespace aru::editor {
    inline constexpr size_t spritePaletteColorCount = 12u;

    [[nodiscard]] constexpr uint32_t packRgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept {
        return static_cast<uint32_t>(r) |
               (static_cast<uint32_t>(g) << 8u) |
               (static_cast<uint32_t>(b) << 16u) |
               (static_cast<uint32_t>(a) << 24u);
    }

    struct SpritePixelCanvas {
        uint32_t              width{16u};
        uint32_t              height{16u};
        std::vector<uint32_t> pixels{};
        uint32_t              selectedColorIndex{0u};
        bool                  eraserMode{false};
        bool                  mirrorX{false};
        bool                  useInViewport{true};
        bool                  gpuDirty{true};
        uint64_t              revision{1u};

        void resetDefaultArt(uint32_t size = 16u);
        void resize(uint32_t newSize);
        bool setPixel(uint32_t x, uint32_t y, uint32_t rgba) noexcept;
        [[nodiscard]] uint32_t getPixel(uint32_t x, uint32_t y) const noexcept;
        void fill(uint32_t rgba) noexcept;
        void clearTransparent() noexcept;
        [[nodiscard]] uint32_t activeColorRgba() const noexcept;
        [[nodiscard]] std::span<const std::byte> byteSpan() const noexcept;
        [[nodiscard]] static std::span<const uint32_t> palette() noexcept;
        [[nodiscard]] static std::string_view paletteName(size_t index) noexcept;
    };
}
