module;
#include <cstdint>

export module aru.editor:Panels;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;
import :Workspace;

export namespace aru::editor {
    void buildMainMenuBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildTopBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildEditorSettingsSection(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildSettingsPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
    void buildLeftPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
    void buildViewportPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, uint64_t viewportTextureId, EditorBuildResult& result);
    void buildInspectorPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
    void buildBottomDockPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats, uint64_t customSpriteTextureId, EditorBuildResult& result);
    void buildStatusBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats);
}
