module;
#include <cstdint>

export module aru.ui:Theme;

import :Types;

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
        t.bgCanvas            = Color::fromRgba8(22, 26, 32, 255);
        t.bgPanel             = Color::fromRgba8(30, 35, 43, 255);
        t.bgElevated          = Color::fromRgba8(39, 46, 56, 255);
        t.bgInput             = Color::fromRgba8(23, 27, 34, 255);
        t.bgTopBar            = Color::fromRgba8(25, 30, 38, 255);
        t.bgPanelHeader       = Color::fromRgba8(34, 41, 51, 255);
        t.bgSegmented         = Color::fromRgba8(19, 23, 29, 255);
        t.shadowColor         = Color::fromRgba8(0, 0, 0, 115);
        t.nodeTriggerTop      = Color::fromRgba8(240, 138, 29, 255);
        t.nodeTriggerBottom   = Color::fromRgba8(196, 98, 16, 255);
        t.nodeTransformTop    = Color::fromRgba8(18, 162, 218, 255);
        t.nodeTransformBottom = Color::fromRgba8(10, 114, 158, 255);
        t.nodeMaterialTop     = Color::fromRgba8(230, 96, 52, 255);
        t.nodeMaterialBottom  = Color::fromRgba8(178, 62, 32, 255);
        t.textPrimary         = Color::fromRgba8(228, 233, 240, 255);
        t.textSecondary       = Color::fromRgba8(154, 166, 182, 255);
        t.textMuted           = Color::fromRgba8(105, 117, 134, 255);
        t.textOnAccent        = Color::fromRgba8(255, 255, 255, 255);
        t.accentPrimary       = Color::fromRgba8(10, 157, 212, 255);
        t.accentHover         = Color::fromRgba8(38, 180, 232, 255);
        t.accentMuted         = Color::fromRgba8(22, 70, 92, 255);
        t.accentSecondary     = Color::fromRgba8(240, 138, 29, 255);
        t.accentWarm          = Color::fromRgba8(224, 86, 43, 255);
        t.borderSubtle        = Color::fromRgba8(45, 53, 66, 255);
        t.borderStrong        = Color::fromRgba8(68, 80, 99, 255);
        t.borderFocus         = Color::fromRgba8(38, 180, 232, 255);
        t.statusOk            = Color::fromRgba8(63, 199, 122, 255);
        t.statusWarn          = Color::fromRgba8(240, 165, 43, 255);
        t.statusError         = Color::fromRgba8(232, 86, 92, 255);
        t.badgeVulkanOnly     = Color::fromRgba8(240, 138, 29, 255);

        t.radiusSm = 4.0f;
        t.radiusMd = 6.0f;
        t.radiusLg = 8.0f;
        return t;
    }
}
