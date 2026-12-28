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

module aru.editor;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :Types;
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

        void clearUndoState(EditorWorkspaceState& state) noexcept {
            state.commandHistory.clear();
            state.transformUndoRecords.clear();
            state.visibilityUndoRecords.clear();
            state.entityUndoRecords.clear();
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

        [[nodiscard]] aru::base::Result<void> applyPlaying(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid playing command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.playing               = data->newValue;
            appendConsoleLog(state, state.playing ? "[Editor] Playback: Playing" : "[Editor] Playback: Paused");
            return {};
        }

        [[nodiscard]] aru::base::Result<void> undoPlaying(void* userState, const aru::ui::CommandPayload& payload) {
            const auto stateRes = validateState<bool>(userState);
            if (!stateRes.has_value()) {
                return std::unexpected(stateRes.error());
            }
            const auto data = aru::ui::unpackCommandPayload<ValueTransition<bool>>(payload);
            if (!data.has_value()) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid playing command payload.");
            }
            EditorWorkspaceState& state = *stateRes.value();
            state.playing               = data->oldValue;
            appendConsoleLog(state, state.playing ? "[Undo] Playback: Playing" : "[Undo] Playback: Paused");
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
            appendConsoleLog(state, std::format("[Undo] Visible '{}' -> {}", entityDisplayName(state.scene, target), rec.oldVisible ? "ON" : "OFF"));
            return {};
        }

        void buildNodeChain(
            aru::ui::handle::UiContext&   ui,
            std::string_view              canvasId,
            std::vector<EditorGraphNode>& nodes
        ) {
            constexpr aru::math::Vec2  nodeSize{160.0f, 64.0f};
            const aru::ui::ThemeTokens theme = ui.theme();
            aru::ui::beginGraphCanvas(ui, canvasId);
            for (size_t i = 0u; i + 1u < nodes.size(); ++i) {
                const aru::math::Vec2 fromPos{nodes[i].position.x + nodeSize.x, nodes[i].position.y + nodeSize.y * 0.5f};
                const aru::math::Vec2 toPos{nodes[i + 1u].position.x, nodes[i + 1u].position.y + nodeSize.y * 0.5f};
                aru::ui::graphEdge(ui, fromPos, toPos);
            }
            for (size_t i = 0u; i < nodes.size(); ++i) {
                EditorGraphNode& node = nodes[i];
                const bool       isFirst = (i == 0u);
                const bool       isLast  = (i + 1u == nodes.size());

                aru::ui::GraphNodeDesc nodeDesc{};
                nodeDesc.useCustomHeaderColor = true;
                nodeDesc.hasInputPort         = !isFirst;
                nodeDesc.hasOutputPort        = !isLast;
                if (isFirst) {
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
        const std::array<aru::ui::CommandHandler, 13> handlers{
            aru::ui::CommandHandler{.typeId = cmdSetLayerMode, .apply = &applyLayerMode, .undo = &undoLayerMode, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTargetProfile, .apply = &applyTargetProfile, .undo = &undoTargetProfile, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetPlaying, .apply = &applyPlaying, .undo = &undoPlaying, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleSpeed, .apply = &applyTriangleSpeed, .undo = &undoTriangleSpeed, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetTriangleScale, .apply = &applyTriangleScale, .undo = &undoTriangleScale, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetDarkTheme, .apply = &applyDarkTheme, .undo = &undoDarkTheme, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetWireframe, .apply = &applyWireframe, .undo = &undoWireframe, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetPassEnabled, .apply = &applyPassEnabled, .undo = &undoPassEnabled, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetViewportDimension, .apply = &applyViewportDimension, .undo = &undoViewportDimension, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdAddEntity, .apply = &applyAddEntity, .undo = &undoAddEntity, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdDeleteEntity, .apply = &applyDeleteEntity, .undo = &undoDeleteEntity, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetEntityTransform, .apply = &applySetEntityTransform, .undo = &undoSetEntityTransform, .userState = &state},
            aru::ui::CommandHandler{.typeId = cmdSetEntityVisible, .apply = &applySetEntityVisible, .undo = &undoSetEntityVisible, .userState = &state}
        };

        for (const aru::ui::CommandHandler& handler : handlers) {
            if (const auto res = state.commandHistory.registerHandler(handler); !res.has_value()) {
                return res;
            }
        }

        clearUndoState(state);
        resetGizmoDragState(state);
        state.stepClock.reset();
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

        state.behaviorNodes.clear();
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_play", .title = "When: Play", .position = {24.0f, 14.0f}});
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_rotate", .title = "Rotate Pyramid", .position = {244.0f, 10.0f}});
        state.behaviorNodes.push_back(EditorGraphNode{.id = "behavior_tint", .title = "Tint RGB", .position = {464.0f, 20.0f}});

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

    aru::base::Result<void> setPlaying(EditorWorkspaceState& state, bool playing) {
        if (state.playing == playing) {
            return {};
        }
        const ValueTransition<bool> transition{.oldValue = state.playing, .newValue = playing};
        return state.commandHistory.execute(aru::ui::Command{
            .typeId  = cmdSetPlaying,
            .label   = "SetPlaying",
            .payload = aru::ui::packCommandPayload(transition)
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
        selectPreferredEntity(state);
        appendConsoleLog(state, std::format("[Editor] Loaded scene -> {} ({} entities)", targetPath, state.scene.entityCount()));
        return {};
    }

    EditorBuildResult buildEditorWorkspace(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        uint64_t                    viewportTextureId,
        const EditorFrameStats&     stats
    ) {
        EditorBuildResult result{};

        // 1. Menu Bar (Row 1)
        aru::ui::beginMenuBar(ui, "MainMenuBar");
        if (aru::ui::beginMenu(ui, "File")) {
            if (aru::ui::menuItem(ui, "New Scene")) {
                clearUndoState(state);
                resetGizmoDragState(state);
                state.stepClock.reset();
                aru::engine::seedDefaultShowcaseScene(state.scene);
                state.sceneName     = "Default Showcase";
                state.triangleSpeed = 1.0f;
                state.triangleScale = 1.0f;
                state.playing       = true;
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
            if (aru::ui::menuItem(ui, "Play / Pause", "Space")) {
                static_cast<void>(setPlaying(state, !state.playing));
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
            if (aru::ui::menuItem(ui, "Reload Shaders (Stub)")) {
                appendConsoleLog(state, "[Assets] Shader reload requested (stub)");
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
                appendConsoleLog(state, "[Help] Arunimesta Engine — Editor Phase 7A");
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

        if (aru::ui::button(ui, "Play", aru::ui::ButtonDesc{.selected = state.playing, .tone = state.playing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setPlaying(state, true));
        }
        if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{.selected = !state.playing, .tone = (!state.playing) ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default}).clicked) {
            static_cast<void>(setPlaying(state, false));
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
        if (is3D) {
            aru::ui::label(
                ui,
                std::format(
                    "Perspective | Lit | {} | Grid [{}] | Gizmo [{}] | Dist: {:.1f}m",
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
                    "Ortho | Zoom: {:.2f}x | Sprites: {}",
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
                bool playingToggle = state.playing;
                if (aru::ui::toggle(ui, "Playing", playingToggle)) {
                    static_cast<void>(setPlaying(state, playingToggle));
                }
                static_cast<void>(aru::ui::sliderFloatRow(ui, "Speed", state.triangleSpeed, 0.0f, 3.0f, std::format("{:.2f}x", state.triangleSpeed)));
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
                }
                if (aru::engine::LightComponent* light = state.scene.lights().get(state.selectedEntity)) {
                    static_cast<void>(aru::ui::sliderFloatRow(ui, "Intensity", light->intensity, 0.0f, 4.0f, std::format("{:.2f}", light->intensity)));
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
                buildNodeChain(ui, "BehaviorCanvas", state.behaviorNodes);
            }
            else if (state.bottomTabIndex == 1u) {
                buildAssetList(ui);
            }
            else {
                aru::ui::label(ui, "Sprite Micro-Editor (8x8 / 16x16 grid queued)");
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
                aru::ui::label(ui, "shaders/mesh3d.slang    [Vertex + Fragment BDA]");
                aru::ui::label(ui, "shaders/grid3d.slang    [Infinite Floor Grid]");
                aru::ui::label(ui, "shaders/gizmo3d.slang   [Transform + Triad]");
                aru::ui::label(ui, "shaders/sprite2d.slang  [Instanced + Bindless]");
                aru::ui::label(ui, "shaders/triangle.slang  [Vertex + Fragment]");
                aru::ui::label(ui, "shaders/ui.slang        [SDF + Bindless]");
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
