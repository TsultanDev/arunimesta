#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace aru::editor_app {
    struct PackedGlyph {
        float x0{0.0f};
        float y0{0.0f};
        float x1{0.0f};
        float y1{0.0f};
        float u0{0.0f};
        float v0{0.0f};
        float u1{0.0f};
        float v1{0.0f};
        float xadvance{0.0f};
        bool  valid{false};
    };

    struct LoadedFontAtlas {
        uint32_t                    width{0u};
        uint32_t                    height{0u};
        float                       pixelHeight{16.0f};
        float                       ascent{12.0f};
        float                       capHeight{10.0f};
        float                       lineHeight{16.0f};
        float                       charWidth{8.0f};
        bool                        isTtf{false};
        std::vector<std::byte>      rgba8Pixels{};
        std::array<PackedGlyph, 96> glyphs{};
        std::array<float, 96>       asciiAdvances{};
    };

    struct EditorFontSet {
        LoadedFontAtlas body{};
        LoadedFontAtlas heading{};
        LoadedFontAtlas monoSmall{};
    };

    [[nodiscard]] LoadedFontAtlas loadEditorFontAtlas(float pixelHeight = 16.0f);
    [[nodiscard]] EditorFontSet   loadEditorFontSet();
}
