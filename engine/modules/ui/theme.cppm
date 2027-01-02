module;
#include <cstdint>

export module aru.ui:Theme;

import :Types;
import :Animation;

export namespace aru::ui {
    struct ThemeTokens {
        // Color roles
        Color bgCanvas{};
        Color bgPanel{};
        Color bgElevated{};
        Color bgInput{};
        Color bgTopBar{};
        Color bgPanelHeader{};
        Color bgSegmented{};
        Color shadowColor{};
        Color nodeTriggerTop{};
        Color nodeTriggerBottom{};
        Color nodeTransformTop{};
        Color nodeTransformBottom{};
        Color nodeMaterialTop{};
        Color nodeMaterialBottom{};
        Color textPrimary{};
        Color textSecondary{};
        Color textMuted{};
        Color textOnAccent{};
        Color accentPrimary{};
        Color accentHover{};
        Color accentMuted{};
        Color accentSecondary{};
        Color accentWarm{};
        Color borderSubtle{};
        Color borderStrong{};
        Color borderFocus{};
        Color statusOk{};
        Color statusWarn{};
        Color statusError{};
        Color badgeVulkanOnly{};

        // Spacing scale (4px base)
        float space1{4.0f};
        float space2{8.0f};
        float space3{12.0f};
        float space4{16.0f};
        float space6{24.0f};
        float space8{32.0f};

        // Corner radius
        float radiusNone{0.0f};
        float radiusSm{2.0f};
        float radiusMd{4.0f};
        float radiusLg{8.0f};
        float radiusPill{999.0f};

        // Typography scale
        TextMetrics fontUiSm{7.0f, 14.0f};
        TextMetrics fontUiBody{8.0f, 16.0f};
        TextMetrics fontUiHeading{10.0f, 22.0f};
        TextMetrics fontMono{8.0f, 16.0f};

        // Border & elevation
        float strokeThin{1.0f};
        float strokeMedium{2.0f};
        float strokeFocus{2.0f};
        float shadowLevel0{0.0f};
        float shadowLevel1{4.0f};
        float shadowLevel2{8.0f};

        // State tokens
        float stateHoverAlpha{0.12f};
        float statePressedAlpha{0.24f};
        float stateSelectedAlpha{0.20f};
        float stateDisabledAlpha{0.45f};

        // Motion tokens
        float        motionFast{0.12f};
        float        motionNormal{0.20f};
        float        motionSlow{0.32f};
        SpringConfig springSnappy{aru::ui::springSnappy()};
        SpringConfig springSmooth{aru::ui::springSmooth()};
        SpringConfig springGentle{aru::ui::springGentle()};

        [[nodiscard]] constexpr const TextMetrics& fontMetrics(UiFontStyle style) const noexcept {
            switch (style) {
                case UiFontStyle::Heading:
                    return fontUiHeading;
                case UiFontStyle::MonoSmall:
                    return fontMono;
                case UiFontStyle::Body:
                default:
                    return fontUiBody;
            }
        }
    };

    [[nodiscard]] constexpr ThemeTokens wireframeNeutralTheme() noexcept {
        ThemeTokens t{};
        t.bgCanvas            = Color::fromRgba8(24, 24, 24, 255);
        t.bgPanel             = Color::fromRgba8(36, 36, 36, 255);
        t.bgElevated          = Color::fromRgba8(48, 48, 48, 255);
        t.bgInput             = Color::fromRgba8(28, 28, 28, 255);
        t.bgTopBar            = Color::fromRgba8(30, 30, 30, 255);
        t.bgPanelHeader       = Color::fromRgba8(44, 44, 44, 255);
        t.bgSegmented         = Color::fromRgba8(22, 22, 22, 255);
        t.shadowColor         = Color::fromRgba8(0, 0, 0, 0);
        t.nodeTriggerTop      = Color::fromRgba8(168, 168, 168, 255);
        t.nodeTriggerBottom   = Color::fromRgba8(132, 132, 132, 255);
        t.nodeTransformTop    = Color::fromRgba8(196, 196, 196, 255);
        t.nodeTransformBottom = Color::fromRgba8(152, 152, 152, 255);
        t.nodeMaterialTop     = Color::fromRgba8(148, 148, 148, 255);
        t.nodeMaterialBottom  = Color::fromRgba8(116, 116, 116, 255);
        t.textPrimary         = Color::fromRgba8(232, 232, 232, 255);
        t.textSecondary       = Color::fromRgba8(184, 184, 184, 255);
        t.textMuted           = Color::fromRgba8(128, 128, 128, 255);
        t.textOnAccent        = Color::fromRgba8(16, 16, 16, 255);
        t.accentPrimary       = Color::fromRgba8(208, 208, 208, 255);
        t.accentHover         = Color::fromRgba8(232, 232, 232, 255);
        t.accentMuted         = Color::fromRgba8(96, 96, 96, 255);
        t.accentSecondary     = Color::fromRgba8(168, 168, 168, 255);
        t.accentWarm          = Color::fromRgba8(140, 140, 140, 255);
        t.borderSubtle        = Color::fromRgba8(72, 72, 72, 255);
        t.borderStrong        = Color::fromRgba8(136, 136, 136, 255);
        t.borderFocus         = Color::fromRgba8(240, 240, 240, 255);
        t.statusOk            = Color::fromRgba8(192, 192, 192, 255);
        t.statusWarn          = Color::fromRgba8(164, 164, 164, 255);
        t.statusError         = Color::fromRgba8(224, 224, 224, 255);
        t.badgeVulkanOnly     = Color::fromRgba8(112, 112, 112, 255);

        t.radiusNone   = 0.0f;
        t.radiusSm     = 0.0f;
        t.radiusMd     = 2.0f;
        t.radiusLg     = 2.0f;
        t.shadowLevel1 = 0.0f;
        t.shadowLevel2 = 0.0f;
        return t;
    }

