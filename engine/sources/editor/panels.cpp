module;
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.editor;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;
import :SpriteMicroEditor;
import :Workspace;
import :Panels;

namespace aru::editor {
    namespace {
        inline constexpr size_t maxConsoleLogs = 64u;

        [[nodiscard]] bool isEntityVisible(
            const aru::engine::Scene& scene,
            aru::engine::EntityId     entity,
            bool&                     outHasRenderable
        ) noexcept {
            if (const aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity)) {
                outHasRenderable = true;
                return mesh->visible;
            }
            if (const aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(entity)) {
                outHasRenderable = true;
                return sprite->visible;
            }
            outHasRenderable = false;
            return true;
        }

        [[nodiscard]] std::string_view entityDisplayName(
            const aru::engine::Scene& scene,
            aru::engine::EntityId     entity
        ) noexcept {
            const aru::engine::NameComponent* nameComp = scene.names().get(entity);
            if (nameComp != nullptr && !nameComp->name.empty()) {
                return nameComp->name;
            }
            return "Entity";
        }

        void selectPreferredEntity(EditorWorkspaceState& state) noexcept {
            const aru::engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
            if (pyramid.isValid()) {
                state.selectedEntity = pyramid;
                return;
            }
            const auto entities  = state.scene.entities();
            state.selectedEntity = entities.empty() ? aru::engine::EntityId{} : entities.front();
        }

        void clearUndoState(EditorWorkspaceState& state) noexcept {
            state.commandHistory.clear();
            state.transformUndoRecords.clear();
            state.visibilityUndoRecords.clear();
            state.entityUndoRecords.clear();
            state.behaviorNodeUndoRecords.clear();
            state.behaviorEdgeUndoRecords.clear();
            state.behaviorEditUndoRecords.clear();
            state.spriteUndoRecords.clear();
            state.materialUndoRecords.clear();
            state.spriteStrokeActive = false;
            state.spriteStrokeStartPixels.clear();
            state.pendingLinkFromNodeId = 0u;
        }

        void markSceneDirtyIfEditing(EditorWorkspaceState& state) noexcept {
            if (state.previewState == PreviewState::Editing) {
                state.sceneDirty = true;
            }
        }

        void resetPreviewState(EditorWorkspaceState& state) noexcept {
            state.previewState          = PreviewState::Editing;
            state.justEnteredPreview    = false;
            state.previewSnapshotArucsn.clear();
            state.selectedBehaviorNodeId = 0u;
            state.pendingLinkFromNodeId  = 0u;
            state.stepClock.reset();
        }

        void resetGizmoDragState(EditorWorkspaceState& state) noexcept {
            state.hoveredGizmoAxis        = 0u;
            state.draggingGizmoAxis       = 0u;
            state.gizmoDragStartParam     = 0.0f;
            state.gizmoDragStartTransform = {};
        }

        [[nodiscard]] constexpr aru::windowing::KeyCode nextCycledBehaviorKey(aru::windowing::KeyCode key) noexcept {
            switch (key) {
                case aru::windowing::KeyCode::Space:
                    return aru::windowing::KeyCode::W;
                case aru::windowing::KeyCode::W:
                    return aru::windowing::KeyCode::A;
                case aru::windowing::KeyCode::A:
                    return aru::windowing::KeyCode::S;
                case aru::windowing::KeyCode::S:
                    return aru::windowing::KeyCode::D;
                case aru::windowing::KeyCode::D:
                default:
                    return aru::windowing::KeyCode::Space;
            }
        }

        [[nodiscard]] std::string formatBehaviorNodeSubtitle(
            const aru::engine::Scene&        scene,
            const aru::engine::BehaviorNode& node
        ) {
            switch (node.kind) {
                case aru::engine::BehaviorNodeKind::OnPlay:
                    return "When Preview starts";
                case aru::engine::BehaviorNodeKind::OnTick:
                    return "Every fixed tick";
                case aru::engine::BehaviorNodeKind::OnKeyHeld:
                    return std::format("Hold: {}", aru::engine::behaviorKeyName(node.key));
                case aru::engine::BehaviorNodeKind::OnKeyPressed:
                    return std::format("Press: {}", aru::engine::behaviorKeyName(node.key));
                default:
                    break;
            }

            const aru::engine::EntityId target     = scene.findEntityByUid(node.target_entity_uid);
            const std::string_view      targetName = target.isValid() ? entityDisplayName(scene, target) : std::string_view{"No target"};
            switch (node.kind) {
                case aru::engine::BehaviorNodeKind::RotateEntity:
                case aru::engine::BehaviorNodeKind::MoveEntity:
                case aru::engine::BehaviorNodeKind::PulseScale:
                    return std::format("{} | {:.2f}", targetName, node.scalar_a);
                case aru::engine::BehaviorNodeKind::OrbitAround:
                    return std::format("{} | R={:.2f}", targetName, node.scalar_a);
                case aru::engine::BehaviorNodeKind::SetColor:
                    return std::format("{} | Color", targetName);
                case aru::engine::BehaviorNodeKind::ToggleVisible:
                    return std::format("{} | Toggle", targetName);
                default:
                    return std::string{targetName};
            }
        }

        [[nodiscard]] constexpr std::string_view refreshHintName(aru::ui::FrameRefreshHint hint) noexcept {
            switch (hint) {
                case aru::ui::FrameRefreshHint::Idle:
                    return "Idle";
                case aru::ui::FrameRefreshHint::RedrawOnce:
                    return "RedrawOnce";
                case aru::ui::FrameRefreshHint::Continuous:
                    return "Continuous";
                default:
                    return "Unknown";
            }
        }

        void appendConsoleLog(EditorWorkspaceState& state, std::string line) {
            if (state.consoleLogs.size() >= maxConsoleLogs) {
                state.consoleLogs.erase(state.consoleLogs.begin());
            }
            state.consoleLogs.push_back(std::move(line));
        }

        [[nodiscard]] bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
            if (needle.empty()) {
                return true;
            }
            if (needle.size() > haystack.size()) {
                return false;
            }
            const size_t maxStart = haystack.size() - needle.size();
            for (size_t i = 0u; i <= maxStart; ++i) {
                bool match = true;
                for (size_t j = 0u; j < needle.size(); ++j) {
                    const int hc = std::tolower(static_cast<unsigned char>(haystack[i + j]));
                    const int nc = std::tolower(static_cast<unsigned char>(needle[j]));
                    if (hc != nc) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] aru::ui::UiIconId entityIcon(
            const aru::engine::Scene& scene,
            aru::engine::EntityId     entity
        ) noexcept {
            if (const aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity)) {
                switch (mesh->mesh_kind) {
                    case aru::engine::PrimitiveMeshKind::Pyramid:
                        return aru::ui::UiIconId::Pyramid;
                    case aru::engine::PrimitiveMeshKind::Sphere:
                        return aru::ui::UiIconId::Sphere;
                    case aru::engine::PrimitiveMeshKind::Cube:
                    case aru::engine::PrimitiveMeshKind::Plane:
                    default:
                        return aru::ui::UiIconId::Cube;
                }
            }
            if (scene.cameras().has(entity)) {
                return aru::ui::UiIconId::Camera;
            }
            if (scene.lights().has(entity)) {
                return aru::ui::UiIconId::Light;
            }
            if (scene.spriteRenderers().has(entity)) {
                return aru::ui::UiIconId::Sprite;
            }
            return aru::ui::UiIconId::Node;
        }

        [[nodiscard]] constexpr aru::ui::UiIconId renderPassIcon(const aru::renderer::RenderPassInfo* pass, std::string_view title) noexcept {
            if (pass != nullptr) {
                switch (pass->kind) {
                    case aru::renderer::RenderPassKind::Scene2D:
                        return aru::ui::UiIconId::Sprite;
                    case aru::renderer::RenderPassKind::UiOverlay:
                        return aru::ui::UiIconId::Layers;
                    case aru::renderer::RenderPassKind::Scene3D:
                    default:
                        return (title == "Grid3DPass") ? aru::ui::UiIconId::Layers : aru::ui::UiIconId::Cube;
                }
            }
            if (title == "Sprite2DPass") {
                return aru::ui::UiIconId::Sprite;
            }
            if (title == "Grid3DPass" || title == "UiComposite") {
                return aru::ui::UiIconId::Layers;
            }
            return aru::ui::UiIconId::Cube;
        }

        [[nodiscard]] aru::ui::Color consoleLineColor(std::string_view line, const aru::ui::ThemeTokens& theme) noexcept {
            if (line.find("[Error]") != std::string_view::npos || line.find("[ERR]") != std::string_view::npos) {
                return theme.statusError;
            }
            if (line.find("[Undo]") != std::string_view::npos) {
                return theme.statusWarn;
            }
            if (line.find("[Shader]") != std::string_view::npos) {
                return theme.accentPrimary;
            }
            return theme.textPrimary;
        }

        void buildBehaviorGraphCanvas(
            aru::ui::handle::UiContext& ui,
            EditorWorkspaceState&       state
        ) {
            constexpr aru::math::Vec2  nodeSize{180.0f, 68.0f};
            const aru::ui::ThemeTokens theme = ui.theme();

            aru::ui::beginPanel(ui, "BehaviorToolbar", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fixed(34.0f),
                .padding        = aru::math::EdgeInsets::symmetric(4.0f, 1.0f),
                .gap            = 4.0f,
                .drawBackground = true,
                .drawBorder     = true,
                .elevated       = false
            });

