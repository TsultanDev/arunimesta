module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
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

namespace aru::editor {
    namespace {
        inline constexpr size_t maxConsoleLogs = 64u;

        template <typename T>
        struct ValueTransition {
            T oldValue{};
            T newValue{};
        };

        struct PassEnabledTransition {
            aru::renderer::RenderPassId passId{aru::renderer::invalid_render_pass_id};
            bool                        oldEnabled{true};
            bool                        newEnabled{true};
        };

        struct RecordIndexPayload {
            uint32_t recordIndex{0u};
        };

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

        bool applyVisibilityToEntity(aru::engine::Scene& scene, aru::engine::EntityId entity, bool visible) noexcept {
            bool updated = false;
            if (aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity)) {
                mesh->visible = visible;
                updated       = true;
            }
            if (aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(entity)) {
                sprite->visible = visible;
                updated         = true;
            }
            return updated;
        }

        [[nodiscard]] bool transformsEqual(
            const aru::engine::TransformComponent& a,
            const aru::engine::TransformComponent& b
        ) noexcept {
            return a.position == b.position &&
                a.rotation_euler == b.rotation_euler &&
                a.scale == b.scale &&
                a.parent == b.parent;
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

        [[nodiscard]] bool vec4Equal(const aru::math::Vec4& a, const aru::math::Vec4& b) noexcept {
            return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
        }

        [[nodiscard]] std::string sanitizeDiagnosticSnippet(std::string_view diagnostic) {
            constexpr size_t maxSnippetLen = 120u;
            std::string      out{};
            out.reserve(std::min(diagnostic.size(), maxSnippetLen + 3u));
            bool prevSpace = false;
            for (const char ch : diagnostic) {
                const bool isWs = (ch == '\r' || ch == '\n' || ch == '\t' || ch == ' ');
                if (isWs) {
                    if (!out.empty() && !prevSpace) {
                        out.push_back(' ');
                        prevSpace = true;
                    }
                }
                else {
                    out.push_back(ch);
                    prevSpace = false;
                }
                if (out.size() >= maxSnippetLen) {
                    break;
                }
            }
            while (!out.empty() && out.back() == ' ') {
                out.pop_back();
            }
            if (diagnostic.size() > maxSnippetLen && out.size() >= maxSnippetLen) {
                out += "...";
            }
            return out;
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

        [[nodiscard]] uint32_t allocateStableBehaviorNodeId(const EditorWorkspaceState& state) noexcept {
            uint32_t maxId = 0u;
            for (const aru::engine::BehaviorNode& node : state.scene.behaviorGraph().nodes()) {
                maxId = std::max(maxId, node.id);
            }
            for (const BehaviorNodeSnapshotRecord& rec : state.behaviorNodeUndoRecords) {
                maxId = std::max(maxId, rec.node.id);
            }
            return (maxId < 0xFFFFFFFFu) ? (maxId + 1u) : 1u;
        }

        [[nodiscard]] bool behaviorNodesEqual(
            const aru::engine::BehaviorNode& a,
            const aru::engine::BehaviorNode& b
        ) noexcept {
            return a.id == b.id &&
                a.kind == b.kind &&
                a.target_entity_uid == b.target_entity_uid &&
                a.key == b.key &&
                a.vec_param == b.vec_param &&
                a.color_param == b.color_param &&
                a.scalar_a == b.scalar_a &&
                a.scalar_b == b.scalar_b &&
                a.editor_position == b.editor_position &&
                a.enabled == b.enabled;
        }

        [[nodiscard]] bool behaviorGraphHasEdge(
            const aru::engine::BehaviorGraph& graph,
            uint32_t                          fromNodeId,
            uint32_t                          toNodeId
        ) noexcept {
            const aru::engine::BehaviorEdge target{.from_node_id = fromNodeId, .to_node_id = toNodeId};
            for (const aru::engine::BehaviorEdge& edge : graph.edges()) {
                if (edge == target) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool wouldBehaviorEdgeCreateCycle(
            const aru::engine::BehaviorGraph& graph,
            uint32_t                          fromNodeId,
            uint32_t                          toNodeId
        ) {
            std::vector<uint32_t> queue{};
            std::vector<uint32_t> visited{};
            queue.push_back(toNodeId);
            visited.push_back(toNodeId);
            const auto edges = graph.edges();

            for (size_t head = 0u; head < queue.size(); ++head) {
                const uint32_t current = queue[head];
                for (const aru::engine::BehaviorEdge& edge : edges) {
                    if (edge.from_node_id != current) {
                        continue;
                    }
                    if (edge.to_node_id == fromNodeId) {
                        return true;
                    }
                    if (std::find(visited.begin(), visited.end(), edge.to_node_id) == visited.end()) {
                        visited.push_back(edge.to_node_id);
                        queue.push_back(edge.to_node_id);
                    }
                }
            }
            return false;
        }

        void resetGizmoDragState(EditorWorkspaceState& state) noexcept {
            state.hoveredGizmoAxis        = 0u;
            state.draggingGizmoAxis       = 0u;
            state.gizmoDragStartParam     = 0.0f;
            state.gizmoDragStartTransform = {};
        }

        [[nodiscard]] uint64_t allocateStableUndoUid(const EditorWorkspaceState& state) noexcept {
            uint64_t maxUid = 0u;
            for (const aru::engine::EntityId entity : state.scene.entities()) {
                maxUid = std::max(maxUid, state.scene.entityUid(entity));
            }
            for (const EntitySnapshotRecord& record : state.entityUndoRecords) {
                maxUid = std::max(maxUid, record.uid);
            }
            return maxUid + 1u;
        }

        [[nodiscard]] std::string makeUniqueEntityName(
            const aru::engine::Scene&      scene,
            aru::engine::PrimitiveMeshKind kind
        ) {
            const std::string_view base = aru::engine::primitiveMeshKindName(kind);
            for (uint32_t i = 1u; i < 10000u; ++i) {
                std::string candidate = std::format("{} {}", base, i);
                if (!scene.findEntityByName(candidate).isValid()) {
                    return candidate;
                }
            }
            return std::string{base};
        }

        [[nodiscard]] EntitySnapshotRecord captureEntitySnapshot(
            const aru::engine::Scene& scene,
            aru::engine::EntityId     entity
        ) {
            EntitySnapshotRecord snap{};
            snap.uid  = scene.entityUid(entity);
            snap.name = std::string{entityDisplayName(scene, entity)};
            if (const aru::engine::TransformComponent* tr = scene.transforms().get(entity)) {
                snap.transform = *tr;
                if (tr->parent.isValid() && scene.isAlive(tr->parent)) {
                    snap.parentUid = scene.entityUid(tr->parent);
                }
            }
            if (const aru::engine::MeshRendererComponent* mesh = scene.meshRenderers().get(entity)) {
                snap.hasMesh = true;
                snap.mesh    = *mesh;
            }
            if (const aru::engine::SpriteRendererComponent* sprite = scene.spriteRenderers().get(entity)) {
                snap.hasSprite = true;
                snap.sprite    = *sprite;
            }
            if (const aru::engine::CameraComponent* camera = scene.cameras().get(entity)) {
                snap.hasCamera = true;
                snap.camera    = *camera;
            }
            if (const aru::engine::LightComponent* light = scene.lights().get(entity)) {
                snap.hasLight = true;
                snap.light    = *light;
            }
            return snap;
        }

        [[nodiscard]] aru::engine::EntityId restoreEntitySnapshot(
            aru::engine::Scene&         scene,
            const EntitySnapshotRecord& snap
        ) {
            const aru::engine::EntityId restored = scene.createEntityWithUid(snap.uid, snap.name);
            if (!restored.isValid()) {
                return {};
            }
            if (aru::engine::TransformComponent* tr = scene.transforms().get(restored)) {
                *tr        = snap.transform;
                tr->parent = (snap.parentUid != 0u) ? scene.findEntityByUid(snap.parentUid) : aru::engine::EntityId{};
            }
            if (snap.hasMesh) {
                scene.addMeshRenderer(restored, snap.mesh);
            }
            if (snap.hasSprite) {
                scene.addSpriteRenderer(restored, snap.sprite);
            }
            if (snap.hasCamera) {
                scene.addCamera(restored, snap.camera);
            }
            if (snap.hasLight) {
                scene.addLight(restored, snap.light);
            }
            return restored;
        }

        void appendConsoleLog(EditorWorkspaceState& state, std::string line) {
            if (state.consoleLogs.size() >= maxConsoleLogs) {
                state.consoleLogs.erase(state.consoleLogs.begin());
            }
            state.consoleLogs.push_back(std::move(line));
        }

        template <typename T>
        [[nodiscard]] aru::base::Result<EditorWorkspaceState*> validateState(void* userState) {
            if (userState == nullptr) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::InvalidState,
                    "Editor command handler userState is null."
                );
            }
            return static_cast<EditorWorkspaceState*>(userState);
        }

        [[nodiscard]] aru::base::Result<void> applyLayerMode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<EditorLayerMode>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<EditorLayerMode>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid layer mode command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.layerMode             = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Mode -> {}", editorLayerModeName(state.layerMode)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoLayerMode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<EditorLayerMode>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<EditorLayerMode>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid layer mode command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.layerMode             = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Mode -> {}", editorLayerModeName(state.layerMode)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTargetProfile(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<TargetBuildProfile>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<TargetBuildProfile>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid target profile command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.targetProfile         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Profile -> {}", targetBuildProfileName(state.targetProfile)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTargetProfile(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<TargetBuildProfile>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<TargetBuildProfile>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid target profile command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.targetProfile         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Profile -> {}", targetBuildProfileName(state.targetProfile)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyAddBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid add behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorNodeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior node record index out of range.");
            }
            const BehaviorNodeSnapshotRecord& rec = state.behaviorNodeUndoRecords[data->recordIndex];
            const uint32_t                    id  = state.scene.behaviorGraph().addNodeWithId(rec.node.id, rec.node);
            state.selectedBehaviorNodeId          = id;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Add Node #{} ({})", id, aru::engine::behaviorNodeKindName(rec.node.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoAddBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid add behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorNodeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior node record index out of range.");
            }
            const BehaviorNodeSnapshotRecord& rec = state.behaviorNodeUndoRecords[data->recordIndex];
            static_cast<void>(state.scene.behaviorGraph().removeNode(rec.node.id));
            if (state.selectedBehaviorNodeId == rec.node.id) {
                state.selectedBehaviorNodeId = 0u;
            }
            if (state.pendingLinkFromNodeId == rec.node.id) {
                state.pendingLinkFromNodeId = 0u;
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Remove Node #{} ({})", rec.node.id, aru::engine::behaviorNodeKindName(rec.node.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyRemoveBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid remove behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorNodeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior node record index out of range.");
            }
            const BehaviorNodeSnapshotRecord& rec = state.behaviorNodeUndoRecords[data->recordIndex];
            static_cast<void>(state.scene.behaviorGraph().removeNode(rec.node.id));
            if (state.selectedBehaviorNodeId == rec.node.id) {
                state.selectedBehaviorNodeId = 0u;
            }
            if (state.pendingLinkFromNodeId == rec.node.id) {
                state.pendingLinkFromNodeId = 0u;
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Remove Node #{} ({})", rec.node.id, aru::engine::behaviorNodeKindName(rec.node.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoRemoveBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid remove behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorNodeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior node record index out of range.");
            }
            const BehaviorNodeSnapshotRecord& rec   = state.behaviorNodeUndoRecords[data->recordIndex];
            aru::engine::BehaviorGraph&       graph = state.scene.behaviorGraph();
            const uint32_t                    id    = graph.addNodeWithId(rec.node.id, rec.node);
            for (const aru::engine::BehaviorEdge& edge : rec.incidentEdges) {
                static_cast<void>(graph.connect(edge.from_node_id, edge.to_node_id));
            }
            state.selectedBehaviorNodeId = id;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Restore Node #{} ({})", id, aru::engine::behaviorNodeKindName(rec.node.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyConnectBehaviorNodes(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid connect behavior nodes command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEdgeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edge record index out of range.");
            }
            const BehaviorEdgeRecord& rec = state.behaviorEdgeUndoRecords[data->recordIndex];
            if (!state.scene.behaviorGraph().connect(rec.edge.from_node_id, rec.edge.to_node_id)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to connect behavior nodes.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Link #{} -> #{}", rec.edge.from_node_id, rec.edge.to_node_id));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoConnectBehaviorNodes(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid connect behavior nodes command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEdgeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edge record index out of range.");
            }
            const BehaviorEdgeRecord& rec = state.behaviorEdgeUndoRecords[data->recordIndex];
            static_cast<void>(state.scene.behaviorGraph().disconnect(rec.edge.from_node_id, rec.edge.to_node_id));
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Unlink #{} -> #{}", rec.edge.from_node_id, rec.edge.to_node_id));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyDisconnectBehaviorNodes(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid disconnect behavior nodes command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEdgeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edge record index out of range.");
            }
            const BehaviorEdgeRecord& rec = state.behaviorEdgeUndoRecords[data->recordIndex];
            if (!state.scene.behaviorGraph().disconnect(rec.edge.from_node_id, rec.edge.to_node_id)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior edge not found.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Unlink #{} -> #{}", rec.edge.from_node_id, rec.edge.to_node_id));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoDisconnectBehaviorNodes(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid disconnect behavior nodes command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEdgeUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edge record index out of range.");
            }
            const BehaviorEdgeRecord& rec = state.behaviorEdgeUndoRecords[data->recordIndex];
            if (!state.scene.behaviorGraph().connect(rec.edge.from_node_id, rec.edge.to_node_id)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to restore behavior edge.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Link #{} -> #{}", rec.edge.from_node_id, rec.edge.to_node_id));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyUpdateBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid update behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEditUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edit record index out of range.");
            }
            const BehaviorNodeEditRecord& rec  = state.behaviorEditUndoRecords[data->recordIndex];
            aru::engine::BehaviorNode*    node = state.scene.behaviorGraph().findNode(rec.newNode.id);
            if (node == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior node not found.");
            }
            *node = rec.newNode;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Edit Node #{} ({})", rec.newNode.id, aru::engine::behaviorNodeKindName(rec.newNode.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoUpdateBehaviorNode(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid update behavior node command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.behaviorEditUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Behavior edit record index out of range.");
            }
            const BehaviorNodeEditRecord& rec  = state.behaviorEditUndoRecords[data->recordIndex];
            aru::engine::BehaviorNode*    node = state.scene.behaviorGraph().findNode(rec.oldNode.id);
            if (node == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior node not found.");
            }
            *node = rec.oldNode;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Edit Node #{} ({})", rec.oldNode.id, aru::engine::behaviorNodeKindName(rec.oldNode.kind)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTriangleSpeed(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle speed command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleSpeed         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Speed -> {:.2f}x", state.triangleSpeed));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTriangleSpeed(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle speed command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleSpeed         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Speed -> {:.2f}x", state.triangleSpeed));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyTriangleScale(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle scale command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleScale         = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Scale -> {:.2f}x", state.triangleScale));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoTriangleScale(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<float>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<float>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid triangle scale command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.triangleScale         = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Scale -> {:.2f}x", state.triangleScale));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyDarkTheme(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid theme command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.darkTheme             = data->newValue;
            state.themePreset           = state.darkTheme ? EditorThemePreset::ObsidianSlate : EditorThemePreset::Wireframe;
            appendConsoleLog(state, state.darkTheme ? "[Editor] Theme -> Dark" : "[Editor] Theme -> Wireframe");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoDarkTheme(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid theme command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.darkTheme             = data->oldValue;
            state.themePreset           = state.darkTheme ? EditorThemePreset::ObsidianSlate : EditorThemePreset::Wireframe;
            appendConsoleLog(state, state.darkTheme ? "[Undo] Theme -> Dark" : "[Undo] Theme -> Wireframe");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyWireframe(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid wireframe command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.wireframePipeline     = data->newValue;
            appendConsoleLog(state, state.wireframePipeline ? "[Editor] Wireframe -> ON" : "[Editor] Wireframe -> OFF");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoWireframe(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid wireframe command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.wireframePipeline     = data->oldValue;
            appendConsoleLog(state, state.wireframePipeline ? "[Undo] Wireframe -> ON" : "[Undo] Wireframe -> OFF");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyPassEnabled(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<PassEnabledTransition>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<PassEnabledTransition>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid pass enabled command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (!state.renderGraph.setPassEnabled(data->passId, data->newEnabled)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Render pass not found.");
            }
            if (data->passId == state.grid3dPassId) {
                state.gridEnabled = data->newEnabled;
            }
            else if (data->passId == state.gizmo3dPassId) {
                state.gizmoEnabled = data->newEnabled;
            }
            const aru::renderer::RenderPassInfo* pass = state.renderGraph.findPass(data->passId);
            const std::string_view               name = (pass != nullptr) ? std::string_view{pass->name} : std::string_view{"<unknown>"};
            appendConsoleLog(state, std::format("[Editor] Pass '{}' -> {}", name, data->newEnabled ? "ON" : "OFF"));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoPassEnabled(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<PassEnabledTransition>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<PassEnabledTransition>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid pass enabled command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (!state.renderGraph.setPassEnabled(data->passId, data->oldEnabled)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Render pass not found.");
            }
            if (data->passId == state.grid3dPassId) {
                state.gridEnabled = data->oldEnabled;
            }
            else if (data->passId == state.gizmo3dPassId) {
                state.gizmoEnabled = data->oldEnabled;
            }
            const aru::renderer::RenderPassInfo* pass = state.renderGraph.findPass(data->passId);
            const std::string_view               name = (pass != nullptr) ? std::string_view{pass->name} : std::string_view{"<unknown>"};
            appendConsoleLog(state, std::format("[Undo] Pass '{}' -> {}", name, data->oldEnabled ? "ON" : "OFF"));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyViewportDimension(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<ViewportDimension>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<ViewportDimension>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid viewport dimension command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.viewportDimension     = data->newValue;
            appendConsoleLog(state, std::format("[Editor] Viewport -> {}", viewportDimensionName(state.viewportDimension)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoViewportDimension(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<ViewportDimension>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<ViewportDimension>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid viewport dimension command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.viewportDimension     = data->oldValue;
            appendConsoleLog(state, std::format("[Undo] Viewport -> {}", viewportDimensionName(state.viewportDimension)));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyAddEntity(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid add entity command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.entityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Add entity record index out of range.");
            }
            const EntitySnapshotRecord& snap     = state.entityUndoRecords[data->recordIndex];
            const aru::engine::EntityId restored = restoreEntitySnapshot(state.scene, snap);
            if (!restored.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to create entity from snapshot.");
            }
            state.selectedEntity = restored;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Editor] Add Entity -> {} (#{})", snap.name, snap.uid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoAddEntity(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid add entity command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.entityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Add entity record index out of range.");
            }
            const EntitySnapshotRecord& snap   = state.entityUndoRecords[data->recordIndex];
            const aru::engine::EntityId target = state.scene.findEntityByUid(snap.uid);
            if (target.isValid()) {
                state.scene.destroyEntity(target);
            }
            if (!state.scene.isAlive(state.selectedEntity)) {
                selectPreferredEntity(state);
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Remove Entity -> {} (#{})", snap.name, snap.uid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyDeleteEntity(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid delete entity command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.entityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Delete entity record index out of range.");
            }
            const EntitySnapshotRecord& snap   = state.entityUndoRecords[data->recordIndex];
            const aru::engine::EntityId target = state.scene.findEntityByUid(snap.uid);
            if (target.isValid()) {
                state.scene.destroyEntity(target);
            }
            if (!state.scene.isAlive(state.selectedEntity)) {
                selectPreferredEntity(state);
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Editor] Delete Entity -> {} (#{})", snap.name, snap.uid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoDeleteEntity(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid delete entity command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.entityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Delete entity record index out of range.");
            }
            const EntitySnapshotRecord& snap     = state.entityUndoRecords[data->recordIndex];
            const aru::engine::EntityId restored = restoreEntitySnapshot(state.scene, snap);
            if (!restored.isValid()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to restore entity from snapshot.");
            }
            state.selectedEntity = restored;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Restore Entity -> {} (#{})", snap.name, snap.uid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applySetEntityTransform(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity transform command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.transformUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Transform record index out of range.");
            }
            const EntityTransformRecord&     rec    = state.transformUndoRecords[data->recordIndex];
            const aru::engine::EntityId      target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::TransformComponent* tr     = state.scene.transforms().get(target);
            if (tr == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity transform not found.");
            }
            *tr = rec.newTransform;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Editor] Transform -> {} (#{})", entityDisplayName(state.scene, target), rec.entityUid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoSetEntityTransform(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity transform command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.transformUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Transform record index out of range.");
            }
            const EntityTransformRecord&     rec    = state.transformUndoRecords[data->recordIndex];
            const aru::engine::EntityId      target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::TransformComponent* tr     = state.scene.transforms().get(target);
            if (tr == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity transform not found.");
            }
            *tr = rec.oldTransform;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Transform -> {} (#{})", entityDisplayName(state.scene, target), rec.entityUid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applySetEntityVisible(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity visibility command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.visibilityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Visibility record index out of range.");
            }
            const EntityVisibilityRecord& rec    = state.visibilityUndoRecords[data->recordIndex];
            const aru::engine::EntityId   target = state.scene.findEntityByUid(rec.entityUid);
            if (!target.isValid() || !applyVisibilityToEntity(state.scene, target, rec.newVisible)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderable entity not found.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Editor] Visible '{}' -> {}", entityDisplayName(state.scene, target), rec.newVisible ? "ON" : "OFF"));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoSetEntityVisible(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity visibility command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.visibilityUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Visibility record index out of range.");
            }
            const EntityVisibilityRecord& rec    = state.visibilityUndoRecords[data->recordIndex];
            const aru::engine::EntityId   target = state.scene.findEntityByUid(rec.entityUid);
            if (!target.isValid() || !applyVisibilityToEntity(state.scene, target, rec.oldVisible)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Renderable entity not found.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Visible '{}' -> {}", entityDisplayName(state.scene, target), rec.oldVisible ? "ON" : "OFF"));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applyPaintSpriteStroke(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid sprite stroke command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.spriteUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Sprite stroke record index out of range.");
            }
            const SpriteStrokeRecord& rec = state.spriteUndoRecords[data->recordIndex];
            state.spriteCanvas.width      = rec.newWidth;
            state.spriteCanvas.height     = rec.newHeight;
            state.spriteCanvas.pixels     = rec.newPixels;
            state.spriteCanvas.gpuDirty   = true;
            ++state.spriteCanvas.revision;
            appendConsoleLog(state, std::format("[Sprite] Edit {}x{}", rec.newWidth, rec.newHeight));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoPaintSpriteStroke(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid sprite stroke command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.spriteUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Sprite stroke record index out of range.");
            }
            const SpriteStrokeRecord& rec = state.spriteUndoRecords[data->recordIndex];
            state.spriteCanvas.width      = rec.oldWidth;
            state.spriteCanvas.height     = rec.oldHeight;
            state.spriteCanvas.pixels     = rec.oldPixels;
            state.spriteCanvas.gpuDirty   = true;
            ++state.spriteCanvas.revision;
            appendConsoleLog(state, std::format("[Undo] Sprite {}x{}", rec.oldWidth, rec.oldHeight));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> applySetEntityMaterial(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity material command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.materialUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Material record index out of range.");
            }
            const EntityMaterialRecord&         rec    = state.materialUndoRecords[data->recordIndex];
            const aru::engine::EntityId         target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::MeshRendererComponent* mesh   = state.scene.meshRenderers().get(target);
            if (mesh == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity mesh renderer not found.");
            }
            mesh->color    = rec.newColor;
            mesh->rim_color = rec.newRimColor;
            mesh->rim_power = rec.newRimPower;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Editor] Material -> {} (#{})", entityDisplayName(state.scene, target), rec.entityUid));
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoSetEntityMaterial(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<RecordIndexPayload>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<RecordIndexPayload>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid entity material command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            if (data->recordIndex >= state.materialUndoRecords.size()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Material record index out of range.");
            }
            const EntityMaterialRecord&         rec    = state.materialUndoRecords[data->recordIndex];
            const aru::engine::EntityId         target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::MeshRendererComponent* mesh   = state.scene.meshRenderers().get(target);
            if (mesh == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity mesh renderer not found.");
            }
            mesh->color    = rec.oldColor;
            mesh->rim_color = rec.oldRimColor;
            mesh->rim_power = rec.oldRimPower;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Material -> {} (#{})", entityDisplayName(state.scene, target), rec.entityUid));
            return {};
        }
    }

    aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state) {
        const std::array<aru::ui::CommandHandler, 19> handlers{
            aru::ui::CommandHandler{.typeId = cmdSetLayerMode, .apply = &applyLayerMode, .undo = &undoLayerMode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTargetProfile, .apply = &applyTargetProfile, .undo = &undoTargetProfile, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleSpeed, .apply = &applyTriangleSpeed, .undo = &undoTriangleSpeed, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleScale, .apply = &applyTriangleScale, .undo = &undoTriangleScale, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetDarkTheme, .apply = &applyDarkTheme, .undo = &undoDarkTheme, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetWireframe, .apply = &applyWireframe, .undo = &undoWireframe, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetPassEnabled, .apply = &applyPassEnabled, .undo = &undoPassEnabled, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetViewportDimension, .apply = &applyViewportDimension, .undo = &undoViewportDimension, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdAddEntity, .apply = &applyAddEntity, .undo = &undoAddEntity, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdDeleteEntity, .apply = &applyDeleteEntity, .undo = &undoDeleteEntity, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetEntityTransform, .apply = &applySetEntityTransform, .undo = &undoSetEntityTransform, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetEntityVisible, .apply = &applySetEntityVisible, .undo = &undoSetEntityVisible, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdAddBehaviorNode, .apply = &applyAddBehaviorNode, .undo = &undoAddBehaviorNode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdRemoveBehaviorNode, .apply = &applyRemoveBehaviorNode, .undo = &undoRemoveBehaviorNode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdConnectBehaviorNodes, .apply = &applyConnectBehaviorNodes, .undo = &undoConnectBehaviorNodes, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdDisconnectBehaviorNodes, .apply = &applyDisconnectBehaviorNodes, .undo = &undoDisconnectBehaviorNodes, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdUpdateBehaviorNode, .apply = &applyUpdateBehaviorNode, .undo = &undoUpdateBehaviorNode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdPaintSpriteStroke, .apply = &applyPaintSpriteStroke, .undo = &undoPaintSpriteStroke, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetEntityMaterial, .apply = &applySetEntityMaterial, .undo = &undoSetEntityMaterial, .userState = &state}
        };

        for (const aru::ui::CommandHandler& handler : handlers) {
            if (const auto res = state.commandHistory.registerHandler(handler); !res.has_value()) {
                return res;
            }
        }

        clearUndoState(state);
        resetGizmoDragState(state);
        resetPreviewState(state);
        state.runtimeGameRunning  = false;
        state.sceneDirty          = false;
        state.settingsPopoverOpen = false;
        state.settingsButtonRect  = {};
        state.spriteCanvas.resetDefaultArt(16u);
        state.autoWatchShaders = false;
        state.shaderStatuses   = std::array<ShaderHotReloadEntry, 5>{
            ShaderHotReloadEntry{.name = "mesh3d.slang", .status = "Ready", .lastDiagnostic = {}, .ok = true, .reloadCount = 0u},
            ShaderHotReloadEntry{.name = "grid3d.slang", .status = "Ready", .lastDiagnostic = {}, .ok = true, .reloadCount = 0u},
            ShaderHotReloadEntry{.name = "gizmo3d.slang", .status = "Ready", .lastDiagnostic = {}, .ok = true, .reloadCount = 0u},
            ShaderHotReloadEntry{.name = "sprite2d.slang", .status = "Ready", .lastDiagnostic = {}, .ok = true, .reloadCount = 0u},
            ShaderHotReloadEntry{.name = "ui.slang", .status = "Ready", .lastDiagnostic = {}, .ok = true, .reloadCount = 0u}
        };
        aru::engine::seedDefaultShowcaseScene(state.scene);
        state.sceneName = "Default Showcase";
        selectPreferredEntity(state);

        state.gridEnabled  = true;
        state.gizmoEnabled = true;
        state.renderGraph.clear();
        state.scene3dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Scene3DPass",
            .kind       = aru::renderer::RenderPassKind::Scene3D,
            .enabled    = true,
            .vulkan_only = false,
            .clear_color = {0.09f, 0.09f, 0.13f, 1.0f}
        });
        state.grid3dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Grid3DPass",
            .kind       = aru::renderer::RenderPassKind::Scene3D,
            .enabled    = true,
            .vulkan_only = false,
            .clear_color = {0.0f, 0.0f, 0.0f, 0.0f}
        });
        state.gizmo3dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Gizmo3DPass",
            .kind       = aru::renderer::RenderPassKind::Scene3D,
            .enabled    = true,
            .vulkan_only = false,
            .clear_color = {0.0f, 0.0f, 0.0f, 0.0f}
        });
        state.sprite2dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Sprite2DPass",
            .kind       = aru::renderer::RenderPassKind::Scene2D,
            .enabled    = true,
            .vulkan_only = false,
            .clear_color = {0.06f, 0.08f, 0.12f, 1.0f}
        });
        state.uiPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "UiComposite",
            .kind       = aru::renderer::RenderPassKind::UiOverlay,
            .enabled    = true,
            .vulkan_only = false,
            .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}
        });
        state.selectedPassIndex = 0u;

        state.renderGraphNodes.clear();
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_scene3d", .title = "Scene3DPass", .position = {16.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_grid3d", .title = "Grid3DPass", .position = {200.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_gizmo3d", .title = "Gizmo3DPass", .position = {384.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_sprite2d", .title = "Sprite2DPass", .position = {568.0f, 14.0f}});
        state.renderGraphNodes.push_back(EditorGraphNode{.id = "rg_ui", .title = "UiComposite", .position = {752.0f, 14.0f}});

        state.consoleLogs.clear();
        appendConsoleLog(state, "[Editor] Workspace initialized (Creator / Portable)");
        appendConsoleLog(state, "[Shaders] Ready: mesh3d.slang, grid3d.slang, gizmo3d.slang, sprite2d.slang, ui.slang");
        return {};
    }

    aru::base::Result<void> setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode) {
        if (state.layerMode == mode) {
            return {};
        }
        const ValueTransition<EditorLayerMode> transition{.oldValue = state.layerMode, .newValue = mode};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetLayerMode,
            .label   = "SetLayerMode",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile) {
        if (state.targetProfile == profile) {
            return {};
        }
        const ValueTransition<TargetBuildProfile> transition{.oldValue = state.targetProfile, .newValue = profile};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTargetProfile,
            .label   = "SetTargetProfile",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> startPreview(EditorWorkspaceState& state) {
        if (state.previewState == PreviewState::Editing) {
            state.previewSnapshotArucsn = aru::engine::serializeSceneToArucsn(state.scene, state.sceneName);
            state.stepClock.reset();
            state.previewState       = PreviewState::Previewing;
            state.justEnteredPreview = true;
            appendConsoleLog(state, "[Preview] Started (snapshot saved)");
            return {};
        }
        if (state.previewState == PreviewState::Paused) {
            state.previewState = PreviewState::Previewing;
            appendConsoleLog(state, "[Preview] Resumed");
            return {};
        }
        return {};
    }

    void pausePreview(EditorWorkspaceState& state) noexcept {
        if (state.previewState == PreviewState::Previewing) {
            state.previewState = PreviewState::Paused;
            appendConsoleLog(state, "[Preview] Paused");
        }
    }

    aru::base::Result<void> stopPreview(EditorWorkspaceState& state) {
        if (state.previewState == PreviewState::Editing) {
            return {};
        }

        const uint64_t selectedUid = state.scene.entityUid(state.selectedEntity);
        if (!state.previewSnapshotArucsn.empty()) {
            aru::engine::Scene restoredScene{};
            const auto         res = aru::engine::deserializeSceneFromArucsn(state.previewSnapshotArucsn, restoredScene, nullptr);
            if (!res.has_value()) {
                appendConsoleLog(state, std::format("[Error] Preview restore failed: {}", res.error().message));
                return res;
            }
            state.scene.swap(restoredScene);
        }

        const aru::engine::EntityId restoredSel = (selectedUid != 0u) ? state.scene.findEntityByUid(selectedUid) : aru::engine::EntityId{};
        if (restoredSel.isValid()) {
            state.selectedEntity = restoredSel;
        }
        else {
            selectPreferredEntity(state);
        }
        if (state.selectedBehaviorNodeId != 0u && state.scene.behaviorGraph().findNode(state.selectedBehaviorNodeId) == nullptr) {
            state.selectedBehaviorNodeId = 0u;
        }

        state.previewSnapshotArucsn.clear();
        state.previewState          = PreviewState::Editing;
        state.justEnteredPreview    = false;
        state.pendingLinkFromNodeId = 0u;
        resetGizmoDragState(state);
        state.stepClock.reset();
        appendConsoleLog(state, "[Preview] Stopped (scene restored)");
        return {};
    }

    aru::base::Result<uint32_t> addBehaviorNode(EditorWorkspaceState& state, aru::engine::BehaviorNodeKind kind) {
        const bool isTrigger = aru::engine::isBehaviorTrigger(kind);

        aru::math::Vec2 pos{isTrigger ? 24.0f : 240.0f, 12.0f};
        for (uint32_t attempt = 0u; attempt < 64u; ++attempt) {
            bool overlaps = false;
            for (const aru::engine::BehaviorNode& existing : state.scene.behaviorGraph().nodes()) {
                if (std::abs(existing.editor_position.x - pos.x) < 175.0f &&
                    std::abs(existing.editor_position.y - pos.y) < 72.0f) {
                    overlaps = true;
                    break;
                }
            }
            if (!overlaps) {
                break;
            }
            pos.y += 82.0f;
            if (pos.y > 240.0f) {
                pos.y = 12.0f;
                pos.x += 200.0f;
            }
        }

        aru::engine::BehaviorNode node{};
        node.id             = allocateStableBehaviorNodeId(state);
        node.kind           = kind;
        node.editor_position = pos;
        node.enabled        = true;
        if (kind == aru::engine::BehaviorNodeKind::OnKeyHeld) {
            node.key = aru::windowing::KeyCode::W;
        }
        else if (kind == aru::engine::BehaviorNodeKind::OnKeyPressed) {
            node.key = aru::windowing::KeyCode::Space;
        }
        else if (kind == aru::engine::BehaviorNodeKind::RotateEntity) {
            node.vec_param = {0.0f, 1.0f, 0.0f};
            node.scalar_a  = 0.85f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::MoveEntity) {
            node.vec_param = {0.0f, 0.0f, -1.0f};
            node.scalar_a  = 1.5f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::OrbitAround) {
            node.vec_param = {0.0f, 1.05f, 0.0f};
            node.scalar_a  = 1.55f;
            node.scalar_b  = 0.90f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::PulseScale) {
            node.scalar_a = 1.0f;
            node.scalar_b = 0.25f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::SetColor) {
            node.color_param = {1.0f, 0.55f, 0.20f, 1.0f};
        }

        if (!isTrigger && state.scene.isAlive(state.selectedEntity)) {
            node.target_entity_uid = state.scene.entityUid(state.selectedEntity);
        }

        const auto recordIndex = static_cast<uint32_t>(state.behaviorNodeUndoRecords.size());
        state.behaviorNodeUndoRecords.push_back(BehaviorNodeSnapshotRecord{.node = node, .incidentEdges = {}});
        const auto res = state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdAddBehaviorNode,
            .label   = "AddBehaviorNode",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
        if (!res.has_value()) {
            return std::unexpected(res.error());
        }
        return node.id;
    }

    aru::base::Result<void> removeBehaviorNode(EditorWorkspaceState& state, uint32_t nodeId) {
        const aru::engine::BehaviorGraph& graph    = state.scene.behaviorGraph();
        const aru::engine::BehaviorNode*  existing = graph.findNode(nodeId);
        if (existing == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior node not found.");
        }

        BehaviorNodeSnapshotRecord snap{};
        snap.node = *existing;
        for (const aru::engine::BehaviorEdge& edge : graph.edges()) {
            if (edge.from_node_id == nodeId || edge.to_node_id == nodeId) {
                snap.incidentEdges.push_back(edge);
            }
        }

        const auto recordIndex = static_cast<uint32_t>(state.behaviorNodeUndoRecords.size());
        state.behaviorNodeUndoRecords.push_back(std::move(snap));
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdRemoveBehaviorNode,
            .label   = "RemoveBehaviorNode",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> connectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId) {
        if (fromNodeId == 0u || toNodeId == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Behavior node IDs must be non-zero.");
        }
        if (fromNodeId == toNodeId) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Cannot connect a behavior node to itself.");
        }
        const aru::engine::BehaviorGraph& graph = state.scene.behaviorGraph();
        if (graph.findNode(fromNodeId) == nullptr || graph.findNode(toNodeId) == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Source or target behavior node does not exist.");
        }
        if (behaviorGraphHasEdge(graph, fromNodeId, toNodeId)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Behavior edge already exists.");
        }
        if (wouldBehaviorEdgeCreateCycle(graph, fromNodeId, toNodeId)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Behavior edge would introduce a cycle.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.behaviorEdgeUndoRecords.size());
        state.behaviorEdgeUndoRecords.push_back(BehaviorEdgeRecord{.edge = {.from_node_id = fromNodeId, .to_node_id = toNodeId}});
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdConnectBehaviorNodes,
            .label   = "ConnectBehaviorNodes",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> disconnectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId) {
        if (!behaviorGraphHasEdge(state.scene.behaviorGraph(), fromNodeId, toNodeId)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior edge not found.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.behaviorEdgeUndoRecords.size());
        state.behaviorEdgeUndoRecords.push_back(BehaviorEdgeRecord{.edge = {.from_node_id = fromNodeId, .to_node_id = toNodeId}});
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdDisconnectBehaviorNodes,
            .label   = "DisconnectBehaviorNodes",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> updateBehaviorNode(
        EditorWorkspaceState&            state,
        const aru::engine::BehaviorNode& oldNode,
        const aru::engine::BehaviorNode& newNode
    ) {
        if (newNode.id == 0u || oldNode.id != newNode.id) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Behavior node ID mismatch.");
        }
        if (state.scene.behaviorGraph().findNode(newNode.id) == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior node not found.");
        }
        if (behaviorNodesEqual(oldNode, newNode)) {
            return {};
        }

        const auto recordIndex = static_cast<uint32_t>(state.behaviorEditUndoRecords.size());
        state.behaviorEditUndoRecords.push_back(BehaviorNodeEditRecord{.oldNode = oldNode, .newNode = newNode});
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdUpdateBehaviorNode,
            .label   = "UpdateBehaviorNode",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> setTriangleSpeed(EditorWorkspaceState& state, float speed) {
        if (state.triangleSpeed == speed) {
            return {};
        }
        const ValueTransition<float> transition{.oldValue = state.triangleSpeed, .newValue = speed};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTriangleSpeed,
            .label   = "SetTriangleSpeed",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setTriangleScale(EditorWorkspaceState& state, float scale) {
        if (state.triangleScale == scale) {
            return {};
        }
        const ValueTransition<float> transition{.oldValue = state.triangleScale, .newValue = scale};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetTriangleScale,
            .label   = "SetTriangleScale",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setDarkTheme(EditorWorkspaceState& state, bool dark) {
        if (state.darkTheme == dark) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.darkTheme, .newValue = dark};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetDarkTheme,
            .label   = "SetDarkTheme",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setWireframe(EditorWorkspaceState& state, bool wireframe) {
        if (state.wireframePipeline == wireframe) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.wireframePipeline, .newValue = wireframe};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetWireframe,
            .label   = "SetWireframe",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setPassEnabled(EditorWorkspaceState& state, aru::renderer::RenderPassId passId, bool enabled) {
        const aru::renderer::RenderPassInfo* pass = state.renderGraph.findPass(passId);
        if (pass == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Render pass not found.");
        }
        if (pass->enabled == enabled) {
            return {};
        }
        const PassEnabledTransition transition{
            .passId     = passId,
            .oldEnabled = pass->enabled,
            .newEnabled = enabled
        };
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetPassEnabled,
            .label   = "SetPassEnabled",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> setViewportDimension(EditorWorkspaceState& state, ViewportDimension dimension) {
        if (state.viewportDimension == dimension) {
            return {};
        }
        const ValueTransition<ViewportDimension> transition{
            .oldValue = state.viewportDimension,
            .newValue = dimension
        };
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetViewportDimension,
            .label   = "SetViewportDimension",
            .payload = aru::ui::packCommandPayload(transition)
        });
    }

    aru::base::Result<void> addPrimitiveEntity(EditorWorkspaceState& state, aru::engine::PrimitiveMeshKind kind) {
        if (kind == aru::engine::PrimitiveMeshKind::None) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Primitive mesh kind must not be None.");
        }

        const float offsetX = static_cast<float>(state.scene.entityCount() % 5u) * 0.85f - 1.7f;
        const float offsetY = (kind == aru::engine::PrimitiveMeshKind::Pyramid || kind == aru::engine::PrimitiveMeshKind::Plane) ? 0.0f : 0.5f;

        EntitySnapshotRecord snap{};
        snap.uid                = allocateStableUndoUid(state);
        snap.name               = makeUniqueEntityName(state.scene, kind);
        snap.transform.position = {offsetX, offsetY, 0.0f};
        snap.hasMesh            = true;
        snap.mesh               = aru::engine::MeshRendererComponent{
            .mesh_kind  = kind,
            .color     = {0.86f, 0.90f, 0.98f, 1.0f},
            .rim_color  = {0.40f, 0.72f, 1.0f, 0.45f},
            .rim_power  = 3.0f,
            .visible   = true,
            .spin_speed = 0.0f
        };

        const auto recordIndex = static_cast<uint32_t>(state.entityUndoRecords.size());
        state.entityUndoRecords.push_back(std::move(snap));
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdAddEntity,
            .label   = "AddEntity",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> deleteEntity(EditorWorkspaceState& state, aru::engine::EntityId entity) {
        if (!state.scene.isAlive(entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Cannot delete dead or invalid entity.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.entityUndoRecords.size());
        state.entityUndoRecords.push_back(captureEntitySnapshot(state.scene, entity));
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdDeleteEntity,
            .label   = "DeleteEntity",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> setEntityTransform(
        EditorWorkspaceState&                  state,
        aru::engine::EntityId                  entity,
        const aru::engine::TransformComponent& oldTransform,
        const aru::engine::TransformComponent& newTransform
    ) {
        if (!state.scene.isAlive(entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Cannot transform dead or invalid entity.");
        }
        if (transformsEqual(oldTransform, newTransform)) {
            return {};
        }

        const uint64_t uid = state.scene.entityUid(entity);
        if (uid == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity has invalid UID.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.transformUndoRecords.size());
        state.transformUndoRecords.push_back(EntityTransformRecord{
            .entityUid    = uid,
            .oldTransform = oldTransform,
            .newTransform = newTransform
        });
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetEntityTransform,
            .label   = "SetEntityTransform",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> setEntityVisible(EditorWorkspaceState& state, aru::engine::EntityId entity, bool visible) {
        if (!state.scene.isAlive(entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Cannot toggle visibility on dead or invalid entity.");
        }

        bool       hasRenderable = false;
        const bool currentVis    = isEntityVisible(state.scene, entity, hasRenderable);
        if (!hasRenderable) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Entity has no renderable component.");
        }
        if (currentVis == visible) {
            return {};
        }

        const uint64_t uid = state.scene.entityUid(entity);
        if (uid == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity has invalid UID.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.visibilityUndoRecords.size());
        state.visibilityUndoRecords.push_back(EntityVisibilityRecord{
            .entityUid  = uid,
            .oldVisible = currentVis,
            .newVisible = visible
        });
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetEntityVisible,
            .label   = "SetEntityVisible",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> commitSpriteStroke(
        EditorWorkspaceState&     state,
        uint32_t                  oldWidth,
        uint32_t                  oldHeight,
        std::span<const uint32_t> oldPixels
    ) {
        const SpritePixelCanvas& canvas = state.spriteCanvas;
        if (oldWidth == canvas.width &&
            oldHeight == canvas.height &&
            oldPixels.size() == canvas.pixels.size() &&
            std::equal(oldPixels.begin(), oldPixels.end(), canvas.pixels.begin())) {
            return {};
        }

        const auto recordIndex = static_cast<uint32_t>(state.spriteUndoRecords.size());
        state.spriteUndoRecords.push_back(SpriteStrokeRecord{
            .oldWidth  = oldWidth,
            .oldHeight = oldHeight,
            .oldPixels = std::vector<uint32_t>(oldPixels.begin(), oldPixels.end()),
            .newWidth  = canvas.width,
            .newHeight = canvas.height,
            .newPixels = canvas.pixels
        });
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdPaintSpriteStroke,
            .label   = "PaintSpriteStroke",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    aru::base::Result<void> setEntityMaterial(
        EditorWorkspaceState&  state,
        aru::engine::EntityId  entity,
        const aru::math::Vec4& oldColor,
        const aru::math::Vec4& oldRimColor,
        float                  oldRimPower,
        const aru::math::Vec4& newColor,
        const aru::math::Vec4& newRimColor,
        float                  newRimPower
    ) {
        if (!state.scene.isAlive(entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Cannot edit material on dead or invalid entity.");
        }
        if (!state.scene.meshRenderers().has(entity)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Entity has no MeshRendererComponent.");
        }
        if (vec4Equal(oldColor, newColor) && vec4Equal(oldRimColor, newRimColor) && oldRimPower == newRimPower) {
            return {};
        }

        const uint64_t uid = state.scene.entityUid(entity);
        if (uid == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity has invalid UID.");
        }

        const auto recordIndex = static_cast<uint32_t>(state.materialUndoRecords.size());
        state.materialUndoRecords.push_back(EntityMaterialRecord{
            .entityUid   = uid,
            .oldColor    = oldColor,
            .oldRimColor = oldRimColor,
            .oldRimPower = oldRimPower,
            .newColor    = newColor,
            .newRimColor = newRimColor,
            .newRimPower = newRimPower
        });
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetEntityMaterial,
            .label   = "SetEntityMaterial",
            .payload = aru::ui::packCommandPayload(RecordIndexPayload{.recordIndex = recordIndex})
        });
    }

    void recordShaderReloadResult(
        EditorWorkspaceState& state,
        std::string_view      shaderName,
        bool                  ok,
        std::string_view      diagnostic
    ) {
        const std::string snippet = sanitizeDiagnosticSnippet(diagnostic);
        for (ShaderHotReloadEntry& entry : state.shaderStatuses) {
            if (entry.name == shaderName) {
                entry.ok             = ok;
                entry.status         = ok ? "OK" : "ERR";
                entry.lastDiagnostic = snippet;
                if (ok) {
                    ++entry.reloadCount;
                }
                break;
            }
        }
        if (ok) {
            appendConsoleLog(state, std::format("[Shader] Reloaded {} [OK]", shaderName));
        }
        else {
            appendConsoleLog(state, std::format("[Shader] Reload {} [ERR]: {}", shaderName, snippet.empty() ? "unknown error" : snippet));
        }
    }

    aru::base::Result<void> saveActiveScene(EditorWorkspaceState& state, std::string_view pathOverride) {
        const std::string targetPath = pathOverride.empty() ? state.activeScenePath : std::string{pathOverride};
        if (targetPath.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene path must not be empty.");
        }

        const auto res = aru::engine::saveSceneFile(state.scene, targetPath, state.sceneName);
        if (!res.has_value()) {
            appendConsoleLog(state, std::format("[Error] Save failed '{}': {}", targetPath, res.error().message));
            return res;
        }
        if (!pathOverride.empty()) {
            state.activeScenePath = targetPath;
        }
        state.sceneDirty = false;
        appendConsoleLog(state, std::format("[Editor] Saved scene -> {}", targetPath));
        return {};
    }

    aru::base::Result<void> loadActiveScene(EditorWorkspaceState& state, std::string_view pathOverride) {
        const std::string targetPath = pathOverride.empty() ? state.activeScenePath : std::string{pathOverride};
        if (targetPath.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Scene path must not be empty.");
        }

        aru::engine::Scene loadedScene{};
        std::string        loadedName{};
        const auto         res = aru::engine::loadSceneFile(targetPath, loadedScene, &loadedName);
        if (!res.has_value()) {
            appendConsoleLog(state, std::format("[Error] Load failed '{}': {}", targetPath, res.error().message));
            return res;
        }

        state.scene.swap(loadedScene);
        if (!loadedName.empty()) {
            state.sceneName = std::move(loadedName);
        }
        if (!pathOverride.empty()) {
            state.activeScenePath = targetPath;
        }
        clearUndoState(state);
        resetGizmoDragState(state);
        resetPreviewState(state);
        state.sceneDirty = false;
        selectPreferredEntity(state);
        appendConsoleLog(state, std::format("[Editor] Loaded scene -> {} ({} entities)", targetPath, state.scene.entityCount()));
        return {};
    }
}
