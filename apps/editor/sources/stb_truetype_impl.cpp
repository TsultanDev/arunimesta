#include "font_ttf.hpp"
#include "font8x16.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace {
    inline constexpr uint32_t ttfAtlasWidth   = 512u;
    inline constexpr uint32_t ttfAtlasHeight  = 512u;
    inline constexpr int      firstGlyphCode  = 32;
    inline constexpr int      glyphCount      = 96;

    [[nodiscard]] std::vector<unsigned char> readBinaryFile(std::string_view path) {
        std::ifstream file{std::string{path}, std::ios::binary | std::ios::ate};
        if (!file.is_open()) {
            return {};
        }

        const std::streampos endPos = file.tellg();
        if (endPos <= 0) {
            return {};
        }

        const auto                 size = static_cast<size_t>(endPos);
        std::vector<unsigned char> bytes(size);
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) {
            return {};
        }
        return bytes;
    }

    [[nodiscard]] bool tryPackTtf(std::string_view path, float pixelHeight, aru::editor_app::LoadedFontAtlas& outAtlas) {
        std::vector<unsigned char> fontBytes = readBinaryFile(path);
        if (fontBytes.empty()) {
            return false;
        }

        const int fontOffset = stbtt_GetFontOffsetForIndex(fontBytes.data(), 0);
        if (fontOffset < 0) {
            return false;
        }

        stbtt_fontinfo fontInfo{};
        if (stbtt_InitFont(&fontInfo, fontBytes.data(), fontOffset) == 0) {
            return false;
        }

        int rawAscent  = 0;
        int rawDescent = 0;
        int rawLineGap = 0;
        stbtt_GetFontVMetrics(&fontInfo, &rawAscent, &rawDescent, &rawLineGap);

        const float scale      = stbtt_ScaleForPixelHeight(&fontInfo, pixelHeight);
        const float ascent     = static_cast<float>(rawAscent) * scale;
        const float descent    = static_cast<float>(rawDescent) * scale;
        const float lineGap    = static_cast<float>(rawLineGap) * scale;
        const float rawLineH   = std::ceil(ascent - descent + lineGap);
        const float lineHeight = (rawLineH >= pixelHeight) ? rawLineH : pixelHeight;

        std::vector<unsigned char> bitmap(static_cast<size_t>(ttfAtlasWidth) * ttfAtlasHeight, 0u);
        std::array<stbtt_packedchar, glyphCount> packedChars{};

        stbtt_pack_context pack{};
        if (stbtt_PackBegin(&pack, bitmap.data(), static_cast<int>(ttfAtlasWidth), static_cast<int>(ttfAtlasHeight), 0, 1, nullptr) == 0) {
            return false;
        }

        stbtt_PackSetOversampling(&pack, 2u, 2u);
        const int packedOk = stbtt_PackFontRange(
            &pack,
            fontBytes.data(),
            0,
            pixelHeight,
            firstGlyphCode,
            glyphCount,
            packedChars.data()
        );
        stbtt_PackEnd(&pack);

        if (packedOk == 0) {
            return false;
        }

        outAtlas = {};
        outAtlas.width       = ttfAtlasWidth;
        outAtlas.height      = ttfAtlasHeight;
        outAtlas.pixelHeight = pixelHeight;
        outAtlas.ascent      = ascent;
        outAtlas.lineHeight  = lineHeight;
        outAtlas.isTtf       = true;
        outAtlas.rgba8Pixels.resize(static_cast<size_t>(ttfAtlasWidth) * ttfAtlasHeight * 4u);

        const size_t pixelCount = static_cast<size_t>(ttfAtlasWidth) * ttfAtlasHeight;
        for (size_t i = 0u; i < pixelCount; ++i) {
            const size_t dst            = i * 4u;
            outAtlas.rgba8Pixels[dst + 0u] = std::byte{255};
            outAtlas.rgba8Pixels[dst + 1u] = std::byte{255};
            outAtlas.rgba8Pixels[dst + 2u] = std::byte{255};
            outAtlas.rgba8Pixels[dst + 3u] = static_cast<std::byte>(bitmap[i]);
        }

        for (size_t i = 0u; i < static_cast<size_t>(glyphCount); ++i) {
            float              qx = 0.0f;
            float              qy = 0.0f;
            stbtt_aligned_quad q{};
            stbtt_GetPackedQuad(
                packedChars.data(),
                static_cast<int>(ttfAtlasWidth),
                static_cast<int>(ttfAtlasHeight),
                static_cast<int>(i),
                &qx,
                &qy,
                &q,
                1
            );

            const float advance = packedChars[i].xadvance;
            const bool  isDel   = (i == static_cast<size_t>(glyphCount - 1));
            const bool  isSpace = (i == 0u);
            const bool  hasQuad = !isDel && !isSpace && (q.x1 > q.x0) && (q.y1 > q.y0);

            outAtlas.glyphs[i] = aru::editor_app::PackedGlyph{
                .x0       = q.x0,
                .y0       = q.y0,
                .x1       = q.x1,
                .y1       = q.y1,
                .u0       = q.s0,
                .v0       = q.t0,
                .u1       = q.s1,
                .v1       = q.t1,
                .xadvance = advance,
                .valid    = hasQuad
            };
            outAtlas.asciiAdvances[i] = advance;
        }

        const float advanceM = outAtlas.asciiAdvances[static_cast<size_t>('M' - firstGlyphCode)];
        outAtlas.charWidth   = (advanceM > 0.0f) ? advanceM : (pixelHeight * 0.5f);
        const aru::editor_app::PackedGlyph& gH = outAtlas.glyphs[static_cast<size_t>('H' - firstGlyphCode)];
        outAtlas.capHeight   = (gH.valid && gH.y0 < 0.0f) ? (-gH.y0) : (ascent * 0.72f);
        return true;
    }

    [[nodiscard]] aru::editor_app::LoadedFontAtlas buildBitmapFallback() {
        aru::editor_app::LoadedFontAtlas atlas{};
        atlas.width       = aru::editor::app::fontAtlasWidth;
        atlas.height      = aru::editor::app::fontAtlasHeight;
        atlas.pixelHeight = 16.0f;
        atlas.ascent      = 12.0f;
        atlas.capHeight   = 11.0f;
        atlas.lineHeight  = 16.0f;
        atlas.charWidth   = 8.0f;
        atlas.isTtf       = false;
        atlas.rgba8Pixels = aru::editor::app::buildFontAtlasRgba8();
        atlas.asciiAdvances.fill(0.0f);
        return atlas;
    }

    [[nodiscard]] aru::editor_app::LoadedFontAtlas loadFontFromCandidates(
        std::span<const std::string_view> candidatePaths,
        float                             pixelHeight
    ) {
        const float                      safePixelHeight = (pixelHeight > 4.0f) ? pixelHeight : 16.0f;
        aru::editor_app::LoadedFontAtlas atlas{};
        for (const std::string_view path : candidatePaths) {
            if (tryPackTtf(path, safePixelHeight, atlas)) {
                return atlas;
            }
        }
        return buildBitmapFallback();
    }
}

