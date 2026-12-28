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

        buildMainMenuBar(ui, state, result);
        buildTopBar(ui, state, result);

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
        buildStatusBar(ui, state, stats);

        // Built last so the overlay renders on top of all panels and blocks click-through.
        buildSettingsPopover(ui, state, result);

        // Keep active UI theme synchronized with state (covers button clicks, popover, Undo/Redo, and external calls).
        const aru::ui::ThemeTokens desiredTheme = state.darkTheme
            ? aru::ui::darkDefaultTheme()
            : aru::ui::wireframeNeutralTheme();
        if (ui.theme().bgCanvas != desiredTheme.bgCanvas) {
            ui.setTheme(desiredTheme);
            result.themeChanged = true;
        }

        return result;
    }
}
