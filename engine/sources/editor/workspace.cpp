module;
#include <algorithm>
#include <array>
#include <cctype>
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
            aru::renderer::RenderPassId passId{aru::renderer::invalidRenderPassId};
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
                a.rotationEuler == b.rotationEuler &&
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
                a.targetEntityUid == b.targetEntityUid &&
                a.key == b.key &&
                a.vecParam == b.vecParam &&
                a.colorParam == b.colorParam &&
                a.scalarA == b.scalarA &&
                a.scalarB == b.scalarB &&
                a.editorPosition == b.editorPosition &&
                a.enabled == b.enabled;
        }

        [[nodiscard]] bool behaviorGraphHasEdge(
            const aru::engine::BehaviorGraph& graph,
            uint32_t                          fromNodeId,
            uint32_t                          toNodeId
        ) noexcept {
            const aru::engine::BehaviorEdge target{.fromNodeId = fromNodeId, .toNodeId = toNodeId};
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
                    if (edge.fromNodeId != current) {
                        continue;
                    }
                    if (edge.toNodeId == fromNodeId) {
                        return true;
                    }
                    if (std::find(visited.begin(), visited.end(), edge.toNodeId) == visited.end()) {
                        visited.push_back(edge.toNodeId);
                        queue.push_back(edge.toNodeId);
                    }
                }
            }
            return false;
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

            const aru::engine::EntityId target     = scene.findEntityByUid(node.targetEntityUid);
            const std::string_view      targetName = target.isValid() ? entityDisplayName(scene, target) : std::string_view{"No target"};
            switch (node.kind) {
                case aru::engine::BehaviorNodeKind::RotateEntity:
                case aru::engine::BehaviorNodeKind::MoveEntity:
                case aru::engine::BehaviorNodeKind::PulseScale:
                    return std::format("{} | {:.2f}", targetName, node.scalarA);
                case aru::engine::BehaviorNodeKind::OrbitAround:
                    return std::format("{} | R={:.2f}", targetName, node.scalarA);
                case aru::engine::BehaviorNodeKind::SetColor:
                    return std::format("{} | Color", targetName);
                case aru::engine::BehaviorNodeKind::ToggleVisible:
                    return std::format("{} | Toggle", targetName);
                default:
                    return std::string{targetName};
            }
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
                static_cast<void>(graph.connect(edge.fromNodeId, edge.toNodeId));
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
            if (!state.scene.behaviorGraph().connect(rec.edge.fromNodeId, rec.edge.toNodeId)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to connect behavior nodes.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Link #{} -> #{}", rec.edge.fromNodeId, rec.edge.toNodeId));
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
            static_cast<void>(state.scene.behaviorGraph().disconnect(rec.edge.fromNodeId, rec.edge.toNodeId));
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Unlink #{} -> #{}", rec.edge.fromNodeId, rec.edge.toNodeId));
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
            if (!state.scene.behaviorGraph().disconnect(rec.edge.fromNodeId, rec.edge.toNodeId)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Behavior edge not found.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Behavior] Unlink #{} -> #{}", rec.edge.fromNodeId, rec.edge.toNodeId));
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
            if (!state.scene.behaviorGraph().connect(rec.edge.fromNodeId, rec.edge.toNodeId)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Failed to restore behavior edge.");
            }
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Link #{} -> #{}", rec.edge.fromNodeId, rec.edge.toNodeId));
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
            const EntityTransformRecord& rec    = state.transformUndoRecords[data->recordIndex];
            const aru::engine::EntityId  target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::TransformComponent* tr = state.scene.transforms().get(target);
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
            const EntityTransformRecord& rec    = state.transformUndoRecords[data->recordIndex];
            const aru::engine::EntityId  target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::TransformComponent* tr = state.scene.transforms().get(target);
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
            const EntityMaterialRecord&        rec    = state.materialUndoRecords[data->recordIndex];
            const aru::engine::EntityId        target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::MeshRendererComponent* mesh  = state.scene.meshRenderers().get(target);
            if (mesh == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity mesh renderer not found.");
            }
            mesh->color    = rec.newColor;
            mesh->rimColor = rec.newRimColor;
            mesh->rimPower = rec.newRimPower;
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
            const EntityMaterialRecord&        rec    = state.materialUndoRecords[data->recordIndex];
            const aru::engine::EntityId        target = state.scene.findEntityByUid(rec.entityUid);
            aru::engine::MeshRendererComponent* mesh  = state.scene.meshRenderers().get(target);
            if (mesh == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Entity mesh renderer not found.");
            }
            mesh->color    = rec.oldColor;
            mesh->rimColor = rec.oldRimColor;
            mesh->rimPower = rec.oldRimPower;
            markSceneDirtyIfEditing(state);
            appendConsoleLog(state, std::format("[Undo] Material -> {} (#{})", entityDisplayName(state.scene, target), rec.entityUid));
            return {};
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
                .height         = aru::ui::SizeSpec::fixed(28.0f),
                .padding        = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                .gap            = 4.0f,
                .drawBackground = true,
                .drawBorder     = true,
                .elevated       = false
            });

            const bool isPreviewing = (state.previewState == PreviewState::Previewing);
            const bool isPaused     = (state.previewState == PreviewState::Paused);
            if (aru::ui::button(ui, "Preview", aru::ui::ButtonDesc{.selected = isPreviewing, .tone = isPreviewing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
                static_cast<void>(startPreview(state));
            }
            if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{.selected = isPaused, .tone = isPaused ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
                pausePreview(state);
            }
            if (aru::ui::button(ui, "Stop", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
                static_cast<void>(stopPreview(state));
            }
            aru::ui::separatorVertical(ui, 18.0f);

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
            aru::ui::separatorVertical(ui, 18.0f);

            const bool linkPending = (state.pendingLinkFromNodeId != 0u);
            if (aru::ui::button(ui, "Link", aru::ui::ButtonDesc{
                    .selected = linkPending,
                    .tone     = linkPending ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default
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
                        if (edge.fromNodeId == state.selectedBehaviorNodeId) {
                            outgoing.push_back(edge);
                        }
                    }
                    for (const aru::engine::BehaviorEdge& edge : outgoing) {
                        static_cast<void>(disconnectBehaviorNodes(state, edge.fromNodeId, edge.toNodeId));
                    }
                }
            }
            if (aru::ui::button(ui, "Del").clicked) {
                if (state.selectedBehaviorNodeId != 0u) {
                    static_cast<void>(removeBehaviorNode(state, state.selectedBehaviorNodeId));
                }
            }
            aru::ui::endPanel(ui);

            const auto                            nodesSpan = state.scene.behaviorGraph().nodes();
            const auto                            edgesSpan = state.scene.behaviorGraph().edges();
            std::vector<aru::engine::BehaviorNode> nodesSnapshot(nodesSpan.begin(), nodesSpan.end());
            std::vector<aru::engine::BehaviorEdge> edgesSnapshot(edgesSpan.begin(), edgesSpan.end());

            auto findSnapshotPos = [&](uint32_t nodeId, aru::math::Vec2& outPos) noexcept -> bool {
                for (const aru::engine::BehaviorNode& n : nodesSnapshot) {
                    if (n.id == nodeId) {
                        outPos = n.editorPosition;
                        return true;
                    }
                }
                return false;
            };

            aru::ui::beginGraphCanvas(ui, "BehaviorCanvas");
            for (const aru::engine::BehaviorEdge& edge : edgesSnapshot) {
                aru::math::Vec2 fromOrigin{};
                aru::math::Vec2 toOrigin{};
                if (findSnapshotPos(edge.fromNodeId, fromOrigin) && findSnapshotPos(edge.toNodeId, toOrigin)) {
                    const aru::math::Vec2 fromPos{fromOrigin.x + nodeSize.x, fromOrigin.y + nodeSize.y * 0.5f};
                    const aru::math::Vec2 toPos{toOrigin.x, toOrigin.y + nodeSize.y * 0.5f};
                    aru::ui::graphEdge(ui, fromPos, toPos);
                }
            }

            for (const aru::engine::BehaviorNode& node : nodesSnapshot) {
                const bool        isTrigger  = aru::engine::isBehaviorTrigger(node.kind);
                const bool        isSelected = (state.selectedBehaviorNodeId == node.id);
                const std::string nodeIdStr  = std::format("bnode_{}", node.id);
                const std::string subtitle   = formatBehaviorNodeSubtitle(state.scene, node);
                aru::math::Vec2   pos        = node.editorPosition;

                aru::ui::GraphNodeDesc nodeDesc{};
                nodeDesc.subtitle             = subtitle;
                nodeDesc.useCustomHeaderColor = true;
                nodeDesc.hasInputPort         = !isTrigger;
                nodeDesc.hasOutputPort        = true;
                if (!node.enabled) {
                    nodeDesc.headerColor = theme.borderStrong;
                }
                else if (isTrigger) {
                    const bool isKeyTrigger = (node.kind == aru::engine::BehaviorNodeKind::OnKeyHeld) ||
                                              (node.kind == aru::engine::BehaviorNodeKind::OnKeyPressed);
                    nodeDesc.headerColor = isKeyTrigger ? theme.accentWarm : theme.accentSecondary;
                }
                else {
                    nodeDesc.headerColor = isSelected ? theme.accentPrimary : theme.accentMuted;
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
                        mutableNode->editorPosition = pos;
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
                nodeDesc.hasInputPort         = !isFirst;
                nodeDesc.hasOutputPort        = !isLast;
                if (!enabled) {
                    nodeDesc.headerColor = theme.borderStrong;
                }
                else if (isFirst) {
                    nodeDesc.headerColor = theme.accentSecondary;
                }
                else if (isLast) {
                    nodeDesc.headerColor = theme.accentWarm;
                }
                else {
                    nodeDesc.headerColor = theme.accentPrimary;
                }
                static_cast<void>(aru::ui::graphNode(ui, node.id, node.title, node.position, nodeSize, nodeDesc));
            }
            aru::ui::endGraphCanvas(ui);
        }

        void buildAssetList(aru::ui::handle::UiContext& ui) {
            aru::ui::label(ui, "shaders/mesh3d.slang    [Vertex + Fragment BDA]");
            aru::ui::label(ui, "shaders/grid3d.slang    [Infinite Floor Grid]");
            aru::ui::label(ui, "shaders/gizmo3d.slang   [Transform + Triad]");
            aru::ui::label(ui, "shaders/sprite2d.slang  [Instanced + Bindless]");
            aru::ui::label(ui, "shaders/triangle.slang  [Vertex + Fragment]");
            aru::ui::label(ui, "shaders/ui.slang        [SDF + Bindless]");
            aru::ui::label(ui, "editor://font_atlas     [TTF 512x512 / fallback]");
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
        state.runtimeGameRunning = false;
        state.sceneDirty         = false;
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
            .vulkanOnly = false,
            .clearColor = {0.09f, 0.09f, 0.13f, 1.0f}
        });
        state.grid3dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Grid3DPass",
            .kind       = aru::renderer::RenderPassKind::Scene3D,
            .enabled    = true,
            .vulkanOnly = false,
            .clearColor = {0.0f, 0.0f, 0.0f, 0.0f}
        });
        state.gizmo3dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Gizmo3DPass",
            .kind       = aru::renderer::RenderPassKind::Scene3D,
            .enabled    = true,
            .vulkanOnly = false,
            .clearColor = {0.0f, 0.0f, 0.0f, 0.0f}
        });
        state.sprite2dPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "Sprite2DPass",
            .kind       = aru::renderer::RenderPassKind::Scene2D,
            .enabled    = true,
            .vulkanOnly = false,
            .clearColor = {0.06f, 0.08f, 0.12f, 1.0f}
        });
        state.uiPassId = state.renderGraph.addPass(aru::renderer::RenderPassDesc{
            .name       = "UiComposite",
            .kind       = aru::renderer::RenderPassKind::UiOverlay,
            .enabled    = true,
            .vulkanOnly = false,
            .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}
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
                if (std::abs(existing.editorPosition.x - pos.x) < 175.0f &&
                    std::abs(existing.editorPosition.y - pos.y) < 72.0f) {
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
        node.editorPosition = pos;
        node.enabled        = true;
        if (kind == aru::engine::BehaviorNodeKind::OnKeyHeld) {
            node.key = aru::windowing::KeyCode::W;
        }
        else if (kind == aru::engine::BehaviorNodeKind::OnKeyPressed) {
            node.key = aru::windowing::KeyCode::Space;
        }
        else if (kind == aru::engine::BehaviorNodeKind::RotateEntity) {
            node.vecParam = {0.0f, 1.0f, 0.0f};
            node.scalarA  = 0.85f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::MoveEntity) {
            node.vecParam = {0.0f, 0.0f, -1.0f};
            node.scalarA  = 1.5f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::OrbitAround) {
            node.vecParam = {0.0f, 1.05f, 0.0f};
            node.scalarA  = 1.55f;
            node.scalarB  = 0.90f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::PulseScale) {
            node.scalarA = 1.0f;
            node.scalarB = 0.25f;
        }
        else if (kind == aru::engine::BehaviorNodeKind::SetColor) {
            node.colorParam = {1.0f, 0.55f, 0.20f, 1.0f};
        }

        if (!isTrigger && state.scene.isAlive(state.selectedEntity)) {
            node.targetEntityUid = state.scene.entityUid(state.selectedEntity);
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
            if (edge.fromNodeId == nodeId || edge.toNodeId == nodeId) {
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
        state.behaviorEdgeUndoRecords.push_back(BehaviorEdgeRecord{.edge = {.fromNodeId = fromNodeId, .toNodeId = toNodeId}});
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
        state.behaviorEdgeUndoRecords.push_back(BehaviorEdgeRecord{.edge = {.fromNodeId = fromNodeId, .toNodeId = toNodeId}});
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
            .meshKind  = kind,
            .color     = {0.86f, 0.90f, 0.98f, 1.0f},
            .rimColor  = {0.40f, 0.72f, 1.0f, 0.45f},
            .rimPower  = 3.0f,
            .visible   = true,
            .spinSpeed = 0.0f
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

    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats,
        uint64_t                    customSpriteTextureId
    ) {
        EditorBuildResult result{};

        // 1. Menu Bar (Row 1)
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
                    state.camera2D.rotationRadians = 0.0f;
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

        // 2. Grouped Toolbar (Row 2, 36px fixed)
        aru::ui::beginPanel(ui, "TopBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(36.0f),
            .padding        = aru::math::EdgeInsets::symmetric(6.0f, 2.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });
        const bool isCreator = (state.layerMode == EditorLayerMode::Creator);
        const bool isBuilder = (state.layerMode == EditorLayerMode::Builder);
        const bool isSystems = (state.layerMode == EditorLayerMode::Systems);
        if (aru::ui::button(ui, "Creator", aru::ui::ButtonDesc{.selected = isCreator, .tone = isCreator ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Creator));
        }
        if (aru::ui::button(ui, "Builder", aru::ui::ButtonDesc{.selected = isBuilder, .tone = isBuilder ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Builder));
        }
        if (aru::ui::button(ui, "Systems", aru::ui::ButtonDesc{.selected = isSystems, .tone = isSystems ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setLayerMode(state, EditorLayerMode::Systems));
        }
        aru::ui::separatorVertical(ui, 20.0f);

        const bool isPortable = (state.targetProfile == TargetBuildProfile::Portable);
        const bool isVulkan   = (state.targetProfile == TargetBuildProfile::DedicatedVulkan);
        if (aru::ui::button(ui, "Portable", aru::ui::ButtonDesc{.selected = isPortable, .tone = isPortable ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setTargetProfile(state, TargetBuildProfile::Portable));
        }
        if (aru::ui::button(ui, "Vulkan", aru::ui::ButtonDesc{.selected = isVulkan, .tone = isVulkan ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setTargetProfile(state, TargetBuildProfile::DedicatedVulkan));
        }
        aru::ui::separatorVertical(ui, 20.0f);

        constexpr std::array<std::string_view, 4> toolLabels{"Sel", "Mov", "Rot", "Scl"};
        for (uint32_t i = 0u; i < static_cast<uint32_t>(toolLabels.size()); ++i) {
            const bool toolActive = (state.activeTransformTool == i);
            if (aru::ui::button(ui, toolLabels[i], aru::ui::ButtonDesc{.selected = toolActive, .tone = toolActive ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
                state.activeTransformTool = i;
            }
        }
        aru::ui::separatorVertical(ui, 20.0f);

        if (!state.runtimeGameRunning) {
            if (aru::ui::button(ui, "Play Scene", aru::ui::ButtonDesc{.selected = true, .tone = aru::ui::ButtonTone::Primary}).clicked) {
                result.requestLaunchRuntime = true;
            }
        }
        else {
            if (aru::ui::button(ui, "Stop Game", aru::ui::ButtonDesc{.selected = true, .tone = aru::ui::ButtonTone::Secondary}).clicked) {
                result.requestStopRuntime = true;
            }
        }
        aru::ui::separatorVertical(ui, 20.0f);

        const bool isPreviewing = (state.previewState == PreviewState::Previewing);
        const bool isPaused     = (state.previewState == PreviewState::Paused);
        if (aru::ui::button(ui, "Preview", aru::ui::ButtonDesc{.selected = isPreviewing, .tone = isPreviewing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(startPreview(state));
        }
        if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{.selected = isPaused, .tone = isPaused ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
            pausePreview(state);
        }
        if (aru::ui::button(ui, "Stop", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(stopPreview(state));
        }
        if (aru::ui::button(ui, "Undo", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(state.commandHistory.undo());
        }
        if (aru::ui::button(ui, "Redo", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(state.commandHistory.redo());
        }
        aru::ui::spacer(ui);

        if (aru::ui::button(ui, "Theme", aru::ui::ButtonDesc{.selected = false, .tone = aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setDarkTheme(state, !state.darkTheme));
        }
        const aru::ui::UiRefreshMode refreshMode = ui.refreshMode();
        const bool                   isAuto      = (refreshMode == aru::ui::UiRefreshMode::Auto);
        const bool                   isPowerSave = (refreshMode == aru::ui::UiRefreshMode::PowerSaver);
        const bool                   isUncapped  = (refreshMode == aru::ui::UiRefreshMode::Uncapped);
        if (aru::ui::button(ui, "Auto", aru::ui::ButtonDesc{.selected = isAuto, .tone = isAuto ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::Auto);
        }
        if (aru::ui::button(ui, "60Hz", aru::ui::ButtonDesc{.selected = isPowerSave, .tone = isPowerSave ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::PowerSaver);
        }
        if (aru::ui::button(ui, "Uncapped", aru::ui::ButtonDesc{.selected = isUncapped, .tone = isUncapped ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            ui.setRefreshMode(aru::ui::UiRefreshMode::Uncapped);
        }
        aru::ui::endPanel(ui);

        // 3. Middle Area (Left Panel | Splitter | Center Viewport Column | Splitter | Right Inspector)
        const float leftRatio  = aru::math::clamp(state.leftSplitRatio, 0.12f, 0.40f);
        const float rightRatio = aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f);
        const float rightFrac  = aru::math::clamp(1.0f - rightRatio, 0.12f, 0.45f);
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

        // Left Panel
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

        if (state.layerMode == EditorLayerMode::Systems) {
            aru::ui::label(ui, "Passes & Resources");
            static_cast<void>(aru::ui::searchBox(ui, "SceneSearch", "Search passes...", state.sceneSearchFilter));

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
                        .alignLeft = true
                    }).clicked) {
                    state.selectedPassIndex = i;
                }
                if (aru::ui::button(ui, pass.enabled ? "[o]" : "[-]", aru::ui::ButtonDesc{
                        .selected  = false,
                        .tone      = aru::ui::ButtonTone::Ghost,
                        .width     = aru::ui::SizeSpec::fixed(32.0f),
                        .alignLeft = true
                    }).clicked) {
                    static_cast<void>(setPassEnabled(state, pass.id, !pass.enabled));
                }
                aru::ui::endPanel(ui);
                ui.popId();
            }
            aru::ui::spacer(ui, aru::ui::SizeSpec::fixed(1.0f), aru::ui::SizeSpec::fill());
            aru::ui::label(ui, std::format("Selected idx: {}", state.selectedPassIndex));
        }
        else {
            aru::ui::label(ui, (state.layerMode == EditorLayerMode::Creator) ? "Objects / Scene" : "Hierarchy");

            aru::ui::beginPanel(ui, "EntityActions", aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fill(),
                .height         = aru::ui::SizeSpec::fixed(28.0f),
                .padding        = {},
                .gap            = 4.0f,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            if (aru::ui::button(ui, "+Cube", aru::ui::ButtonDesc{.width = aru::ui::SizeSpec::fill()}).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Cube));
            }
            if (aru::ui::button(ui, "+Pyr", aru::ui::ButtonDesc{.width = aru::ui::SizeSpec::fill()}).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Pyramid));
            }
            if (aru::ui::button(ui, "+Sph", aru::ui::ButtonDesc{.width = aru::ui::SizeSpec::fill()}).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Sphere));
            }
            if (aru::ui::button(ui, "Del", aru::ui::ButtonDesc{.width = aru::ui::SizeSpec::fill()}).clicked) {
                if (state.scene.isAlive(state.selectedEntity)) {
                    static_cast<void>(deleteEntity(state, state.selectedEntity));
                }
            }
            aru::ui::endPanel(ui);

            static_cast<void>(aru::ui::searchBox(ui, "SceneSearch", "Search scene...", state.sceneSearchFilter));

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
                        .alignLeft = true
                    }).clicked) {
                    state.selectedEntity = entity;
                }
                if (hasRenderable) {
                    if (aru::ui::button(ui, visible ? "[o]" : "[-]", aru::ui::ButtonDesc{
                            .selected  = false,
                            .tone      = aru::ui::ButtonTone::Ghost,
                            .width     = aru::ui::SizeSpec::fixed(32.0f),
                            .alignLeft = true
                        }).clicked) {
                        static_cast<void>(setEntityVisible(state, entity, !visible));
                    }
                }
                aru::ui::endPanel(ui);
                ui.popId();
            }
            aru::ui::spacer(ui, aru::ui::SizeSpec::fixed(1.0f), aru::ui::SizeSpec::fill());
            aru::ui::label(ui, std::format("Entities: {}", state.scene.entityCount()));
        }
        aru::ui::endPanel(ui);

        static_cast<void>(aru::ui::splitter(ui, "LeftSplitter", aru::ui::LayoutDirection::Row, state.leftSplitRatio, 0.12f, 0.40f));

        // Center Viewport Column (Slim Header + Viewport Slot)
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
        aru::ui::beginPanel(ui, "ViewportHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(26.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 3.0f),
            .gap            = 8.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false
        });
        const bool is3D = (state.viewportDimension == ViewportDimension::Mode3D);
        const bool is2D = (state.viewportDimension == ViewportDimension::Mode2D);
        if (aru::ui::button(ui, "3D", aru::ui::ButtonDesc{.selected = is3D, .tone = is3D ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setViewportDimension(state, ViewportDimension::Mode3D));
        }
        if (aru::ui::button(ui, "2D", aru::ui::ButtonDesc{.selected = is2D, .tone = is2D ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setViewportDimension(state, ViewportDimension::Mode2D));
        }
        const std::string_view dirtySuffix = state.sceneDirty ? "*" : "";
        if (is3D) {
            aru::ui::label(
                ui,
                std::format(
                    "[{}] {}{} | Perspective | Lit | {} | Grid [{}] | Gizmo [{}] | Dist: {:.1f}m",
                    previewStateName(state.previewState),
                    state.sceneName,
                    dirtySuffix,
                    state.wireframePipeline ? "Wire" : "Shaded",
                    state.gridEnabled ? "On" : "Off",
                    state.gizmoEnabled ? "On" : "Off",
                    state.camera3D.safeDistance()
                )
            );
        }
        else {
            aru::ui::label(
                ui,
                std::format(
                    "[{}] {}{} | Ortho | Zoom: {:.2f}x | Sprites: {}",
                    previewStateName(state.previewState),
                    state.sceneName,
                    dirtySuffix,
                    state.camera2D.safeZoom(),
                    state.spriteCountTarget
                )
            );
        }
        aru::ui::endPanel(ui);

        result.viewport = aru::ui::viewportSlot(ui, "MainViewport", viewportTextureId, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fill());
        aru::ui::endPanel(ui);

        static_cast<void>(aru::ui::splitter(ui, "RightSplitter", aru::ui::LayoutDirection::Row, state.rightSplitRatio, 0.55f, 0.88f));

        // Right Inspector Panel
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
        aru::ui::label(ui, "Properties");
        constexpr std::array<std::string_view, 2> inspectorTabs{"Inspector", "Overrides"};
        static_cast<void>(aru::ui::tabBar(ui, "InspectorTabs", inspectorTabs, state.inspectorTabIndex));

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
                        if (aru::ui::sliderFloatRow(ui, "Rot Y", edited.rotationEuler.y, -3.14159f, 3.14159f, std::format("{:.2f}", edited.rotationEuler.y))) {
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
                    aru::ui::label(ui, std::format("Mesh: {}", aru::engine::primitiveMeshKindName(mesh->meshKind)));
                    if (aru::ui::collapsingHeader(ui, "Material", state.secMaterialOpen)) {
                        ui.pushId("MaterialSection");
                        const aru::math::Vec4 oldColor    = mesh->color;
                        const aru::math::Vec4 oldRimColor = mesh->rimColor;
                        const float           oldRimPower = mesh->rimPower;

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
                                .height         = aru::ui::SizeSpec::fixed(26.0f),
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
                        const aru::engine::EntityId target     = state.scene.findEntityByUid(oldNode.targetEntityUid);
                        const std::string_view      targetName = target.isValid() ? entityDisplayName(state.scene, target) : std::string_view{"<none>"};
                        aru::ui::label(ui, std::format("Target: {}", targetName));
                        if (aru::ui::button(ui, "Bind Selected").clicked) {
                            if (state.scene.isAlive(state.selectedEntity)) {
                                edited.targetEntityUid = state.scene.entityUid(state.selectedEntity);
                                changed                = true;
                            }
                        }
                        if (aru::ui::sliderFloatRow(ui, "Param A", edited.scalarA, -4.0f, 4.0f, std::format("{:.2f}", edited.scalarA))) {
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
                aru::ui::label(ui, std::format("Camera3D Dist: {:.1f}m", state.camera3D.safeDistance()));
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
                aru::ui::label(ui, std::format("Camera2D Zoom: {:.2f}x", state.camera2D.safeZoom()));
            }

            if (state.layerMode == EditorLayerMode::Systems) {
                if (aru::ui::collapsingHeader(ui, "Graphics Pass", state.secGraphicsOpen)) {
                    const auto passes = state.renderGraph.passes();
                    if (!passes.empty()) {
                        const size_t                         safeIdx = (state.selectedPassIndex < passes.size()) ? static_cast<size_t>(state.selectedPassIndex) : 0u;
                        const aru::renderer::RenderPassInfo& pass    = passes[safeIdx];
                        aru::ui::label(ui, std::format("Pass: {}", pass.name));
                        aru::ui::label(ui, std::format("Kind: {}", aru::renderer::renderPassKindName(pass.kind)));
                        aru::ui::label(ui, std::format("Draws: {}  Prims: {}", pass.drawCalls, pass.primitives));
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
                        aru::ui::label(ui, "[Vulkan-only] Line fill");
                    }
                    else {
                        aru::ui::label(ui, "[Vulkan Active]");
                    }
                }
            }

            aru::ui::label(ui, std::format("Undo: {}  Redo: {}", state.commandHistory.undoCount(), state.commandHistory.redoCount()));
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
            aru::ui::label(ui, std::format("Scene: {}", state.activeScenePath));
            aru::ui::label(ui, std::format("Hidden Entities: {}", hiddenCount));
            aru::ui::label(ui, std::format("Viewport Grid: {}", state.gridEnabled ? "On" : "Off"));
            aru::ui::label(ui, std::format("Viewport Gizmo: {}", state.gizmoEnabled ? "On" : "Off"));
        }
        aru::ui::endPanel(ui);

        aru::ui::endPanel(ui);

        // 4. Horizontal Splitter + Bottom Dock
        static_cast<void>(aru::ui::splitter(ui, "BottomSplitter", aru::ui::LayoutDirection::Column, state.bottomSplitRatio, 0.35f, 0.85f));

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
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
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
                aru::ui::separatorVertical(ui, 18.0f);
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
                aru::ui::separatorVertical(ui, 18.0f);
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
                aru::ui::label(
                    ui,
                    std::format(
                        "{}x{} | Tool: {} | {} | Export: {}",
                        canvas.width,
                        canvas.height,
                        canvas.eraserMode ? "Erase" : SpritePixelCanvas::paletteName(canvas.selectedColorIndex),
                        canvas.mirrorX ? "MirrorX" : "Single",
                        state.spriteExportPath
                    )
                );
                for (size_t row = 0u; row < 2u; ++row) {
                    const std::string rowId = std::format("SpritePalRow{}", row);
                    aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                        .direction      = aru::ui::LayoutDirection::Row,
                        .width          = aru::ui::SizeSpec::fill(),
                        .height         = aru::ui::SizeSpec::fixed(28.0f),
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
                constexpr size_t maxVisibleLogs = 8u;
                const size_t     startIdx       = (state.consoleLogs.size() > maxVisibleLogs) ? (state.consoleLogs.size() - maxVisibleLogs) : 0u;
                for (size_t i = startIdx; i < state.consoleLogs.size(); ++i) {
                    aru::ui::label(ui, state.consoleLogs[i]);
                }
            }
            else if (state.bottomTabIndex == 1u) {
                aru::ui::beginPanel(ui, "ShaderActions", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap            = 6.0f,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                if (aru::ui::button(ui, "Reload Shaders", aru::ui::ButtonDesc{
                        .selected = true,
                        .tone     = aru::ui::ButtonTone::Primary
                    }).clicked) {
                    result.requestReloadShaders = true;
                }
                static_cast<void>(aru::ui::toggle(ui, "Auto-Watch", state.autoWatchShaders));
                aru::ui::endPanel(ui);

                for (const ShaderHotReloadEntry& entry : state.shaderStatuses) {
                    if (entry.ok) {
                        aru::ui::label(ui, std::format("[OK] {} | {} | reloads: {}", entry.name, entry.status, entry.reloadCount));
                    }
                    else {
                        aru::ui::label(ui, std::format("[ERR] {} | reloads: {} | {}", entry.name, entry.reloadCount, entry.lastDiagnostic));
                    }
                }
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
                aru::ui::label(ui, std::format("Allocations: {}", stats.allocationCount));
                aru::ui::label(ui, std::format("VRAM: {:.2f} MB ({} B)", vramMb, stats.vramAllocatedBytes));
                aru::ui::label(ui, std::format("Validation Errors: {}  Warnings: {}", stats.validationErrors, stats.validationWarnings));
                aru::ui::label(ui, std::format("Draw Commands: {}  Layout Nodes: {}", stats.drawCommands, stats.layoutNodes));
            }
        }

        aru::ui::endPanel(ui);

        // 5. Status Bar (24px fixed)
        aru::ui::beginPanel(ui, "StatusBar", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 2.0f),
            .gap            = 16.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = true
        });
        aru::ui::label(ui, std::format("Mode: {}", editorLayerModeName(state.layerMode)));
        aru::ui::label(ui, std::format("Profile: {}", targetBuildProfileName(state.targetProfile)));
        aru::ui::label(ui, std::format("Hint: {}", refreshHintName(stats.lastHint)));
        aru::ui::label(ui, std::format("FPS: {:.1f}", stats.fps));
        aru::ui::label(ui, std::format("GPU Draws: {}", stats.gpuDrawCalls));
        aru::ui::label(ui, std::format("UI Prims: {}", stats.drawCommands));
        aru::ui::label(ui, std::format("ValErr: {}", stats.validationErrors));
        aru::ui::endPanel(ui);

        // Keep active UI theme synchronized with state (covers button clicks, Undo/Redo, and external calls).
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