    [[nodiscard]] constexpr ThemeTokens darkDefaultTheme() noexcept {
        ThemeTokens t{};
        // Arunimesta Obsidian Slate — 4-layer surface hierarchy.
        t.bgCanvas            = Color::fromRgba8(17, 21, 27, 255);   // #11151B
        t.bgPanel             = Color::fromRgba8(24, 29, 37, 255);   // #181D25
        t.bgElevated          = Color::fromRgba8(34, 41, 53, 255);   // #222935
        t.bgInput             = Color::fromRgba8(18, 22, 29, 255);   // #12161D
        t.bgTopBar            = Color::fromRgba8(20, 25, 33, 255);   // #141921
        t.bgPanelHeader       = Color::fromRgba8(32, 39, 51, 255);   // #202733
        t.bgSegmented         = Color::fromRgba8(15, 19, 25, 255);   // #0F1319
        t.shadowColor         = Color::fromRgba8(0, 0, 0, 140);
        t.nodeTriggerTop      = Color::fromRgba8(242, 145, 32, 255); // #F29120
        t.nodeTriggerBottom   = Color::fromRgba8(194, 96, 16, 255);
        t.nodeTransformTop    = Color::fromRgba8(22, 168, 224, 255); // #16A8E0
        t.nodeTransformBottom = Color::fromRgba8(12, 114, 158, 255);
        t.nodeMaterialTop     = Color::fromRgba8(228, 91, 50, 255);  // #E45B32
        t.nodeMaterialBottom  = Color::fromRgba8(176, 60, 30, 255);
        t.textPrimary         = Color::fromRgba8(234, 239, 246, 255);
        t.textSecondary       = Color::fromRgba8(152, 165, 184, 255);
        t.textMuted           = Color::fromRgba8(102, 114, 133, 255);
        t.textOnAccent        = Color::fromRgba8(255, 255, 255, 255);
        t.accentPrimary       = Color::fromRgba8(22, 168, 224, 255); // #16A8E0
        t.accentHover         = Color::fromRgba8(52, 190, 242, 255); // #34BEF2
        t.accentMuted         = Color::fromRgba8(20, 62, 84, 255);
        t.accentSecondary     = Color::fromRgba8(242, 145, 32, 255); // #F29120
        t.accentWarm          = Color::fromRgba8(228, 91, 50, 255);  // #E45B32
        t.borderSubtle        = Color::fromRgba8(42, 51, 66, 255);   // #2A3342
        t.borderStrong        = Color::fromRgba8(64, 77, 98, 255);   // #404D62
        t.borderFocus         = Color::fromRgba8(44, 186, 240, 255); // #2CBAF0
        t.statusOk            = Color::fromRgba8(63, 199, 122, 255);
        t.statusWarn          = Color::fromRgba8(242, 165, 43, 255);
        t.statusError         = Color::fromRgba8(232, 86, 92, 255);
        t.badgeVulkanOnly     = Color::fromRgba8(242, 145, 32, 255);

        t.radiusSm = 4.0f;
        t.radiusMd = 6.0f;
        t.radiusLg = 8.0f;
        return t;
    }