namespace aru::editor_app {
    LoadedFontAtlas loadEditorFontAtlas(float pixelHeight) {
        constexpr std::array<std::string_view, 3> candidatePaths{
            "assets/fonts/Inter-Regular.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf"
        };
        return loadFontFromCandidates(std::span{candidatePaths}, pixelHeight);
    }

    EditorFontSet loadEditorFontSet() {
        constexpr std::array<std::string_view, 3> bodyCandidates{
            "assets/fonts/Inter-Regular.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf"
        };
        constexpr std::array<std::string_view, 4> headingCandidates{
            "assets/fonts/Inter-SemiBold.ttf",
            "C:/Windows/Fonts/seguisb.ttf",
            "C:/Windows/Fonts/segoeuib.ttf",
            "C:/Windows/Fonts/arialbd.ttf"
        };
        constexpr std::array<std::string_view, 3> monoSmallCandidates{
            "assets/fonts/JetBrainsMono-Regular.ttf",
            "C:/Windows/Fonts/consola.ttf",
            "C:/Windows/Fonts/lucon.ttf"
        };

        return EditorFontSet{
            .body      = loadFontFromCandidates(std::span{bodyCandidates}, 15.0f),
            .heading   = loadFontFromCandidates(std::span{headingCandidates}, 15.0f),
            .monoSmall = loadFontFromCandidates(std::span{monoSmallCandidates}, 13.0f)
        };
    }
}
