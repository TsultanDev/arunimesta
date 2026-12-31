module;
#include <cstdint>
#include <span>
#include <string_view>

export module aru.editor:Workspace;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;

export namespace aru::editor {
    struct EditorBuildResult {
        aru::ui::ViewportSlotResult viewport{};
        bool                        themeChanged{false};
        bool                        requestExit{false};
        bool                        requestLaunchRuntime{false};
        bool                        requestStopRuntime{false};
        bool                        requestReloadShaders{false};
        bool                        requestExportSpritePng{false};
    };

    [[nodiscard]] aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state);

    [[nodiscard]] aru::base::Result<void> setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode);
    [[nodiscard]] aru::base::Result<void> setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile);
    [[nodiscard]] aru::base::Result<void> startPreview(EditorWorkspaceState& state);
    void                                  pausePreview(EditorWorkspaceState& state) noexcept;
    [[nodiscard]] aru::base::Result<void> stopPreview(EditorWorkspaceState& state);
    [[nodiscard]] aru::base::Result<uint32_t> addBehaviorNode(EditorWorkspaceState& state, aru::engine::BehaviorNodeKind kind);
    [[nodiscard]] aru::base::Result<void>     removeBehaviorNode(EditorWorkspaceState& state, uint32_t nodeId);
    [[nodiscard]] aru::base::Result<void>     connectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId);
    [[nodiscard]] aru::base::Result<void>     disconnectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId);
    [[nodiscard]] aru::base::Result<void>     updateBehaviorNode(
        EditorWorkspaceState&            state,
        const aru::engine::BehaviorNode& oldNode,
        const aru::engine::BehaviorNode& newNode
    );
    [[nodiscard]] aru::base::Result<void> setTriangleSpeed(EditorWorkspaceState& state, float speed);
    [[nodiscard]] aru::base::Result<void> setTriangleScale(EditorWorkspaceState& state, float scale);
    [[nodiscard]] aru::base::Result<void> setDarkTheme(EditorWorkspaceState& state, bool dark);
    [[nodiscard]] aru::base::Result<void> setWireframe(EditorWorkspaceState& state, bool wireframe);
    [[nodiscard]] aru::base::Result<void> setPassEnabled(EditorWorkspaceState& state, aru::renderer::RenderPassId passId, bool enabled);
    [[nodiscard]] aru::base::Result<void> setViewportDimension(EditorWorkspaceState& state, ViewportDimension dimension);
    [[nodiscard]] aru::base::Result<void> addPrimitiveEntity(EditorWorkspaceState& state, aru::engine::PrimitiveMeshKind kind);
    [[nodiscard]] aru::base::Result<void> deleteEntity(EditorWorkspaceState& state, aru::engine::EntityId entity);
    [[nodiscard]] aru::base::Result<void> setEntityTransform(
        EditorWorkspaceState&                  state,
        aru::engine::EntityId                  entity,
        const aru::engine::TransformComponent& oldTransform,
        const aru::engine::TransformComponent& newTransform
    );
    [[nodiscard]] aru::base::Result<void> setEntityVisible(EditorWorkspaceState& state, aru::engine::EntityId entity, bool visible);
    [[nodiscard]] aru::base::Result<void> commitSpriteStroke(
        EditorWorkspaceState&      state,
        uint32_t                   oldWidth,
        uint32_t                   oldHeight,
        std::span<const uint32_t>  oldPixels
    );
    [[nodiscard]] aru::base::Result<void> setEntityMaterial(
        EditorWorkspaceState&  state,
        aru::engine::EntityId  entity,
        const aru::math::Vec4& oldColor,
        const aru::math::Vec4& oldRimColor,
        float                  oldRimPower,
        const aru::math::Vec4& newColor,
        const aru::math::Vec4& newRimColor,
        float                  newRimPower
    );
    void recordShaderReloadResult(
        EditorWorkspaceState& state,
        std::string_view      shaderName,
        bool                  ok,
        std::string_view      diagnostic
    );
    [[nodiscard]] aru::base::Result<void> saveActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});
    [[nodiscard]] aru::base::Result<void> loadActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});

    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats,
        uint64_t                    customSpriteTextureId = 0u
    );
}