    [[nodiscard]] constexpr ThemeTokens graphiteProTheme() noexcept {
        ThemeTokens t{};
        // Neutral charcoal-graphite dark palette (zero blue tint).
        t.bgCanvas            = Color::fromRgba8(20, 20, 22, 255);
        t.bgPanel             = Color::fromRgba8(28, 28, 31, 255);
        t.bgElevated          = Color::fromRgba8(38, 38, 42, 255);
        t.bgInput             = Color::fromRgba8(22, 22, 24, 255);
        t.bgTopBar            = Color::fromRgba8(24, 24, 27, 255);
        t.bgPanelHeader       = Color::fromRgba8(34, 34, 38, 255);
        t.bgSegmented         = Color::fromRgba8(18, 18, 20, 255);
        t.shadowColor         = Color::fromRgba8(0, 0, 0, 150);
        t.nodeTriggerTop      = Color::fromRgba8(242, 145, 32, 255);
        t.nodeTriggerBottom   = Color::fromRgba8(194, 96, 16, 255);
        t.nodeTransformTop    = Color::fromRgba8(22, 168, 224, 255);
        t.nodeTransformBottom = Color::fromRgba8(12, 114, 158, 255);
        t.nodeMaterialTop     = Color::fromRgba8(228, 91, 50, 255);
        t.nodeMaterialBottom  = Color::fromRgba8(176, 60, 30, 255);
        t.textPrimary         = Color::fromRgba8(236, 236, 240, 255);
        t.textSecondary       = Color::fromRgba8(162, 162, 172, 255);
        t.textMuted           = Color::fromRgba8(110, 110, 120, 255);
        t.textOnAccent        = Color::fromRgba8(255, 255, 255, 255);
        t.accentPrimary       = Color::fromRgba8(44, 168, 232, 255);
        t.accentHover         = Color::fromRgba8(72, 188, 246, 255);
        t.accentMuted         = Color::fromRgba8(32, 68, 88, 255);
        t.accentSecondary     = Color::fromRgba8(240, 147, 43, 255);
        t.accentWarm          = Color::fromRgba8(229, 80, 57, 255);
        t.borderSubtle        = Color::fromRgba8(46, 46, 52, 255);
        t.borderStrong        = Color::fromRgba8(70, 70, 79, 255);
        t.borderFocus         = Color::fromRgba8(60, 180, 240, 255);
        t.statusOk            = Color::fromRgba8(63, 199, 122, 255);
        t.statusWarn          = Color::fromRgba8(242, 165, 43, 255);
        t.statusError         = Color::fromRgba8(232, 86, 92, 255);
        t.badgeVulkanOnly     = Color::fromRgba8(240, 147, 43, 255);

        t.radiusSm = 4.0f;
        t.radiusMd = 6.0f;
        t.radiusLg = 8.0f;
        return t;
    }

    [[nodiscard]] constexpr ThemeTokens lightStudioTheme() noexcept {
        ThemeTokens t{};
        // Crisp light studio palette with strong legibility.
        t.bgCanvas            = Color::fromRgba8(228, 232, 238, 255);
        t.bgPanel             = Color::fromRgba8(242, 244, 248, 255);
        t.bgElevated          = Color::fromRgba8(255, 255, 255, 255);
        t.bgInput             = Color::fromRgba8(233, 237, 243, 255);
        t.bgTopBar            = Color::fromRgba8(235, 238, 244, 255);
        t.bgPanelHeader       = Color::fromRgba8(229, 233, 240, 255);
        t.bgSegmented         = Color::fromRgba8(220, 226, 235, 255);
        t.shadowColor         = Color::fromRgba8(15, 23, 42, 50);
        t.nodeTriggerTop      = Color::fromRgba8(230, 128, 20, 255);
        t.nodeTriggerBottom   = Color::fromRgba8(196, 100, 12, 255);
        t.nodeTransformTop    = Color::fromRgba8(14, 134, 200, 255);
        t.nodeTransformBottom = Color::fromRgba8(10, 104, 158, 255);
        t.nodeMaterialTop     = Color::fromRgba8(217, 72, 38, 255);
        t.nodeMaterialBottom  = Color::fromRgba8(178, 52, 24, 255);
        t.textPrimary         = Color::fromRgba8(26, 32, 44, 255);
        t.textSecondary       = Color::fromRgba8(74, 85, 104, 255);
        t.textMuted           = Color::fromRgba8(113, 128, 150, 255);
        t.textOnAccent        = Color::fromRgba8(255, 255, 255, 255);
        t.accentPrimary       = Color::fromRgba8(14, 134, 200, 255);
        t.accentHover         = Color::fromRgba8(22, 156, 230, 255);
        t.accentMuted         = Color::fromRgba8(203, 232, 248, 255);
        t.accentSecondary     = Color::fromRgba8(217, 119, 6, 255);
        t.accentWarm          = Color::fromRgba8(217, 72, 38, 255);
        t.borderSubtle        = Color::fromRgba8(203, 211, 223, 255);
        t.borderStrong        = Color::fromRgba8(154, 166, 184, 255);
        t.borderFocus         = Color::fromRgba8(14, 134, 200, 255);
        t.statusOk            = Color::fromRgba8(31, 157, 85, 255);
        t.statusWarn          = Color::fromRgba8(217, 119, 6, 255);
        t.statusError         = Color::fromRgba8(220, 38, 38, 255);
        t.badgeVulkanOnly     = Color::fromRgba8(217, 119, 6, 255);

        t.radiusSm = 4.0f;
        t.radiusMd = 6.0f;
        t.radiusLg = 8.0f;
        return t;
    }

