module;
#include <cstdint>
#include <string>

export module aru.editor:Panels;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;
import :Workspace;

export namespace aru::editor {
    [[nodiscard]] aru::ui::ThemeTokens themeTokensForPreset(EditorThemePreset preset) noexcept;
    void applyLayoutPreset(EditorWorkspaceState& state, EditorLayoutPreset preset) noexcept;
    void applyThemePreset(EditorWorkspaceState& state, EditorThemePreset preset);
    void focusCameraOnSelectedEntity(EditorWorkspaceState& state) noexcept;
    void pushEditorToast(EditorWorkspaceState& state, std::string message, bool isError = false);
    void buildMainMenuBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildTopBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildEditorSettingsSection(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildSettingsPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildMaterialColorPickerPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
    void buildCommandPaletteOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildGraphContextMenuOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
    void buildToastOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
    void buildLeftPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        aru::ui::SizeSpec           widthOverride  = aru::ui::SizeSpec::fit(),
        aru::ui::SizeSpec           heightOverride = aru::ui::SizeSpec::fill(),
        bool                        useOverrides   = false
    );
    void buildViewportPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, uint64_t viewportTextureId, EditorBuildResult& result);
    void buildInspectorPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        aru::ui::SizeSpec           widthOverride  = aru::ui::SizeSpec::fit(),
        aru::ui::SizeSpec           heightOverride = aru::ui::SizeSpec::fill(),
        bool                        useOverrides   = false
    );
    void buildBottomDockPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats, uint64_t customSpriteTextureId, EditorBuildResult& result);
    void buildStatusBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats);
}