            const bool isPreviewing = (state.previewState == PreviewState::Previewing);
            const bool isPaused     = (state.previewState == PreviewState::Paused);
            if (aru::ui::button(ui, "Preview", aru::ui::ButtonDesc{
                    .selected = isPreviewing,
                    .tone     = isPreviewing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                    .icon     = aru::ui::UiIconId::Play
                }).clicked) {
                static_cast<void>(startPreview(state));
            }
            if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{
                    .selected = isPaused,
                    .tone     = isPaused ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default,
                    .icon     = aru::ui::UiIconId::Pause
                }).clicked) {
                pausePreview(state);
            }
            if (aru::ui::button(ui, "Stop", aru::ui::ButtonDesc{
                    .selected = false,
                    .tone     = aru::ui::ButtonTone::Default,
                    .icon     = aru::ui::UiIconId::Stop
                }).clicked) {
                static_cast<void>(stopPreview(state));
            }
            aru::ui::separatorVertical(ui, 20.0f);

            if (aru::ui::button(ui, "+Tick").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnTick));
            }
            if (aru::ui::button(ui, "+Hold").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnKeyHeld));
            }
            if (aru::ui::button(ui, "+Press").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnKeyPressed));
            }
            if (aru::ui::button(ui, "+Rot").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::RotateEntity));
            }
            if (aru::ui::button(ui, "+Mov").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::MoveEntity));
            }
            if (aru::ui::button(ui, "+Clr").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::SetColor));
            }
            if (aru::ui::button(ui, "+Vis").clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::ToggleVisible));
            }
            aru::ui::separatorVertical(ui, 20.0f);

            const bool linkPending = (state.pendingLinkFromNodeId != 0u);
            if (aru::ui::button(ui, "Link", aru::ui::ButtonDesc{
                    .selected = linkPending,
                    .tone     = linkPending ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                    .icon     = aru::ui::UiIconId::Node
                }).clicked) {
                if (linkPending) {
                    state.pendingLinkFromNodeId = 0u;
                }
                else if (state.selectedBehaviorNodeId != 0u &&
                         state.scene.behaviorGraph().findNode(state.selectedBehaviorNodeId) != nullptr) {
                    state.pendingLinkFromNodeId = state.selectedBehaviorNodeId;
                    appendConsoleLog(state, std::format("[Behavior] Select target node to link from #{}", state.pendingLinkFromNodeId));
                }
            }
            if (aru::ui::button(ui, "Unlink").clicked) {
                if (state.selectedBehaviorNodeId != 0u) {
                    std::vector<aru::engine::BehaviorEdge> outgoing{};
                    for (const aru::engine::BehaviorEdge& edge : state.scene.behaviorGraph().edges()) {
                        if (edge.from_node_id == state.selectedBehaviorNodeId) {
                            outgoing.push_back(edge);
                        }
                    }
                    for (const aru::engine::BehaviorEdge& edge : outgoing) {
                        static_cast<void>(disconnectBehaviorNodes(state, edge.from_node_id, edge.to_node_id));
                    }
                }
            }
            if (aru::ui::button(ui, "Del", aru::ui::ButtonDesc{
                    .icon = aru::ui::UiIconId::Trash
                }).clicked) {
                if (state.selectedBehaviorNodeId != 0u) {
                    static_cast<void>(removeBehaviorNode(state, state.selectedBehaviorNodeId));
                }
            }
            aru::ui::endPanel(ui);

            const auto                             nodesSpan = state.scene.behaviorGraph().nodes();
            const auto                             edgesSpan = state.scene.behaviorGraph().edges();
            std::vector<aru::engine::BehaviorNode> nodesSnapshot(nodesSpan.begin(), nodesSpan.end());
            std::vector<aru::engine::BehaviorEdge> edgesSnapshot(edgesSpan.begin(), edgesSpan.end());

            auto findSnapshotPos = [&](uint32_t nodeId, aru::math::Vec2& outPos) noexcept -> bool {
                for (const aru::engine::BehaviorNode& n : nodesSnapshot) {
                    if (n.id == nodeId) {
                        outPos = n.editor_position;
                        return true;
                    }
                }
                return false;
            };

            aru::ui::beginGraphCanvas(ui, "BehaviorCanvas");
            for (const aru::engine::BehaviorEdge& edge : edgesSnapshot) {
                aru::math::Vec2 fromOrigin{};
                aru::math::Vec2 toOrigin{};
                if (findSnapshotPos(edge.from_node_id, fromOrigin) && findSnapshotPos(edge.to_node_id, toOrigin)) {
                    const aru::math::Vec2 fromPos{fromOrigin.x + nodeSize.x, fromOrigin.y + nodeSize.y * 0.5f};
                    const aru::math::Vec2 toPos{toOrigin.x, toOrigin.y + nodeSize.y * 0.5f};
                    aru::ui::graphEdge(ui, fromPos, toPos);
                }
            }

            for (const aru::engine::BehaviorNode& node : nodesSnapshot) {
                const bool        isTrigger = aru::engine::isBehaviorTrigger(node.kind);
                const std::string nodeIdStr = std::format("bnode_{}", node.id);
                const std::string subtitle  = formatBehaviorNodeSubtitle(state.scene, node);
                aru::math::Vec2   pos       = node.editor_position;

                aru::ui::GraphNodeDesc nodeDesc{};
                nodeDesc.subtitle             = subtitle;
                nodeDesc.useCustomHeaderColor = true;
                nodeDesc.hasInputPort         = !isTrigger;
                nodeDesc.hasOutputPort        = true;
                if (!node.enabled) {
                    nodeDesc.headerColor       = theme.borderStrong;
                    nodeDesc.headerColorBottom = theme.bgPanelHeader;
                    nodeDesc.headerIcon        = isTrigger ? aru::ui::UiIconId::Node : aru::ui::UiIconId::Refresh;
                }
                else if (isTrigger) {
                    nodeDesc.headerColor       = theme.nodeTriggerTop;
                    nodeDesc.headerColorBottom = theme.nodeTriggerBottom;
                    if (node.kind == aru::engine::BehaviorNodeKind::OnPlay) {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Play;
                    }
                    else if (node.kind == aru::engine::BehaviorNodeKind::OnTick) {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Refresh;
                    }
                    else {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Node;
                    }
                }
                else if (node.kind == aru::engine::BehaviorNodeKind::SetColor ||
                         node.kind == aru::engine::BehaviorNodeKind::ToggleVisible) {
                    nodeDesc.headerColor       = theme.nodeMaterialTop;
                    nodeDesc.headerColorBottom = theme.nodeMaterialBottom;
                    nodeDesc.headerIcon        = (node.kind == aru::engine::BehaviorNodeKind::SetColor)
                        ? aru::ui::UiIconId::Palette
                        : aru::ui::UiIconId::Eye;
                }
                else {
                    nodeDesc.headerColor       = theme.nodeTransformTop;
                    nodeDesc.headerColorBottom = theme.nodeTransformBottom;
                    if (node.kind == aru::engine::BehaviorNodeKind::RotateEntity) {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Rotate;
                    }
                    else if (node.kind == aru::engine::BehaviorNodeKind::MoveEntity) {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Move;
                    }
                    else if (node.kind == aru::engine::BehaviorNodeKind::PulseScale) {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Scale;
                    }
                    else {
                        nodeDesc.headerIcon = aru::ui::UiIconId::Refresh;
                    }
                }

                const aru::ui::GraphNodeResult nodeRes = aru::ui::graphNode(
                    ui,
                    nodeIdStr,
                    aru::engine::behaviorNodeKindName(node.kind),
                    pos,
                    nodeSize,
                    nodeDesc
                );
                if (nodeRes.dragged) {
                    if (aru::engine::BehaviorNode* mutableNode = state.scene.behaviorGraph().findNode(node.id); mutableNode != nullptr) {
                        mutableNode->editor_position = pos;
                        markSceneDirtyIfEditing(state);
                    }
                }
                if (nodeRes.clicked) {
                    if (state.pendingLinkFromNodeId != 0u && state.pendingLinkFromNodeId != node.id) {
                        const auto linkRes = connectBehaviorNodes(state, state.pendingLinkFromNodeId, node.id);
                        if (!linkRes.has_value()) {
                            appendConsoleLog(state, std::format("[Behavior] Link rejected: {}", linkRes.error().message));
                        }
                        state.pendingLinkFromNodeId = 0u;
                    }
                    state.selectedBehaviorNodeId = node.id;
                }
            }
            aru::ui::endGraphCanvas(ui);
        }

        void buildRenderGraphChain(
            aru::ui::handle::UiContext& ui,
            EditorWorkspaceState&       state
        ) {
            constexpr aru::math::Vec2  nodeSize{160.0f, 64.0f};
            const aru::ui::ThemeTokens theme  = ui.theme();
            const auto                 passes = state.renderGraph.passes();

            if (state.targetProfile == TargetBuildProfile::Portable) {
                aru::ui::beginPanel(ui, "RenderGraphBadgeStrip", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(24.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap            = 8.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                aru::ui::badge(ui, "[Vulkan-only]", theme.badgeVulkanOnly, aru::ui::UiIconId::Layers);
                aru::ui::labelStyled(ui, "Portable profile active", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                aru::ui::endPanel(ui);
            }

            aru::ui::beginGraphCanvas(ui, "RenderGraphCanvas");
            for (size_t i = 0u; i + 1u < state.renderGraphNodes.size(); ++i) {
                const aru::math::Vec2 fromPos{state.renderGraphNodes[i].position.x + nodeSize.x, state.renderGraphNodes[i].position.y + nodeSize.y * 0.5f};
                const aru::math::Vec2 toPos{state.renderGraphNodes[i + 1u].position.x, state.renderGraphNodes[i + 1u].position.y + nodeSize.y * 0.5f};
                aru::ui::graphEdge(ui, fromPos, toPos);
            }
            for (size_t i = 0u; i < state.renderGraphNodes.size(); ++i) {
                EditorGraphNode&                     node    = state.renderGraphNodes[i];
                const aru::renderer::RenderPassInfo* pass    = (i < passes.size()) ? &passes[i] : state.renderGraph.findPassByName(node.title);
                const bool                           enabled = (pass == nullptr) || pass->enabled;
                const bool                           isFirst = (i == 0u);
                const bool                           isLast  = (i + 1u == state.renderGraphNodes.size());

                aru::ui::GraphNodeDesc nodeDesc{};
                nodeDesc.useCustomHeaderColor = true;
                nodeDesc.headerIcon           = renderPassIcon(pass, node.title);
                nodeDesc.hasInputPort         = !isFirst;
                nodeDesc.hasOutputPort        = !isLast;
                if (pass != nullptr) {
                    nodeDesc.subtitle = aru::renderer::renderPassKindName(pass->kind);
                }
                if (!enabled) {
                    nodeDesc.headerColor       = theme.borderStrong;
                    nodeDesc.headerColorBottom = theme.bgPanelHeader;
                }
                else if (isFirst) {
                    nodeDesc.headerColor       = theme.nodeTriggerTop;
                    nodeDesc.headerColorBottom = theme.nodeTriggerBottom;
                }
                else if (isLast) {
                    nodeDesc.headerColor       = theme.nodeMaterialTop;
                    nodeDesc.headerColorBottom = theme.nodeMaterialBottom;
                }
                else {
                    nodeDesc.headerColor       = theme.nodeTransformTop;
                    nodeDesc.headerColorBottom = theme.nodeTransformBottom;
                }
                static_cast<void>(aru::ui::graphNode(ui, node.id, node.title, node.position, nodeSize, nodeDesc));
            }
            aru::ui::endGraphCanvas(ui);
        }

        void buildAssetList(aru::ui::handle::UiContext& ui) {
            const aru::ui::ThemeTokens theme = ui.theme();
            aru::ui::beginScrollRegion(ui, "AssetScroll", aru::ui::ScrollRegionDesc{
                .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                .gap     = 4.0f
            });
            aru::ui::labelStyled(ui, "shaders/mesh3d.slang    [Vertex + Fragment BDA]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "shaders/grid3d.slang    [Infinite Floor Grid]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "shaders/gizmo3d.slang   [Transform + Triad]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "shaders/sprite2d.slang  [Instanced + Bindless]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "shaders/triangle.slang  [Vertex + Fragment]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "shaders/ui.slang        [SDF + Bindless]", aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::labelStyled(ui, "editor://font_atlas     [TTF 512x512 / fallback]", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
            aru::ui::endScrollRegion(ui);
        }
    }

    void buildMainMenuBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result) {
        aru::ui::beginMenuBar(ui, "MainMenuBar");
        if (aru::ui::beginMenu(ui, "File")) {
            if (aru::ui::menuItem(ui, "New Scene")) {
                clearUndoState(state);
                resetGizmoDragState(state);
                resetPreviewState(state);
                state.sceneDirty = false;
                aru::engine::seedDefaultShowcaseScene(state.scene);
                state.sceneName     = "Default Showcase";
                state.triangleSpeed = 1.0f;
                state.triangleScale = 1.0f;
                selectPreferredEntity(state);
                appendConsoleLog(state, "[Editor] New Scene reset");
            }
            if (aru::ui::menuItem(ui, "Save Scene (.arucsn)")) {
                static_cast<void>(saveActiveScene(state));
            }
            if (aru::ui::menuItem(ui, "Open Scene (.arucsn)")) {
                static_cast<void>(loadActiveScene(state));
            }
            if (aru::ui::menuItem(ui, "Reset Layout")) {
                state.leftSplitRatio   = 0.22f;
                state.rightSplitRatio  = 0.76f;
                state.bottomSplitRatio = 0.68f;
                appendConsoleLog(state, "[Editor] Layout splitters reset");
            }
            aru::ui::menuSeparator(ui);
            if (aru::ui::menuItem(ui, "Exit", "Ctrl+Q")) {
                result.requestExit = true;
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Edit")) {
            if (aru::ui::menuItem(ui, "Undo", "Ctrl+Z")) {
                static_cast<void>(state.commandHistory.undo());
            }
            if (aru::ui::menuItem(ui, "Redo", "Ctrl+Y")) {
                static_cast<void>(state.commandHistory.redo());
            }
            aru::ui::menuSeparator(ui);
            if (aru::ui::menuItem(ui, "Toggle Theme")) {
                static_cast<void>(setDarkTheme(state, !state.darkTheme));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Scene")) {
            if (aru::ui::menuItem(ui, "Play Scene (Window)")) {
                result.requestLaunchRuntime = true;
            }
            if (aru::ui::menuItem(ui, "Preview / Pause", "Space")) {
                if (state.previewState == PreviewState::Previewing) {
                    pausePreview(state);
                }
                else {
                    static_cast<void>(startPreview(state));
                }
            }
            if (aru::ui::menuItem(ui, "Stop Preview")) {
                static_cast<void>(stopPreview(state));
            }
            if (aru::ui::menuItem(ui, "Toggle Grid")) {
                static_cast<void>(setPassEnabled(state, state.grid3dPassId, !state.gridEnabled));
            }
            if (aru::ui::menuItem(ui, "Toggle Gizmo")) {
                static_cast<void>(setPassEnabled(state, state.gizmo3dPassId, !state.gizmoEnabled));
            }
            if (aru::ui::menuItem(ui, "Switch 3D / 2D")) {
                const ViewportDimension nextDim = (state.viewportDimension == ViewportDimension::Mode3D)
                    ? ViewportDimension::Mode2D
                    : ViewportDimension::Mode3D;
                static_cast<void>(setViewportDimension(state, nextDim));
            }
            if (aru::ui::menuItem(ui, "Reset Camera")) {
                if (state.viewportDimension == ViewportDimension::Mode3D) {
                    state.camera3D.reset();
                    appendConsoleLog(state, "[Scene] Camera3D reset");
                }
                else {
                    state.camera2D.position        = {0.0f, 0.0f};
                    state.camera2D.zoom            = 1.0f;
                    state.camera2D.rotation_radians = 0.0f;
                    appendConsoleLog(state, "[Scene] Camera2D reset");
                }
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Assets")) {
            if (aru::ui::menuItem(ui, "Reload Shaders")) {
                result.requestReloadShaders = true;
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Project")) {
            if (aru::ui::menuItem(ui, "Profile: Portable")) {
                static_cast<void>(setTargetProfile(state, TargetBuildProfile::Portable));
            }
            if (aru::ui::menuItem(ui, "Profile: Dedicated Vulkan")) {
                static_cast<void>(setTargetProfile(state, TargetBuildProfile::DedicatedVulkan));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Window")) {
            if (aru::ui::menuItem(ui, "Creator Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Creator));
            }
            if (aru::ui::menuItem(ui, "Builder Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Builder));
            }
            if (aru::ui::menuItem(ui, "Systems Mode")) {
                static_cast<void>(setLayerMode(state, EditorLayerMode::Systems));
            }
            aru::ui::endMenu(ui);
        }
        if (aru::ui::beginMenu(ui, "Help")) {
            if (aru::ui::menuItem(ui, "About Arunimesta")) {
                appendConsoleLog(state, "[Help] Arunimesta Engine — Editor Phase 7C");
            }
            aru::ui::endMenu(ui);
        }
        aru::ui::endMenuBar(ui);
    }

    void buildTopBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result) {
        const aru::ui::ThemeTokens theme = ui.theme();
        const bool showRefreshTop = (state.layoutConfig.refreshModePlacement == ControlPlacement::TopBar) ||
                                    (state.layoutConfig.refreshModePlacement == ControlPlacement::Both);
        const bool showThemeTop   = (state.layoutConfig.themePlacement == ControlPlacement::TopBar) ||
                                    (state.layoutConfig.themePlacement == ControlPlacement::Both);
        const bool showProfileTop = (state.layoutConfig.profilePlacement != ControlPlacement::SettingsPopover);

        aru::ui::beginPanel(ui, "TopBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(40.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 4.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });

        constexpr std::array<std::string_view, 3>  modeLabels{"Creator", "Builder", "Systems"};
        constexpr std::array<aru::ui::UiIconId, 3> modeIcons{
            aru::ui::UiIconId::Creator,
            aru::ui::UiIconId::Builder,
            aru::ui::UiIconId::Systems
        };
        uint32_t modeIndex = static_cast<uint32_t>(state.layerMode);
        if (aru::ui::segmentedControl(ui, "LayerModeSeg", modeLabels, modeIndex, modeIcons)) {
            static_cast<void>(setLayerMode(state, static_cast<EditorLayerMode>(modeIndex)));
        }
        aru::ui::separatorVertical(ui, 20.0f);

        if (showProfileTop) {
            constexpr std::array<std::string_view, 2>  profileLabels{"Portable", "Vulkan"};
            constexpr std::array<aru::ui::UiIconId, 2> profileIcons{
                aru::ui::UiIconId::Layers,
                aru::ui::UiIconId::Layers
            };
            uint32_t profileIndex = static_cast<uint32_t>(state.targetProfile);
            if (aru::ui::segmentedControl(ui, "ProfileSeg", profileLabels, profileIndex, profileIcons)) {
                static_cast<void>(setTargetProfile(state, static_cast<TargetBuildProfile>(profileIndex)));
            }
            if (state.targetProfile == TargetBuildProfile::DedicatedVulkan && !(showRefreshTop && showThemeTop)) {
                aru::ui::badge(ui, "API Vulkan", theme.accentSecondary, aru::ui::UiIconId::Layers);
            }
            aru::ui::separatorVertical(ui, 20.0f);
        }

        // Transform tool icon-segmented pill.
        aru::ui::beginPanel(ui, "ToolPill", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fit(),
            .height         = aru::ui::SizeSpec::fixed(28.0f),
            .padding        = aru::math::EdgeInsets::uniform(2.0f),
            .gap            = 2.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        constexpr std::array<std::string_view, 4>  toolNames{"Select", "Move", "Rotate", "Scale"};
        constexpr std::array<std::string_view, 4>  toolTips{"Select (Q)", "Move (W)", "Rotate (E)", "Scale (R)"};
        constexpr std::array<aru::ui::UiIconId, 4> toolIcons{
            aru::ui::UiIconId::Select,
            aru::ui::UiIconId::Move,
            aru::ui::UiIconId::Rotate,
            aru::ui::UiIconId::Scale
        };
        for (uint32_t i = 0u; i < static_cast<uint32_t>(toolNames.size()); ++i) {
            const bool toolActive = (state.activeTransformTool == i);
            if (aru::ui::button(ui, toolNames[i], aru::ui::ButtonDesc{
                    .selected = toolActive,
                    .tone     = toolActive ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                    .icon     = toolIcons[i],
                    .iconOnly = true,
                    .tooltip  = toolTips[i]
                }).clicked) {
                state.activeTransformTool = i;
            }
        }
        aru::ui::endPanel(ui);
        aru::ui::separatorVertical(ui, 20.0f);

        // Kept directly under "TopBar" scope so unit tests match makeWidgetId("Play Scene"/"Stop Game", "TopBar").
        if (!state.runtimeGameRunning) {
            if (aru::ui::button(ui, "Play Scene", aru::ui::ButtonDesc{
                    .selected = true,
                    .tone     = aru::ui::ButtonTone::Primary,
                    .icon     = aru::ui::UiIconId::Play,
                    .tooltip  = "Play Scene (F5)"
                }).clicked) {
                result.requestLaunchRuntime = true;
            }
        }
        else {
            if (aru::ui::button(ui, "Stop Game", aru::ui::ButtonDesc{
                    .selected = true,
                    .tone     = aru::ui::ButtonTone::Secondary,
                    .icon     = aru::ui::UiIconId::Stop,
                    .tooltip  = "Stop Game (F5)"
                }).clicked) {
                result.requestStopRuntime = true;
            }
        }
        aru::ui::separatorVertical(ui, 20.0f);

        // Preview playback pill.
        aru::ui::beginPanel(ui, "PreviewPill", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fit(),
            .height         = aru::ui::SizeSpec::fixed(28.0f),
            .padding        = aru::math::EdgeInsets::uniform(2.0f),
            .gap            = 2.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        const bool isPreviewing = (state.previewState == PreviewState::Previewing);
        const bool isPaused     = (state.previewState == PreviewState::Paused);
        if (aru::ui::button(ui, "Preview", aru::ui::ButtonDesc{
                .selected = isPreviewing,
                .tone     = isPreviewing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                .icon     = aru::ui::UiIconId::Play,
                .iconOnly = true,
                .tooltip  = "Preview (Space)"
            }).clicked) {
            static_cast<void>(startPreview(state));
        }
        if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{
                .selected = isPaused,
                .tone     = isPaused ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Ghost,
                .icon     = aru::ui::UiIconId::Pause,
                .iconOnly = true,
                .tooltip  = "Pause (Space)"
            }).clicked) {
            pausePreview(state);
        }
        if (aru::ui::button(ui, "Stop", aru::ui::ButtonDesc{
                .selected = false,
                .tone     = aru::ui::ButtonTone::Ghost,
                .icon     = aru::ui::UiIconId::Stop,
                .iconOnly = true,
                .tooltip  = "Stop Preview"
            }).clicked) {
            static_cast<void>(stopPreview(state));
        }
        aru::ui::endPanel(ui);

        // Undo / Redo pill.
        aru::ui::beginPanel(ui, "UndoRedoPill", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fit(),
            .height         = aru::ui::SizeSpec::fixed(28.0f),
            .padding        = aru::math::EdgeInsets::uniform(2.0f),
            .gap            = 2.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        if (aru::ui::button(ui, "Undo", aru::ui::ButtonDesc{
                .tone     = aru::ui::ButtonTone::Ghost,
                .icon     = aru::ui::UiIconId::Undo,
                .iconOnly = true,
                .tooltip  = "Undo (Ctrl+Z)"
            }).clicked) {
            static_cast<void>(state.commandHistory.undo());
        }
        if (aru::ui::button(ui, "Redo", aru::ui::ButtonDesc{
                .tone     = aru::ui::ButtonTone::Ghost,
                .icon     = aru::ui::UiIconId::Redo,
                .iconOnly = true,
                .tooltip  = "Redo (Ctrl+Y)"
            }).clicked) {
            static_cast<void>(state.commandHistory.redo());
        }
        aru::ui::endPanel(ui);

        aru::ui::spacer(ui);

        if (showRefreshTop) {
            constexpr std::array<std::string_view, 3> refreshLabels{"Auto", "60Hz", "Uncapped"};
            uint32_t refreshIndex = static_cast<uint32_t>(ui.refreshMode());
            if (aru::ui::segmentedControl(ui, "TopBarRefreshSeg", refreshLabels, refreshIndex)) {
                ui.setRefreshMode(static_cast<aru::ui::UiRefreshMode>(refreshIndex));
            }
        }
        if (showThemeTop) {
            if (aru::ui::button(ui, "Theme", aru::ui::ButtonDesc{
                    .selected = !state.darkTheme,
                    .tone     = !state.darkTheme ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default,
                    .icon     = aru::ui::UiIconId::Palette,
                    .tooltip  = "Toggle Theme"
                }).clicked) {
                static_cast<void>(setDarkTheme(state, !state.darkTheme));
            }
        }

        // Kept directly under "TopBar" scope so tests match makeWidgetId("Settings", "TopBar").
        const aru::ui::ButtonResult settingsRes = aru::ui::button(ui, "Settings", aru::ui::ButtonDesc{
            .selected = state.settingsPopoverOpen,
            .tone     = state.settingsPopoverOpen ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
            .icon     = aru::ui::UiIconId::Settings,
            .iconOnly = true,
            .tooltip  = "Editor Settings"
        });
        state.settingsButtonRect = settingsRes.rect;
        if (settingsRes.clicked) {
            state.settingsPopoverOpen = !state.settingsPopoverOpen;
        }

        aru::ui::endPanel(ui);
    }

    void buildEditorSettingsSection(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result) {
        static_cast<void>(result);
        const aru::ui::ThemeTokens theme = ui.theme();

        ui.pushId("EditorSettingsSection");

        aru::ui::labelStyled(ui, "Refresh Rate", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        constexpr std::array<std::string_view, 3> refreshLabels{"Auto", "60Hz", "Uncapped"};
        uint32_t refreshIndex = static_cast<uint32_t>(ui.refreshMode());
        if (aru::ui::segmentedControl(ui, "RefreshModeSeg", refreshLabels, refreshIndex)) {
            ui.setRefreshMode(static_cast<aru::ui::UiRefreshMode>(refreshIndex));
        }

        aru::ui::labelStyled(ui, "Theme", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        constexpr std::array<std::string_view, 2> themeLabels{"Dark", "Wireframe"};
        uint32_t themeIndex = state.darkTheme ? 0u : 1u;
        if (aru::ui::segmentedControl(ui, "ThemeModeSeg", themeLabels, themeIndex)) {
            static_cast<void>(setDarkTheme(state, themeIndex == 0u));
        }

        // Placed before layout toggles so the opened dropdown popup stays inside SettingsPopover bounds.
        aru::ui::labelStyled(ui, "Target Profile", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        constexpr std::array<std::string_view, 2> profileOptions{"Portable", "Vulkan"};
        uint32_t profileIndex = static_cast<uint32_t>(state.targetProfile);
        if (aru::ui::dropdown(ui, "ProfileDropdown", profileOptions, profileIndex, aru::ui::SizeSpec::fill())) {
            static_cast<void>(setTargetProfile(state, static_cast<TargetBuildProfile>(profileIndex)));
        }

        bool showRefreshTop = (state.layoutConfig.refreshModePlacement == ControlPlacement::TopBar) ||
                              (state.layoutConfig.refreshModePlacement == ControlPlacement::Both);
        if (aru::ui::toggle(ui, "Show Refresh in TopBar", showRefreshTop)) {
            state.layoutConfig.refreshModePlacement = showRefreshTop
                ? ControlPlacement::TopBar
                : ControlPlacement::SettingsPopover;
        }

        bool showThemeTop = (state.layoutConfig.themePlacement == ControlPlacement::TopBar) ||
                            (state.layoutConfig.themePlacement == ControlPlacement::Both);
        if (aru::ui::toggle(ui, "Show Theme in TopBar", showThemeTop)) {
            state.layoutConfig.themePlacement = showThemeTop
                ? ControlPlacement::TopBar
                : ControlPlacement::SettingsPopover;
        }

        ui.popId();
    }

    void buildSettingsPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result) {
        if (!state.settingsPopoverOpen) {
            return;
        }

        constexpr float popW = 284.0f;
        constexpr float popH = 280.0f;
        aru::math::Rect popRect{988.0f, 70.0f, popW, popH};
        if (!state.settingsButtonRect.empty()) {
            const float x = std::max(8.0f, state.settingsButtonRect.right() - popW);
            const float y = state.settingsButtonRect.bottom() + 4.0f;
            popRect       = {x, y, popW, popH};
        }

        const aru::ui::ThemeTokens theme = ui.theme();
        aru::ui::beginOverlayPanel(ui, "SettingsPopover", popRect, aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fixed(popW),
            .height         = aru::ui::SizeSpec::fixed(popH),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 4.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });

        aru::ui::beginPanel(ui, "SettingsPopoverHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = {},
            .gap            = 6.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });
        aru::ui::icon(ui, aru::ui::UiIconId::Settings, 14.0f, theme.accentPrimary);
        aru::ui::labelStyled(ui, "Editor Settings", aru::ui::UiFontStyle::Heading, theme.textPrimary);
        aru::ui::endPanel(ui);

        aru::ui::separatorHorizontal(ui);
        buildEditorSettingsSection(ui, state, result);
        aru::ui::endOverlayPanel(ui);

        if (aru::ui::shouldCloseOverlay(ui, popRect, state.settingsButtonRect)) {
            state.settingsPopoverOpen = false;
        }
    }

    void buildLeftPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state) {
        const aru::ui::ThemeTokens theme     = ui.theme();
        const float                leftRatio = aru::math::clamp(state.leftSplitRatio, 0.12f, 0.40f);

        aru::ui::beginPanel(ui, "LeftPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fraction(leftRatio),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });

        const bool isSystems = (state.layerMode == EditorLayerMode::Systems);
        aru::ui::beginPanel(ui, "LeftHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(22.0f),
            .padding        = {},
            .gap            = 6.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });
        aru::ui::icon(ui, isSystems ? aru::ui::UiIconId::Layers : aru::ui::UiIconId::Cube, 14.0f, theme.accentPrimary);
        if (isSystems) {
            aru::ui::labelStyled(ui, "Passes & Resources", aru::ui::UiFontStyle::Heading, theme.textPrimary);
        }
        else {
            aru::ui::labelStyled(
                ui,
                (state.layerMode == EditorLayerMode::Creator) ? "Objects / Scene" : "Hierarchy",
                aru::ui::UiFontStyle::Heading,
                theme.textPrimary
            );
        }
        aru::ui::endPanel(ui);

        if (isSystems) {
            static_cast<void>(aru::ui::searchBox(ui, "SceneSearch", "Search passes...", state.sceneSearchFilter));

            aru::ui::beginScrollRegion(ui, "LeftListScroll", aru::ui::ScrollRegionDesc{
                .width  = aru::ui::SizeSpec::fill(),
                .height = aru::ui::SizeSpec::fill(),
                .gap    = 4.0f
            });
            const auto passes = state.renderGraph.passes();
            for (uint32_t i = 0u; i < static_cast<uint32_t>(passes.size()); ++i) {
                const aru::renderer::RenderPassInfo& pass         = passes[i];
                const std::string                    displayLabel = std::format("{} [{}]", pass.name, pass.enabled ? "ON" : "OFF");
                if (!containsCaseInsensitive(displayLabel, state.sceneSearchFilter)) {
                    continue;
                }
                const std::string scopeId = std::format("PassRow{}", i);
                ui.pushId(scopeId);
                aru::ui::beginPanel(ui, "Row", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(32.0f),
                    .padding        = {},
                    .gap            = 4.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                const bool isSelected = (state.selectedPassIndex == i);
                if (aru::ui::button(ui, displayLabel, aru::ui::ButtonDesc{
                        .selected  = isSelected,
                        .tone      = isSelected ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                        .width     = aru::ui::SizeSpec::fill(),
                        .alignLeft = true,
                        .icon      = aru::ui::UiIconId::Layers
                    }).clicked) {
                    state.selectedPassIndex = i;
                }
                if (aru::ui::button(ui, "Vis", aru::ui::ButtonDesc{
                        .tone     = aru::ui::ButtonTone::Ghost,
                        .width    = aru::ui::SizeSpec::fixed(28.0f),
                        .icon     = pass.enabled ? aru::ui::UiIconId::Eye : aru::ui::UiIconId::EyeOff,
                        .iconOnly = true,
                        .tooltip  = pass.enabled ? "Disable Pass" : "Enable Pass"
                    }).clicked) {
                    static_cast<void>(setPassEnabled(state, pass.id, !pass.enabled));
                }
                aru::ui::endPanel(ui);
                ui.popId();
            }
            aru::ui::endScrollRegion(ui);

            aru::ui::labelStyled(ui, std::format("Selected idx: {}", state.selectedPassIndex), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        }
        else {
            aru::ui::beginPanel(ui, "EntityActions", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fixed(32.0f),
                .padding        = {},
                .gap            = 4.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            if (aru::ui::button(ui, "+Cube", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .alignLeft = true,
                    .tooltip   = "Add Cube"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Cube));
            }
            if (aru::ui::button(ui, "+Pyr", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .alignLeft = true,
                    .tooltip   = "Add Pyramid"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Pyramid));
            }
            if (aru::ui::button(ui, "+Sph", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .alignLeft = true,
                    .tooltip   = "Add Sphere"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Sphere));
            }
            if (aru::ui::button(ui, "Del", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .alignLeft = true,
                    .icon      = aru::ui::UiIconId::Trash,
                    .tooltip   = "Delete Selected"
                }).clicked) {
                if (state.scene.isAlive(state.selectedEntity)) {
                    static_cast<void>(deleteEntity(state, state.selectedEntity));
                }
            }
            aru::ui::endPanel(ui);

            static_cast<void>(aru::ui::searchBox(ui, "SceneSearch", "Search scene...", state.sceneSearchFilter));

            aru::ui::beginScrollRegion(ui, "LeftListScroll", aru::ui::ScrollRegionDesc{
                .width  = aru::ui::SizeSpec::fill(),
                .height = aru::ui::SizeSpec::fill(),
                .gap    = 4.0f
            });
            const std::vector<aru::engine::EntityId> entitiesSnapshot(state.scene.entities().begin(), state.scene.entities().end());
            for (const aru::engine::EntityId entity : entitiesSnapshot) {
                if (!state.scene.isAlive(entity)) {
                    continue;
                }
                const std::string_view entityName = entityDisplayName(state.scene, entity);
                if (!containsCaseInsensitive(entityName, state.sceneSearchFilter)) {
                    continue;
                }
                bool       hasRenderable = false;
                const bool visible       = isEntityVisible(state.scene, entity, hasRenderable);

                const std::string scopeId = std::format("EntRow{}", entity.index);
                ui.pushId(scopeId);
                aru::ui::beginPanel(ui, "Row", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(32.0f),
                    .padding        = {},
                    .gap            = 4.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                const bool isSelected = (state.selectedEntity == entity);
                if (aru::ui::button(ui, entityName, aru::ui::ButtonDesc{
                        .selected  = isSelected,
                        .tone      = isSelected ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                        .width     = aru::ui::SizeSpec::fill(),
                        .alignLeft = true,
                        .icon      = entityIcon(state.scene, entity)
                    }).clicked) {
                    state.selectedEntity = entity;
                }
                if (hasRenderable) {
                    if (aru::ui::button(ui, "Vis", aru::ui::ButtonDesc{
                            .tone     = aru::ui::ButtonTone::Ghost,
                            .width    = aru::ui::SizeSpec::fixed(28.0f),
                            .icon     = visible ? aru::ui::UiIconId::Eye : aru::ui::UiIconId::EyeOff,
                            .iconOnly = true,
                            .tooltip  = visible ? "Hide Entity" : "Show Entity"
                        }).clicked) {
                        static_cast<void>(setEntityVisible(state, entity, !visible));
                    }
                }
                aru::ui::endPanel(ui);
                ui.popId();
            }
            aru::ui::endScrollRegion(ui);

            aru::ui::labelStyled(ui, std::format("Entities: {}", state.scene.entityCount()), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        }

        aru::ui::endPanel(ui);
    }

    void buildViewportPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        EditorBuildResult&          result
    ) {
        const aru::ui::ThemeTokens theme = ui.theme();

        aru::ui::beginPanel(ui, "ViewportColumn", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = {},
            .gap            = 0.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });

        if (state.layoutConfig.showViewportHeader) {
            aru::ui::beginPanel(ui, "ViewportHeader", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fixed(30.0f),
                .padding        = aru::math::EdgeInsets::symmetric(8.0f, 1.0f),
                .gap            = 8.0f,
                .drawBackground = true,
                .drawBorder     = true,
                .elevated       = false
            });

            constexpr std::array<std::string_view, 2> dimLabels{"3D", "2D"};
            uint32_t dimIndex = static_cast<uint32_t>(state.viewportDimension);
            if (aru::ui::segmentedControl(ui, "ViewportDimSeg", dimLabels, dimIndex)) {
                static_cast<void>(setViewportDimension(state, static_cast<ViewportDimension>(dimIndex)));
            }

            aru::ui::Color    stateTint = theme.textSecondary;
            aru::ui::UiIconId stateIcon = aru::ui::UiIconId::None;
            if (state.previewState == PreviewState::Previewing) {
                stateTint = theme.statusOk;
                stateIcon = aru::ui::UiIconId::Play;
            }
            else if (state.previewState == PreviewState::Paused) {
                stateTint = theme.statusWarn;
                stateIcon = aru::ui::UiIconId::Pause;
            }
            aru::ui::badge(ui, std::format("[{}]", previewStateName(state.previewState)), stateTint, stateIcon);

            const std::string_view dirtySuffix = state.sceneDirty ? "*" : "";
            aru::ui::labelStyled(ui, std::format("{}{}", state.sceneName, dirtySuffix), aru::ui::UiFontStyle::Body, theme.textPrimary);

            if (state.viewportDimension == ViewportDimension::Mode3D) {
                aru::ui::labelStyled(
                    ui,
                    std::format(
                        "Perspective | Lit | {} | Grid [{}] | Gizmo [{}] | Dist: {:.1f}m",
                        state.wireframePipeline ? "Wire" : "Shaded",
                        state.gridEnabled ? "On" : "Off",
                        state.gizmoEnabled ? "On" : "Off",
                        state.camera3D.safeDistance()
                    ),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
            }
            else {
                aru::ui::labelStyled(
                    ui,
                    std::format(
                        "Ortho | Zoom: {:.2f}x | Sprites: {}",
                        state.camera2D.safeZoom(),
                        state.spriteCountTarget
                    ),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
            }
            aru::ui::endPanel(ui);
        }

        result.viewport = aru::ui::viewportSlot(ui, "MainViewport", viewportTextureId, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fill());
        aru::ui::endPanel(ui);
    }

    void buildInspectorPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state) {
        const aru::ui::ThemeTokens theme      = ui.theme();
        const float                rightRatio = aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f);
        const float                rightFrac  = aru::math::clamp(1.0f - rightRatio, 0.12f, 0.45f);

        aru::ui::beginPanel(ui, "RightPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fraction(rightFrac),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });

        aru::ui::beginPanel(ui, "InspectorHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(22.0f),
            .padding        = {},
            .gap            = 6.0f,
            .drawBackground = false,
            .drawBorder     = false,
            .elevated       = false
        });
        aru::ui::icon(ui, aru::ui::UiIconId::Settings, 14.0f, theme.accentPrimary);
        aru::ui::labelStyled(ui, "Properties", aru::ui::UiFontStyle::Heading, theme.textPrimary);
        aru::ui::endPanel(ui);

        constexpr std::array<std::string_view, 2> inspectorTabs{"Inspector", "Overrides"};
        static_cast<void>(aru::ui::tabBar(ui, "InspectorTabs", inspectorTabs, state.inspectorTabIndex));

        aru::ui::beginScrollRegion(ui, "InspectorScroll", aru::ui::ScrollRegionDesc{
            .width  = aru::ui::SizeSpec::fill(),
            .height = aru::ui::SizeSpec::fill(),
            .gap    = 6.0f
        });

        if (state.inspectorTabIndex == 0u) {
            if (state.scene.isAlive(state.selectedEntity)) {
                const std::string_view selName = entityDisplayName(state.scene, state.selectedEntity);
                const uint64_t         selUid  = state.scene.entityUid(state.selectedEntity);
                aru::ui::label(ui, std::format("Selected: {} (#{})", selName, selUid));

                bool       hasRenderable = false;
                const bool currentVis    = isEntityVisible(state.scene, state.selectedEntity, hasRenderable);
                if (hasRenderable) {
                    bool visibleToggle = currentVis;
                    if (aru::ui::toggle(ui, "Visible", visibleToggle)) {
                        static_cast<void>(setEntityVisible(state, state.selectedEntity, visibleToggle));
                    }
                }
            }
            else {
                aru::ui::label(ui, "Selected: <none>");
            }

            if (aru::ui::collapsingHeader(ui, "State & Playback", state.secPlaybackOpen)) {
                aru::ui::label(ui, std::format("State: {}", previewStateName(state.previewState)));
                bool previewToggle = (state.previewState == PreviewState::Previewing);
                if (aru::ui::toggle(ui, "Preview", previewToggle)) {
                    if (previewToggle) {
                        static_cast<void>(startPreview(state));
                    }
                    else {
                        pausePreview(state);
                    }
                }
            }

            if (state.scene.isAlive(state.selectedEntity)) {
                if (const aru::engine::TransformComponent* tr = state.scene.transforms().get(state.selectedEntity)) {
                    if (aru::ui::collapsingHeader(ui, "Transform", state.secTransformOpen)) {
                        const aru::engine::TransformComponent oldTransform = *tr;
                        aru::engine::TransformComponent       edited       = oldTransform;
                        bool                                  changed      = false;

                        if (aru::ui::sliderFloatRow(ui, "Pos X", edited.position.x, -10.0f, 10.0f, std::format("{:.2f}", edited.position.x))) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Pos Y", edited.position.y, -10.0f, 10.0f, std::format("{:.2f}", edited.position.y))) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Pos Z", edited.position.z, -10.0f, 10.0f, std::format("{:.2f}", edited.position.z))) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Rot Y", edited.rotation_euler.y, -3.14159f, 3.14159f, std::format("{:.2f}", edited.rotation_euler.y))) {
                            changed = true;
                        }
                        float uniformScale = std::clamp((edited.scale.x + edited.scale.y + edited.scale.z) / 3.0f, 0.1f, 4.0f);
                        if (aru::ui::sliderFloatRow(ui, "Scale", uniformScale, 0.1f, 4.0f, std::format("{:.2f}x", uniformScale))) {
                            edited.scale = {uniformScale, uniformScale, uniformScale};
                            changed      = true;
                        }
                        if (changed) {
                            static_cast<void>(setEntityTransform(state, state.selectedEntity, oldTransform, edited));
                        }
                    }
                }

                if (const aru::engine::MeshRendererComponent* mesh = state.scene.meshRenderers().get(state.selectedEntity)) {
                    aru::ui::label(ui, std::format("Mesh: {}", aru::engine::primitiveMeshKindName(mesh->mesh_kind)));
                    if (aru::ui::collapsingHeader(ui, "Material", state.secMaterialOpen)) {
                        ui.pushId("MaterialSection");
                        const aru::math::Vec4 oldColor    = mesh->color;
                        const aru::math::Vec4 oldRimColor = mesh->rim_color;
                        const float           oldRimPower = mesh->rim_power;

                        struct MaterialSwatch {
                            std::string_view name{};
                            aru::math::Vec4  color{};
                        };
                        constexpr std::array<MaterialSwatch, 6> swatches{
                            MaterialSwatch{.name = "White", .color = {0.92f, 0.94f, 0.98f, 1.0f}},
                            MaterialSwatch{.name = "Cyan", .color = {0.16f, 0.78f, 0.94f, 1.0f}},
                            MaterialSwatch{.name = "Gold", .color = {0.96f, 0.74f, 0.22f, 1.0f}},
                            MaterialSwatch{.name = "Coral", .color = {0.92f, 0.38f, 0.28f, 1.0f}},
                            MaterialSwatch{.name = "Green", .color = {0.24f, 0.80f, 0.48f, 1.0f}},
                            MaterialSwatch{.name = "Slate", .color = {0.36f, 0.42f, 0.52f, 1.0f}}
                        };

                        for (size_t row = 0u; row < 2u; ++row) {
                            const std::string rowId = std::format("MatRow{}", row);
                            aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                                .direction      = aru::ui::LayoutDirection::Row,
                                .width          = aru::ui::SizeSpec::fill(),
                                .height         = aru::ui::SizeSpec::fixed(32.0f),
                                .padding        = {},
                                .gap            = 4.0f,
                                .drawBackground = false,
                                .drawBorder     = false,
                                .elevated       = false
                            });
                            for (size_t col = 0u; col < 3u; ++col) {
                                const MaterialSwatch& swatch   = swatches[row * 3u + col];
                                const bool            isActive = (std::abs(oldColor.x - swatch.color.x) < 0.03f &&
                                                                  std::abs(oldColor.y - swatch.color.y) < 0.03f &&
                                                                  std::abs(oldColor.z - swatch.color.z) < 0.03f);
                                if (aru::ui::button(ui, swatch.name, aru::ui::ButtonDesc{
                                        .selected = isActive,
                                        .tone     = isActive ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                                        .width    = aru::ui::SizeSpec::fill()
                                    }).clicked) {
                                    static_cast<void>(setEntityMaterial(
                                        state,
                                        state.selectedEntity,
                                        oldColor,
                                        oldRimColor,
                                        oldRimPower,
                                        swatch.color,
                                        oldRimColor,
                                        oldRimPower
                                    ));
                                }
                            }
                            aru::ui::endPanel(ui);
                        }

                        float editedRimPower = std::clamp(oldRimPower, 0.5f, 8.0f);
                        if (aru::ui::sliderFloatRow(ui, "Rim Power", editedRimPower, 0.5f, 8.0f, std::format("{:.2f}", editedRimPower))) {
                            static_cast<void>(setEntityMaterial(
                                state,
                                state.selectedEntity,
                                oldColor,
                                oldRimColor,
                                oldRimPower,
                                oldColor,
                                oldRimColor,
                                editedRimPower
                            ));
                        }
                        ui.popId();
                    }
                }
                if (aru::engine::LightComponent* light = state.scene.lights().get(state.selectedEntity)) {
                    if (aru::ui::sliderFloatRow(ui, "Intensity", light->intensity, 0.0f, 4.0f, std::format("{:.2f}", light->intensity))) {
                        markSceneDirtyIfEditing(state);
                    }
                }
            }

            if (const aru::engine::BehaviorNode* bnode = state.scene.behaviorGraph().findNode(state.selectedBehaviorNodeId)) {
                if (aru::ui::collapsingHeader(ui, "Behavior Node", state.secBehaviorOpen)) {
                    ui.pushId("BehaviorNodeSection");
                    const aru::engine::BehaviorNode oldNode = *bnode;
                    aru::engine::BehaviorNode       edited  = oldNode;
                    bool                            changed = false;

                    aru::ui::label(ui, std::format("Node #{}: {}", oldNode.id, aru::engine::behaviorNodeKindName(oldNode.kind)));
                    if (aru::ui::toggle(ui, "Enabled", edited.enabled)) {
                        changed = true;
                    }

                    if (oldNode.kind == aru::engine::BehaviorNodeKind::OnKeyHeld ||
                        oldNode.kind == aru::engine::BehaviorNodeKind::OnKeyPressed) {
                        const bool        isHold    = (oldNode.kind == aru::engine::BehaviorNodeKind::OnKeyHeld);
                        const std::string modeLabel = isHold ? std::string{"Mode: Hold"} : std::string{"Mode: Press"};
                        if (aru::ui::button(ui, modeLabel).clicked) {
                            edited.kind = isHold ? aru::engine::BehaviorNodeKind::OnKeyPressed : aru::engine::BehaviorNodeKind::OnKeyHeld;
                            changed     = true;
                        }
                        const std::string keyLabel = std::format("Key: {}", aru::engine::behaviorKeyName(oldNode.key));
                        if (aru::ui::button(ui, keyLabel).clicked) {
                            edited.key = nextCycledBehaviorKey(oldNode.key);
                            changed    = true;
                        }
                    }

                    if (!aru::engine::isBehaviorTrigger(oldNode.kind)) {
                        const aru::engine::EntityId target     = state.scene.findEntityByUid(oldNode.target_entity_uid);
                        const std::string_view      targetName = target.isValid() ? entityDisplayName(state.scene, target) : std::string_view{"<none>"};
                        aru::ui::label(ui, std::format("Target: {}", targetName));
                        if (aru::ui::button(ui, "Bind Selected").clicked) {
                            if (state.scene.isAlive(state.selectedEntity)) {
                                edited.target_entity_uid = state.scene.entityUid(state.selectedEntity);
                                changed                = true;
                            }
                        }
                        if (aru::ui::sliderFloatRow(ui, "Param A", edited.scalar_a, -4.0f, 4.0f, std::format("{:.2f}", edited.scalar_a))) {
                            changed = true;
                        }
                    }

                    if (changed) {
                        static_cast<void>(updateBehaviorNode(state, oldNode, edited));
                    }
                    ui.popId();
                }
            }

            if (state.viewportDimension == ViewportDimension::Mode3D) {
                aru::ui::labelStyled(ui, std::format("Camera3D Dist: {:.1f}m", state.camera3D.safeDistance()), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                bool gizmoToggle = state.gizmoEnabled;
                if (aru::ui::toggle(ui, "Gizmo", gizmoToggle)) {
                    static_cast<void>(setPassEnabled(state, state.gizmo3dPassId, gizmoToggle));
                }
                bool gridToggle = state.gridEnabled;
                if (aru::ui::toggle(ui, "Grid", gridToggle)) {
                    static_cast<void>(setPassEnabled(state, state.grid3dPassId, gridToggle));
                }
            }
            else {
                float spriteCountF = static_cast<float>(state.spriteCountTarget);
                if (aru::ui::sliderFloatRow(ui, "Sprites", spriteCountF, 1.0f, 1024.0f, std::format("{}", state.spriteCountTarget))) {
                    state.spriteCountTarget = static_cast<uint32_t>(std::clamp(std::lround(spriteCountF), 1l, 1024l));
                }
                aru::ui::labelStyled(ui, std::format("Camera2D Zoom: {:.2f}x", state.camera2D.safeZoom()), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
            }

            if (state.layerMode == EditorLayerMode::Systems) {
                if (aru::ui::collapsingHeader(ui, "Graphics Pass", state.secGraphicsOpen)) {
                    const auto passes = state.renderGraph.passes();
                    if (!passes.empty()) {
                        const size_t                         safeIdx = (state.selectedPassIndex < passes.size()) ? static_cast<size_t>(state.selectedPassIndex) : 0u;
                        const aru::renderer::RenderPassInfo& pass    = passes[safeIdx];
                        aru::ui::label(ui, std::format("Pass: {}", pass.name));
                        aru::ui::label(ui, std::format("Kind: {}", aru::renderer::renderPassKindName(pass.kind)));
                        aru::ui::labelStyled(ui, std::format("Draws: {}  Prims: {}", pass.draw_calls, pass.primitives), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                        bool passEnabledToggle = pass.enabled;
                        if (aru::ui::toggle(ui, "Pass Enabled", passEnabledToggle)) {
                            static_cast<void>(setPassEnabled(state, pass.id, passEnabledToggle));
                        }
                    }

                    bool wireframeToggle = state.wireframePipeline;
                    if (aru::ui::toggle(ui, "Wireframe", wireframeToggle)) {
                        static_cast<void>(setWireframe(state, wireframeToggle));
                    }
                    if (state.targetProfile == TargetBuildProfile::Portable) {
                        aru::ui::badge(ui, "[Vulkan-only] Line fill", theme.badgeVulkanOnly, aru::ui::UiIconId::Layers);
                    }
                    else {
                        aru::ui::badge(ui, "[Vulkan Active]", theme.statusOk, aru::ui::UiIconId::Check);
                    }
                }
            }

            aru::ui::labelStyled(
                ui,
                std::format("Undo: {}  Redo: {}", state.commandHistory.undoCount(), state.commandHistory.redoCount()),
                aru::ui::UiFontStyle::MonoSmall,
                theme.textSecondary
            );
        }
        else {
            uint32_t hiddenCount = 0u;
            for (const aru::engine::EntityId entity : state.scene.entities()) {
                bool       hasRenderable = false;
                const bool visible       = isEntityVisible(state.scene, entity, hasRenderable);
                if (hasRenderable && !visible) {
                    ++hiddenCount;
                }
            }
            aru::ui::label(ui, std::format("Active Profile: {}", targetBuildProfileName(state.targetProfile)));
            aru::ui::label(ui, std::format("Viewport Mode: {}", viewportDimensionName(state.viewportDimension)));
            aru::ui::label(ui, std::format("Wireframe Override: {}", state.wireframePipeline ? "On" : "Off"));
            aru::ui::labelStyled(ui, std::format("Scene: {}", state.activeScenePath), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
            aru::ui::label(ui, std::format("Hidden Entities: {}", hiddenCount));
            aru::ui::label(ui, std::format("Viewport Grid: {}", state.gridEnabled ? "On" : "Off"));
            aru::ui::label(ui, std::format("Viewport Gizmo: {}", state.gizmoEnabled ? "On" : "Off"));

            aru::ui::separatorHorizontal(ui);
            aru::ui::labelStyled(ui, "Editor Mode", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
            constexpr std::array<std::string_view, 3> modeOptions{"Creator", "Builder", "Systems"};
            uint32_t modeIndex = static_cast<uint32_t>(state.layerMode);
            if (aru::ui::dropdown(ui, "InspectorModeDropdown", modeOptions, modeIndex, aru::ui::SizeSpec::fill())) {
                static_cast<void>(setLayerMode(state, static_cast<EditorLayerMode>(modeIndex)));
            }

            EditorBuildResult unusedResult{};
            buildEditorSettingsSection(ui, state, unusedResult);
        }

        aru::ui::endScrollRegion(ui);
        aru::ui::endPanel(ui);
    }

    void buildBottomDockPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        const EditorFrameStats&     stats,
        uint64_t                    customSpriteTextureId,
        EditorBuildResult&          result
    ) {
        const aru::ui::ThemeTokens theme = ui.theme();

        aru::ui::beginPanel(ui, "BottomDock", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fill(),
            .padding        = aru::math::EdgeInsets::uniform(4.0f),
            .gap            = 4.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });

        if (state.layerMode == EditorLayerMode::Creator) {
            constexpr std::array<std::string_view, 3> creatorTabs{"Visual Behavior", "Assets", "Sprite Micro-Editor"};
            static_cast<void>(aru::ui::tabBar(ui, "CreatorTabs", creatorTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                buildBehaviorGraphCanvas(ui, state);
            }
            else if (state.bottomTabIndex == 1u) {
                buildAssetList(ui);
            }
            else {
                SpritePixelCanvas& canvas = state.spriteCanvas;

                aru::ui::beginPanel(ui, "SpriteActions", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(34.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 1.0f),
                    .gap            = 4.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                constexpr std::array<uint32_t, 3>         sizeOptions{8u, 16u, 32u};
                constexpr std::array<std::string_view, 3> sizeLabels{"8x8", "16x16", "32x32"};
                for (size_t i = 0u; i < sizeOptions.size(); ++i) {
                    const bool isSize = (canvas.width == sizeOptions[i] && canvas.height == sizeOptions[i]);
                    if (aru::ui::button(ui, sizeLabels[i], aru::ui::ButtonDesc{
                            .selected = isSize,
                            .tone     = isSize ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default
                        }).clicked && !isSize) {
                        const uint32_t              oldW      = canvas.width;
                        const uint32_t              oldH      = canvas.height;
                        const std::vector<uint32_t> oldPixels = canvas.pixels;
                        canvas.resize(sizeOptions[i]);
                        static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                    }
                }
                aru::ui::separatorVertical(ui, 20.0f);
                if (aru::ui::button(ui, "Brush", aru::ui::ButtonDesc{
                        .selected = !canvas.eraserMode,
                        .tone     = !canvas.eraserMode ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default
                    }).clicked) {
                    canvas.eraserMode = false;
                }
                if (aru::ui::button(ui, "Erase", aru::ui::ButtonDesc{
                        .selected = canvas.eraserMode,
                        .tone     = canvas.eraserMode ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default
                    }).clicked) {
                    canvas.eraserMode = true;
                }
                if (aru::ui::button(ui, "MirrorX", aru::ui::ButtonDesc{
                        .selected = canvas.mirrorX,
                        .tone     = canvas.mirrorX ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default
                    }).clicked) {
                    canvas.mirrorX = !canvas.mirrorX;
                }
                if (aru::ui::button(ui, "Fill").clicked) {
                    const uint32_t              oldW      = canvas.width;
                    const uint32_t              oldH      = canvas.height;
                    const std::vector<uint32_t> oldPixels = canvas.pixels;
                    canvas.fill(canvas.activeColorRgba());
                    static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                }
                if (aru::ui::button(ui, "Clear").clicked) {
                    const uint32_t              oldW      = canvas.width;
                    const uint32_t              oldH      = canvas.height;
                    const std::vector<uint32_t> oldPixels = canvas.pixels;
                    canvas.clearTransparent();
                    static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                }
                aru::ui::separatorVertical(ui, 20.0f);
                if (aru::ui::button(ui, "Use 2D", aru::ui::ButtonDesc{
                        .selected = canvas.useInViewport,
                        .tone     = canvas.useInViewport ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default
                    }).clicked) {
                    canvas.useInViewport = !canvas.useInViewport;
                }
                if (aru::ui::button(ui, "Export PNG", aru::ui::ButtonDesc{
                        .selected = false,
                        .tone     = aru::ui::ButtonTone::Secondary
                    }).clicked) {
                    result.requestExportSpritePng = true;
                }
                aru::ui::endPanel(ui);

                aru::ui::beginPanel(ui, "SpriteBody", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fill(),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap            = 8.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                const aru::ui::PixelCanvasResult canvasRes = aru::ui::pixelCanvas(
                    ui,
                    "SpritePixelCanvas",
                    customSpriteTextureId,
                    canvas.width,
                    canvas.height,
                    aru::ui::SizeSpec::fixed(128.0f),
                    aru::ui::SizeSpec::fixed(128.0f)
                );
                if (canvasRes.pressed) {
                    state.spriteStrokeStartW      = canvas.width;
                    state.spriteStrokeStartH      = canvas.height;
                    state.spriteStrokeStartPixels = canvas.pixels;
                    state.spriteStrokeActive      = true;
                }
                if ((canvasRes.pressed || canvasRes.held) && canvasRes.pixelValid) {
                    if (!state.spriteStrokeActive) {
                        state.spriteStrokeStartW      = canvas.width;
                        state.spriteStrokeStartH      = canvas.height;
                        state.spriteStrokeStartPixels = canvas.pixels;
                        state.spriteStrokeActive      = true;
                    }
                    static_cast<void>(canvas.setPixel(canvasRes.pixelX, canvasRes.pixelY, canvas.activeColorRgba()));
                }
                if (canvasRes.released || (!canvasRes.held && state.spriteStrokeActive)) {
                    if (state.spriteStrokeActive) {
                        static_cast<void>(commitSpriteStroke(
                            state,
                            state.spriteStrokeStartW,
                            state.spriteStrokeStartH,
                            state.spriteStrokeStartPixels
                        ));
                        state.spriteStrokeActive = false;
                        state.spriteStrokeStartPixels.clear();
                    }
                }

                aru::ui::beginPanel(ui, "SpritePaletteColumn", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Column,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fill(),
                    .padding        = {},
                    .gap            = 4.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                aru::ui::labelStyled(
                    ui,
                    std::format(
                        "{}x{} | Tool: {} | {} | Export: {}",
                        canvas.width,
                        canvas.height,
                        canvas.eraserMode ? "Erase" : SpritePixelCanvas::paletteName(canvas.selectedColorIndex),
                        canvas.mirrorX ? "MirrorX" : "Single",
                        state.spriteExportPath
                    ),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
                for (size_t row = 0u; row < 2u; ++row) {
                    const std::string rowId = std::format("SpritePalRow{}", row);
                    aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                        .direction      = aru::ui::LayoutDirection::Row,
                        .width          = aru::ui::SizeSpec::fill(),
                        .height         = aru::ui::SizeSpec::fixed(32.0f),
                        .padding        = {},
                        .gap            = 4.0f,
                        .drawBackground = false,
                        .drawBorder     = false,
                        .elevated       = false
                    });
                    for (size_t col = 0u; col < 6u; ++col) {
                        const size_t idx      = row * 6u + col;
                        const bool   isPicked = !canvas.eraserMode && (canvas.selectedColorIndex == static_cast<uint32_t>(idx));
                        if (aru::ui::button(ui, SpritePixelCanvas::paletteName(idx), aru::ui::ButtonDesc{
                                .selected = isPicked,
                                .tone     = isPicked ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                                .width    = aru::ui::SizeSpec::fixed(52.0f)
                            }).clicked) {
                            canvas.selectedColorIndex = static_cast<uint32_t>(idx);
                            canvas.eraserMode         = false;
                        }
                    }
                    aru::ui::endPanel(ui);
                }
                aru::ui::endPanel(ui);
                aru::ui::endPanel(ui);
            }
        }
        else if (state.layerMode == EditorLayerMode::Builder) {
            constexpr std::array<std::string_view, 3> builderTabs{"Console / Logs", "Shaders", "Assets"};
            static_cast<void>(aru::ui::tabBar(ui, "BuilderTabs", builderTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                aru::ui::beginScrollRegion(ui, "ConsoleScroll", aru::ui::ScrollRegionDesc{
                    .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap     = 2.0f
                });
                constexpr size_t maxVisibleLogs = 32u;
                const size_t     startIdx       = (state.consoleLogs.size() > maxVisibleLogs) ? (state.consoleLogs.size() - maxVisibleLogs) : 0u;
                for (size_t i = startIdx; i < state.consoleLogs.size(); ++i) {
                    const std::string_view line = state.consoleLogs[i];
                    aru::ui::labelStyled(ui, line, aru::ui::UiFontStyle::MonoSmall, consoleLineColor(line, theme));
                }
                aru::ui::endScrollRegion(ui);
            }
            else if (state.bottomTabIndex == 1u) {
                aru::ui::beginPanel(ui, "ShaderActions", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(34.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 1.0f),
                    .gap            = 6.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                if (aru::ui::button(ui, "Reload Shaders", aru::ui::ButtonDesc{
                        .selected = true,
                        .tone     = aru::ui::ButtonTone::Primary,
                        .icon     = aru::ui::UiIconId::Refresh
                    }).clicked) {
                    result.requestReloadShaders = true;
                }
                static_cast<void>(aru::ui::toggle(ui, "Auto-Watch", state.autoWatchShaders));
                aru::ui::endPanel(ui);

                aru::ui::beginScrollRegion(ui, "ShaderScroll", aru::ui::ScrollRegionDesc{
                    .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap     = 3.0f
                });
                for (const ShaderHotReloadEntry& entry : state.shaderStatuses) {
                    if (entry.ok) {
                        aru::ui::labelStyled(
                            ui,
                            std::format("[OK] {} | {} | reloads: {}", entry.name, entry.status, entry.reloadCount),
                            aru::ui::UiFontStyle::MonoSmall,
                            theme.statusOk
                        );
                    }
                    else {
                        aru::ui::labelStyled(
                            ui,
                            std::format("[ERR] {} | reloads: {} | {}", entry.name, entry.reloadCount, entry.lastDiagnostic),
                            aru::ui::UiFontStyle::MonoSmall,
                            theme.statusError
                        );
                    }
                }
                aru::ui::endScrollRegion(ui);
            }
            else {
                buildAssetList(ui);
            }
        }
        else {
            constexpr std::array<std::string_view, 2> systemsTabs{"Render Graph", "Memory Budget"};
            static_cast<void>(aru::ui::tabBar(ui, "SystemsTabs", systemsTabs, state.bottomTabIndex));
            if (state.bottomTabIndex == 0u) {
                buildRenderGraphChain(ui, state);
            }
            else {
                const double vramMb = static_cast<double>(stats.vramAllocatedBytes) / (1024.0 * 1024.0);
                aru::ui::labelStyled(ui, std::format("Allocations: {}", stats.allocationCount), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                aru::ui::labelStyled(ui, std::format("VRAM: {:.2f} MB ({} B)", vramMb, stats.vramAllocatedBytes), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                aru::ui::labelStyled(
                    ui,
                    std::format("Validation Errors: {}  Warnings: {}", stats.validationErrors, stats.validationWarnings),
                    aru::ui::UiFontStyle::MonoSmall,
                    (stats.validationErrors > 0u) ? theme.statusError : theme.statusOk
                );
                aru::ui::labelStyled(
                    ui,
                    std::format("Draw Commands: {}  Layout Nodes: {}", stats.drawCommands, stats.layoutNodes),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
            }
        }

        aru::ui::endPanel(ui);
    }

    void buildStatusBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats) {
        if (!state.layoutConfig.showStatusBar) {
            return;
        }

        const aru::ui::ThemeTokens theme = ui.theme();
        const bool                 hasErr = (stats.validationErrors > 0u);

        aru::ui::beginPanel(ui, "StatusBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 3.0f),
            .gap            = 14.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });
        aru::ui::icon(
            ui,
            hasErr ? aru::ui::UiIconId::Stop : aru::ui::UiIconId::Check,
            12.0f,
            hasErr ? theme.statusError : theme.statusOk
        );
        aru::ui::labelStyled(ui, std::format("Mode: {}", editorLayerModeName(state.layerMode)), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
        aru::ui::labelStyled(ui, std::format("Profile: {}", targetBuildProfileName(state.targetProfile)), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::labelStyled(ui, std::format("Hint: {}", refreshHintName(stats.lastHint)), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::labelStyled(ui, std::format("FPS: {:.1f}", stats.fps), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
        aru::ui::labelStyled(ui, std::format("GPU Draws: {}", stats.gpuDrawCalls), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::labelStyled(ui, std::format("UI Prims: {}", stats.drawCommands), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::labelStyled(
            ui,
            std::format("ValErr: {}", stats.validationErrors),
            aru::ui::UiFontStyle::MonoSmall,
            hasErr ? theme.statusError : theme.statusOk
        );
        aru::ui::endPanel(ui);
    }
}
