module;
#include <cstdint>

export module aru.editor:Workspace;

import aru.core;
import aru.renderer;
import aru.ui;
import :Types;

export namespace aru::editor {
    struct EditorBuildResult {
        aru::ui::ViewportSlotResult viewport{};
        bool                        themeChanged{false};
        bool                        requestExit{false};
    };

    [[nodiscard]] aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state);

    [[nodiscard]] aru::base::Result<void> setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode);
    [[nodiscard]] aru::base::Result<void> setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile);
    [[nodiscard]] aru::base::Result<void> setPlaying(EditorWorkspaceState& state, bool playing);
    [[nodiscard]] aru::base::Result<void> setTriangleSpeed(EditorWorkspaceState& state, float speed);
    [[nodiscard]] aru::base::Result<void> setTriangleScale(EditorWorkspaceState& state, float scale);
    [[nodiscard]] aru::base::Result<void> setDarkTheme(EditorWorkspaceState& state, bool dark);
    [[nodiscard]] aru::base::Result<void> setWireframe(EditorWorkspaceState& state, bool wireframe);
    [[nodiscard]] aru::base::Result<void> setPassEnabled(EditorWorkspaceState& state, aru::renderer::RenderPassId passId, bool enabled);
    [[nodiscard]] aru::base::Result<void> setViewportDimension(EditorWorkspaceState& state, ViewportDimension dimension);

    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats
    );
}
