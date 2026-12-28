module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

module aru.editor;

import aru.core;
import :SpriteMicroEditor;

namespace aru::editor {
    namespace {
        inline constexpr std::array<uint32_t, spritePaletteColorCount> kPalette{
            packRgba8(10u, 189u, 238u, 255u),  // 0: Cyn
            packRgba8(38u, 108u, 232u, 255u),  // 1: Blu
            packRgba8(248u, 188u, 52u, 255u),  // 2: Gld
            packRgba8(238u, 96u, 68u, 255u),   // 3: Crl
            packRgba8(52u, 206u, 128u, 255u),  // 4: Emr
            packRgba8(146u, 98u, 240u, 255u),  // 5: Vlt
            packRgba8(242u, 246u, 252u, 255u), // 6: Wht
            packRgba8(152u, 166u, 186u, 255u), // 7: Gry
            packRgba8(76u, 92u, 114u, 255u),   // 8: Slt
            packRgba8(26u, 38u, 62u, 255u),    // 9: Nvy
            packRgba8(14u, 18u, 24u, 255u),    // 10: Blk
            packRgba8(0u, 0u, 0u, 0u)          // 11: Clr
        };

        inline constexpr std::array<std::string_view, spritePaletteColorCount> kPaletteNames{
            "Cyn",
            "Blu",
            "Gld",
            "Crl",
            "Emr",
            "Vlt",
            "Wht",
            "Gry",
            "Slt",
            "Nvy",
            "Blk",
            "Clr"
        };

        [[nodiscard]] constexpr uint32_t normalizeSpriteSize(uint32_t size) noexcept {
            if (size == 8u || size == 16u || size == 32u) {
                return size;
            }
            if (size <= 12u) {
                return 8u;
            }
            if (size <= 24u) {
                return 16u;
            }
            return 32u;
        }
    }

    void SpritePixelCanvas::resetDefaultArt(uint32_t size) {
        const uint32_t normSize = normalizeSpriteSize(size);
        width                   = normSize;
        height                  = normSize;
        pixels.assign(static_cast<size_t>(normSize) * static_cast<size_t>(normSize), 0u);

        const float half         = static_cast<float>(normSize - 1u) * 0.5f;
        const float outlineWidth = (normSize >= 32u) ? 1.6f : 1.0f;

        for (uint32_t y = 0u; y < normSize; ++y) {
            for (uint32_t x = 0u; x < normSize; ++x) {
                const float ox        = static_cast<float>(x) - half;
                const float oy        = static_cast<float>(y) - half;
                const float dx        = std::abs(ox);
                const float dy        = std::abs(oy);
                const float manhattan = dx + dy;

                if (manhattan > half + 0.05f) {
                    continue;
                }

                const float  normDist = manhattan / half;
                const float  minAxis  = std::min(dx, dy);
                uint32_t     color    = 0u;

                if (manhattan >= half - outlineWidth) {
                    color = kPalette[9]; // Nvy outline
                }
                else if (normSize >= 16u && normDist <= 0.18f) {
                    color = kPalette[6]; // Wht glint
                }
                else if (normDist <= 0.34f || (normSize >= 16u && minAxis <= 0.6f && normDist <= 0.66f)) {
                    color = kPalette[2]; // Gld star core
                }
                else if ((ox + oy) <= 0.0f) {
                    color = kPalette[0]; // Cyn lit facet
                }
                else {
                    color = kPalette[1]; // Blu shade facet
                }

                pixels[static_cast<size_t>(y) * static_cast<size_t>(normSize) + static_cast<size_t>(x)] = color;
            }
        }

        gpuDirty = true;
        ++revision;
    }

    void SpritePixelCanvas::resize(uint32_t newSize) {
        const uint32_t targetSize = normalizeSpriteSize(newSize);
        std::vector<uint32_t> nextPixels(static_cast<size_t>(targetSize) * static_cast<size_t>(targetSize), 0u);

        const uint32_t copyW = std::min(width, targetSize);
        const uint32_t copyH = std::min(height, targetSize);

        for (uint32_t y = 0u; y < copyH; ++y) {
            for (uint32_t x = 0u; x < copyW; ++x) {
                const size_t srcIdx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
                if (srcIdx < pixels.size()) {
                    const size_t dstIdx = static_cast<size_t>(y) * static_cast<size_t>(targetSize) + static_cast<size_t>(x);
                    nextPixels[dstIdx]  = pixels[srcIdx];
                }
            }
        }

        width    = targetSize;
        height   = targetSize;
        pixels   = std::move(nextPixels);
        gpuDirty = true;
        ++revision;
    }

    bool SpritePixelCanvas::setPixel(uint32_t x, uint32_t y, uint32_t rgba) noexcept {
        if (x >= width || y >= height) {
            return false;
        }

        const size_t expectedSize = static_cast<size_t>(width) * static_cast<size_t>(height);
        if (pixels.size() < expectedSize) {
            return false;
        }

        bool         changed = false;
        const size_t rowBase = static_cast<size_t>(y) * static_cast<size_t>(width);
        const size_t idx     = rowBase + static_cast<size_t>(x);
        if (pixels[idx] != rgba) {
            pixels[idx] = rgba;
            changed     = true;
        }

        if (mirrorX) {
            const uint32_t mirroredX = width - 1u - x;
            if (mirroredX != x && mirroredX < width) {
                const size_t mirrorIdx = rowBase + static_cast<size_t>(mirroredX);
                if (pixels[mirrorIdx] != rgba) {
                    pixels[mirrorIdx] = rgba;
                    changed           = true;
                }
            }
        }

        if (changed) {
            gpuDirty = true;
            ++revision;
        }
        return changed;
    }

    uint32_t SpritePixelCanvas::getPixel(uint32_t x, uint32_t y) const noexcept {
        if (x >= width || y >= height) {
            return 0u;
        }
        const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
        if (idx >= pixels.size()) {
            return 0u;
        }
        return pixels[idx];
    }

    void SpritePixelCanvas::fill(uint32_t rgba) noexcept {
        std::fill(pixels.begin(), pixels.end(), rgba);
        gpuDirty = true;
        ++revision;
    }

    void SpritePixelCanvas::clearTransparent() noexcept {
        fill(0u);
    }

    uint32_t SpritePixelCanvas::activeColorRgba() const noexcept {
        if (eraserMode) {
            return 0u;
        }
        return kPalette[selectedColorIndex % spritePaletteColorCount];
    }

    std::span<const std::byte> SpritePixelCanvas::byteSpan() const noexcept {
        return std::as_bytes(std::span<const uint32_t>{pixels});
    }

    std::span<const uint32_t> SpritePixelCanvas::palette() noexcept {
        return kPalette;
    }

    std::string_view SpritePixelCanvas::paletteName(size_t index) noexcept {
        if (index >= spritePaletteColorCount) {
            return {};
        }
        return kPaletteNames[index];
    }
}