    [[nodiscard]] constexpr ThemeTokens lerpThemeTokens(const ThemeTokens& a, const ThemeTokens& b, float t) noexcept {
        const auto clamped = (t <= 0.0f) ? 0.0f : ((t >= 1.0f) ? 1.0f : t);
        auto       out     = b;
        out.bgCanvas            = lerpColor(a.bgCanvas, b.bgCanvas, clamped);
        out.bgPanel             = lerpColor(a.bgPanel, b.bgPanel, clamped);
        out.bgElevated          = lerpColor(a.bgElevated, b.bgElevated, clamped);
        out.bgInput             = lerpColor(a.bgInput, b.bgInput, clamped);
        out.bgTopBar            = lerpColor(a.bgTopBar, b.bgTopBar, clamped);
        out.bgPanelHeader       = lerpColor(a.bgPanelHeader, b.bgPanelHeader, clamped);
        out.bgSegmented         = lerpColor(a.bgSegmented, b.bgSegmented, clamped);
        out.shadowColor         = lerpColor(a.shadowColor, b.shadowColor, clamped);
        out.nodeTriggerTop      = lerpColor(a.nodeTriggerTop, b.nodeTriggerTop, clamped);
        out.nodeTriggerBottom   = lerpColor(a.nodeTriggerBottom, b.nodeTriggerBottom, clamped);
        out.nodeTransformTop    = lerpColor(a.nodeTransformTop, b.nodeTransformTop, clamped);
        out.nodeTransformBottom = lerpColor(a.nodeTransformBottom, b.nodeTransformBottom, clamped);
        out.nodeMaterialTop     = lerpColor(a.nodeMaterialTop, b.nodeMaterialTop, clamped);
        out.nodeMaterialBottom  = lerpColor(a.nodeMaterialBottom, b.nodeMaterialBottom, clamped);
        out.textPrimary         = lerpColor(a.textPrimary, b.textPrimary, clamped);
        out.textSecondary       = lerpColor(a.textSecondary, b.textSecondary, clamped);
        out.textMuted           = lerpColor(a.textMuted, b.textMuted, clamped);
        out.textOnAccent        = lerpColor(a.textOnAccent, b.textOnAccent, clamped);
        out.accentPrimary       = lerpColor(a.accentPrimary, b.accentPrimary, clamped);
        out.accentHover         = lerpColor(a.accentHover, b.accentHover, clamped);
        out.accentMuted         = lerpColor(a.accentMuted, b.accentMuted, clamped);
        out.accentSecondary     = lerpColor(a.accentSecondary, b.accentSecondary, clamped);
        out.accentWarm          = lerpColor(a.accentWarm, b.accentWarm, clamped);
        out.borderSubtle        = lerpColor(a.borderSubtle, b.borderSubtle, clamped);
        out.borderStrong        = lerpColor(a.borderStrong, b.borderStrong, clamped);
        out.borderFocus         = lerpColor(a.borderFocus, b.borderFocus, clamped);
        out.statusOk            = lerpColor(a.statusOk, b.statusOk, clamped);
        out.statusWarn          = lerpColor(a.statusWarn, b.statusWarn, clamped);
        out.statusError         = lerpColor(a.statusError, b.statusError, clamped);
        out.badgeVulkanOnly     = lerpColor(a.badgeVulkanOnly, b.badgeVulkanOnly, clamped);
        out.radiusSm            = lerpFloat(a.radiusSm, b.radiusSm, clamped);
        out.radiusMd            = lerpFloat(a.radiusMd, b.radiusMd, clamped);
        out.radiusLg            = lerpFloat(a.radiusLg, b.radiusLg, clamped);
        return out;
    }
}
