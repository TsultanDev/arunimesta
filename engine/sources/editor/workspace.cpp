module;
#include <cstdint>

module aru.editor;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;
import :Workspace;
import :Panels;

namespace aru::editor {
    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats,
        uint64_t                    customSpriteTextureId
    ) {
        EditorBuildResult result{};
        ui.setReducedMotion(!state.uiAnimationsEnabled);

        const auto& in       = ui.input();
        const bool  ctrlDown = in.isKeyDown(aru::windowing::KeyCode::LeftControl) ||
                               in.isKeyDown(aru::windowing::KeyCode::RightControl);
        if (ctrlDown && in.isKeyPressed(aru::windowing::KeyCode::K)) {
            state.commandPaletteOpen = !state.commandPaletteOpen;
            if (state.commandPaletteOpen) {
                state.commandPaletteQuery.clear();
                state.commandPaletteSelectedIndex = 0u;
                state.commandPaletteJustOpened    = true;
                state.settingsPopoverOpen         = false;
                state.materialPickerOpen          = false;
                state.graphContextMenuOpen        = false;
            }
        }

        buildMainMenuBar(ui, state, result);
        buildTopBar(ui, state, result);

        const EditorLayoutPreset preset = state.layoutConfig.layoutPreset;
        if (preset == EditorLayoutPreset::Focus) {
            aru::ui::beginPanel(ui, "MiddleArea", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fill(),
                .padding        = {},
                .gap            = 0.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            buildViewportPanel(ui, state, viewportTextureId, result);
            static_cast<void>(aru::ui::splitter(ui, "RightSplitter", aru::ui::LayoutDirection::Row, state.rightSplitRatio, 0.55f, 0.88f));
            const float rightFrac = aru::math::clamp(1.0f - aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f), 0.12f, 0.45f);
            buildInspectorPanel(ui, state, aru::ui::SizeSpec::fraction(rightFrac), aru::ui::SizeSpec::fill(), true);
            aru::ui::endPanel(ui);
        }
        else if (preset == EditorLayoutPreset::Wide) {
            const float middleFrac = aru::math::clamp(state.bottomSplitRatio, 0.35f, 0.85f);
            const float rightFrac  = aru::math::clamp(1.0f - aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f), 0.16f, 0.45f);

            aru::ui::beginPanel(ui, "MiddleArea", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fraction(middleFrac),
                .padding        = {},
                .gap            = 0.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            buildViewportPanel(ui, state, viewportTextureId, result);
            static_cast<void>(aru::ui::splitter(ui, "RightSplitter", aru::ui::LayoutDirection::Row, state.rightSplitRatio, 0.55f, 0.88f));

            aru::ui::beginPanel(ui, "RightStack", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Column,
                .width          = aru::ui::SizeSpec::fraction(rightFrac),
                .height         = aru::ui::SizeSpec::fill(),
                .padding        = {},
                .gap            = 4.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            buildLeftPanel(ui, state, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fraction(0.42f), true);
            buildInspectorPanel(ui, state, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fill(), true);
            aru::ui::endPanel(ui);

            aru::ui::endPanel(ui);

            static_cast<void>(aru::ui::splitter(ui, "BottomSplitter", aru::ui::LayoutDirection::Column, state.bottomSplitRatio, 0.35f, 0.85f));
            buildBottomDockPanel(ui, state, stats, customSpriteTextureId, result);
        }
        else {
            const float middleFrac = aru::math::clamp(state.bottomSplitRatio, 0.35f, 0.85f);
            aru::ui::beginPanel(ui, "MiddleArea", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fraction(middleFrac),
                .padding        = {},
                .gap            = 0.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });

            buildLeftPanel(ui, state);
            static_cast<void>(aru::ui::splitter(ui, "LeftSplitter", aru::ui::LayoutDirection::Row, state.leftSplitRatio, 0.12f, 0.40f));
            buildViewportPanel(ui, state, viewportTextureId, result);
            static_cast<void>(aru::ui::splitter(ui, "RightSplitter", aru::ui::LayoutDirection::Row, state.rightSplitRatio, 0.55f, 0.88f));
            buildInspectorPanel(ui, state);

            aru::ui::endPanel(ui);

            static_cast<void>(aru::ui::splitter(ui, "BottomSplitter", aru::ui::LayoutDirection::Column, state.bottomSplitRatio, 0.35f, 0.85f));
            buildBottomDockPanel(ui, state, stats, customSpriteTextureId, result);
        }

        buildStatusBar(ui, state, stats);

        // Built last so overlays render on top of all panels and block click-through.
        buildSettingsPopover(ui, state, result);
        buildMaterialColorPickerPopover(ui, state);
        buildCommandPaletteOverlay(ui, state, result);
        buildGraphContextMenuOverlay(ui, state);
        buildToastOverlay(ui, state);

        // Keep active UI theme synchronized with state (covers button clicks, popover, Undo/Redo, and external calls).
        if (!state.darkTheme && state.themePreset != EditorThemePreset::Wireframe) {
            state.themePreset = EditorThemePreset::Wireframe;
        }
        else if (state.darkTheme && state.themePreset == EditorThemePreset::Wireframe) {
            state.themePreset = EditorThemePreset::ObsidianSlate;
        }

        const aru::ui::ThemeTokens targetTheme = themeTokensForPreset(state.themePreset);
        auto preserveMetrics = [](aru::ui::ThemeTokens& dst, const aru::ui::ThemeTokens& src) noexcept {
            dst.fontUiSm      = src.fontUiSm;
            dst.fontUiBody    = src.fontUiBody;
            dst.fontUiHeading = src.fontUiHeading;
            dst.fontMono      = src.fontMono;
        };

        if (state.appliedThemePreset != state.themePreset) {
            state.appliedThemePreset = state.themePreset;
            if (!ui.reducedMotion()) {
                state.themeCrossFadeFrom   = ui.theme();
                state.themeCrossFadeActive = true;
                ++state.themeCrossFadeGeneration;
            }
            else {
                state.themeCrossFadeActive = false;
            }
        }

        if (state.themeCrossFadeActive && !ui.reducedMotion()) {
            const auto fadeId = aru::ui::combineWidgetId(
                aru::ui::makeWidgetId("ThemeCrossFade"),
                state.themeCrossFadeGeneration
            );
            const float fadeT = ui.animations().animateAppear(fadeId, targetTheme.motionNormal, aru::ui::EasingKind::EaseOutCubic);
            aru::ui::ThemeTokens blended = aru::ui::lerpThemeTokens(state.themeCrossFadeFrom, targetTheme, fadeT);
            preserveMetrics(blended, ui.theme());
            ui.setTheme(blended);
            result.themeChanged = true;
            if (fadeT >= 1.0f) {
                state.themeCrossFadeActive = false;
            }
        }
        else if (ui.theme().bgCanvas != targetTheme.bgCanvas) {
            aru::ui::ThemeTokens applied = targetTheme;
            preserveMetrics(applied, ui.theme());
            ui.setTheme(applied);
            result.themeChanged = true;
        }

        return result;
    }
}
