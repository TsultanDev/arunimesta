#include "test_harness.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

import aru.editor;
import aru.renderer;
import aru.engine;
import aru.ui;
import aru.core;

namespace {
    namespace ed     = aru::editor;
    namespace ui     = aru::ui;
    namespace engine = aru::engine;
    namespace r2d    = aru::render2d;
    namespace r3d    = aru::render3d;
    namespace math   = aru::math;

    [[nodiscard]] bool approxEq(float a, float b, float eps = 1e-3f) noexcept {
        return std::fabs(a - b) <= eps;
    }

    [[nodiscard]] std::string makeTempArucsnPath(std::string_view tag) {
        const char* tempEnv = std::getenv("TEMP");
        if (tempEnv == nullptr || tempEnv[0] == '\0') {
            tempEnv = std::getenv("TMP");
        }
        if (tempEnv == nullptr || tempEnv[0] == '\0') {
            return {};
        }

        const auto     stamp = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const uint64_t salt  = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&stamp));
        std::string    path{tempEnv};
        if (path.back() != '\\' && path.back() != '/') {
            path.push_back('\\');
        }
        path.append("aru_qa_ed_");
        path.append(tag);
        path.push_back('_');
        path.append(std::to_string(stamp));
        path.push_back('_');
        path.append(std::to_string(salt));
        path.append(".arucsn");
        return path;
    }

    struct TempFileGuard {
        std::string path{};

        ~TempFileGuard() noexcept {
            if (!path.empty()) {
                std::remove(path.c_str());
            }
        }
    };

    [[nodiscard]] math::Vec2 projectWorldToViewportPixel(const r3d::Camera3D& camera, const math::Vec3& worldPos) noexcept {
        const math::Vec4 clip = camera.viewProjectionMatrix() * math::Vec4{worldPos.x, worldPos.y, worldPos.z, 1.0f};
        const float      invW = (std::fabs(clip.w) > 1e-6f) ? (1.0f / clip.w) : 0.0f;
        const float      ndcX = clip.x * invW;
        const float      ndcY = clip.y * invW;
        const float      w    = std::max(camera.viewport_size.x, 1.0f);
        const float      h    = std::max(camera.viewport_size.y, 1.0f);
        // projectionMatrix() uses Vulkan Y-flip (+Y view -> -Y NDC), matching top-down pixel Y directly.
        return {(ndcX + 1.0f) * 0.5f * w, (ndcY + 1.0f) * 0.5f * h};
    }

    [[nodiscard]] bool hasViewportTextureCommand(const ui::handle::UiContext& uiCtx, uint64_t expectedTextureId) noexcept {
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::ViewportTexture && cmd.resourceHandleId == expectedTextureId) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] size_t countDrawCommandsOfKind(const ui::handle::UiContext& uiCtx, ui::DrawPrimitiveKind kind) noexcept {
        size_t count = 0u;
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == kind) {
                ++count;
            }
        }
        return count;
    }

    [[nodiscard]] bool hasTextContaining(const ui::handle::UiContext& uiCtx, std::string_view needle) noexcept {
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph) {
                if (uiCtx.commandText(cmd).find(needle) != std::string_view::npos) {
                    return true;
                }
            }
        }
        return false;
    }

    [[nodiscard]] bool hasExactTextInRect(const ui::handle::UiContext& uiCtx, std::string_view text, const math::Rect& rect) noexcept {
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph &&
                uiCtx.commandText(cmd) == text &&
                rect.contains(cmd.bounds.center())) {
                return true;
            }
        }
        return false;
    }
}

static_assert(!std::is_polymorphic_v<ed::EditorWorkspaceState>);
static_assert(!std::is_polymorphic_v<ed::EditorFrameStats>);
static_assert(!std::is_polymorphic_v<ed::EditorGraphNode>);
static_assert(!std::is_polymorphic_v<ed::EditorBuildResult>);
static_assert(!std::is_polymorphic_v<ed::ViewportDimension>);
static_assert(!std::is_polymorphic_v<ed::PreviewState>);
static_assert(!std::is_polymorphic_v<ed::GizmoAxis>);

ARU_TEST("editor.initEditorWorkspace and CommandHistory Undo/Redo") {
    ed::EditorWorkspaceState state{};
    const auto               initRes = ed::initEditorWorkspace(state);
    ARU_EXPECT(initRes.has_value());
    if (!initRes.has_value()) {
        return;
    }

    // Verify initial state, seeded ECS showcase scene, and node graphs
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Creator);
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::Portable);
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode3D);
    ARU_EXPECT(state.darkTheme);
    ARU_EXPECT_EQ(state.previewState, ed::PreviewState::Editing);
    ARU_EXPECT(!state.sceneDirty);
    ARU_EXPECT(!state.wireframePipeline);
    ARU_EXPECT(state.gizmoEnabled);
    ARU_EXPECT(state.gridEnabled);
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(6u));
    const engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramid.isValid());
    ARU_EXPECT_EQ(state.selectedEntity, pyramid);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));
    ARU_EXPECT_EQ(state.renderGraphNodes.size(), static_cast<size_t>(5u));
    ARU_EXPECT_EQ(state.renderGraph.passCount(), static_cast<size_t>(5u));
    const auto* pScene3d  = state.renderGraph.findPassByName("Scene3DPass");
    const auto* pGrid3d   = state.renderGraph.findPassByName("Grid3DPass");
    const auto* pGizmo3d  = state.renderGraph.findPassByName("Gizmo3DPass");
    const auto* pSprite2d = state.renderGraph.findPassByName("Sprite2DPass");
    const auto* pUi       = state.renderGraph.findPassByName("UiComposite");
    ARU_EXPECT(pScene3d != nullptr && pScene3d->id == state.scene3dPassId && pScene3d->enabled);
    ARU_EXPECT(pGrid3d != nullptr && pGrid3d->id == state.grid3dPassId && pGrid3d->enabled);
    ARU_EXPECT(pGizmo3d != nullptr && pGizmo3d->id == state.gizmo3dPassId && pGizmo3d->enabled);
    ARU_EXPECT(pSprite2d != nullptr && pSprite2d->id == state.sprite2dPassId && pSprite2d->enabled);
    ARU_EXPECT(pUi != nullptr && pUi->id == state.uiPassId && pUi->enabled);
    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(0u));

    // Dispatch sequence of commands
    ARU_EXPECT(ed::setLayerMode(state, ed::EditorLayerMode::Builder).has_value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Builder);

    ARU_EXPECT(ed::setLayerMode(state, ed::EditorLayerMode::Systems).has_value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Systems);

    ARU_EXPECT(ed::setTargetProfile(state, ed::TargetBuildProfile::DedicatedVulkan).has_value());
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::DedicatedVulkan);

    ARU_EXPECT(ed::setDarkTheme(state, false).has_value());
    ARU_EXPECT(!state.darkTheme);

    ARU_EXPECT(ed::setWireframe(state, true).has_value());
    ARU_EXPECT(state.wireframePipeline);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(5u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(0u));

    // Undo step by step and verify exact state restoration
    const auto u1 = state.commandHistory.undo();
    ARU_EXPECT(u1.has_value() && u1.value());
    ARU_EXPECT(!state.wireframePipeline);

    const auto u2 = state.commandHistory.undo();
    ARU_EXPECT(u2.has_value() && u2.value());
    ARU_EXPECT(state.darkTheme);

    const auto u3 = state.commandHistory.undo();
    ARU_EXPECT(u3.has_value() && u3.value());
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::Portable);

    const auto u4 = state.commandHistory.undo();
    ARU_EXPECT(u4.has_value() && u4.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Builder);

    const auto u5 = state.commandHistory.undo();
    ARU_EXPECT(u5.has_value() && u5.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Creator);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(5u));
    const auto uExtra = state.commandHistory.undo();
    ARU_EXPECT(uExtra.has_value() && !uExtra.value());

    // Redo step by step and verify state reapplies cleanly
    const auto r1 = state.commandHistory.redo();
    ARU_EXPECT(r1.has_value() && r1.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Builder);

    const auto r2 = state.commandHistory.redo();
    ARU_EXPECT(r2.has_value() && r2.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Systems);

    const auto r3 = state.commandHistory.redo();
    ARU_EXPECT(r3.has_value() && r3.value());
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::DedicatedVulkan);

    const auto r4 = state.commandHistory.redo();
    ARU_EXPECT(r4.has_value() && r4.value());
    ARU_EXPECT(!state.darkTheme);

    const auto r5 = state.commandHistory.redo();
    ARU_EXPECT(r5.has_value() && r5.value());
    ARU_EXPECT(state.wireframePipeline);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(5u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(0u));
    const auto rExtra = state.commandHistory.redo();
    ARU_EXPECT(rExtra.has_value() && !rExtra.value());

    // RenderGraph pass enable/disable via CommandHistory Undo/Redo
    const auto invalidPassRes = ed::setPassEnabled(state, aru::renderer::invalid_render_pass_id, false);
    ARU_EXPECT(!invalidPassRes.has_value());
    if (!invalidPassRes.has_value()) {
        ARU_EXPECT_EQ(invalidPassRes.error().code, aru::base::ErrorCode::InvalidHandle);
    }

    ARU_EXPECT(ed::setPassEnabled(state, state.sprite2dPassId, false).has_value());
    const auto* pAfterDisable = state.renderGraph.findPass(state.sprite2dPassId);
    ARU_EXPECT(pAfterDisable != nullptr && !pAfterDisable->enabled);

    const auto uPass = state.commandHistory.undo();
    ARU_EXPECT(uPass.has_value() && uPass.value());
    const auto* pAfterUndo = state.renderGraph.findPass(state.sprite2dPassId);
    ARU_EXPECT(pAfterUndo != nullptr && pAfterUndo->enabled);

    const auto rPass = state.commandHistory.redo();
    ARU_EXPECT(rPass.has_value() && rPass.value());
    const auto* pAfterRedo = state.renderGraph.findPass(state.sprite2dPassId);
    ARU_EXPECT(pAfterRedo != nullptr && !pAfterRedo->enabled);

    // Viewport dimension (Mode3D -> Mode2D) Undo/Redo
    ARU_EXPECT(ed::setViewportDimension(state, ed::ViewportDimension::Mode2D).has_value());
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode2D);
    const auto uDim = state.commandHistory.undo();
    ARU_EXPECT(uDim.has_value() && uDim.value());
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode3D);
    const auto rDim = state.commandHistory.redo();
    ARU_EXPECT(rDim.has_value() && rDim.value());
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode2D);

    // Pass enable/disable synchronization with gridEnabled and gizmoEnabled (+ Undo/Redo)
    ARU_EXPECT(ed::setPassEnabled(state, state.grid3dPassId, false).has_value());
    ARU_EXPECT(!state.gridEnabled);
    const auto* pGridOff = state.renderGraph.findPass(state.grid3dPassId);
    ARU_EXPECT(pGridOff != nullptr && !pGridOff->enabled);
    const auto uGrid = state.commandHistory.undo();
    ARU_EXPECT(uGrid.has_value() && uGrid.value());
    ARU_EXPECT(state.gridEnabled);
    const auto* pGridOn = state.renderGraph.findPass(state.grid3dPassId);
    ARU_EXPECT(pGridOn != nullptr && pGridOn->enabled);

    ARU_EXPECT(ed::setPassEnabled(state, state.gizmo3dPassId, false).has_value());
    ARU_EXPECT(!state.gizmoEnabled);
    const auto* pGizmoOff = state.renderGraph.findPass(state.gizmo3dPassId);
    ARU_EXPECT(pGizmoOff != nullptr && !pGizmoOff->enabled);
    const auto uGizmo = state.commandHistory.undo();
    ARU_EXPECT(uGizmo.has_value() && uGizmo.value());
    ARU_EXPECT(state.gizmoEnabled);
    const auto* pGizmoOn = state.renderGraph.findPass(state.gizmo3dPassId);
    ARU_EXPECT(pGizmoOn != nullptr && pGizmoOn->enabled);
}

ARU_TEST("editor.ECS entity mutations Undo/Redo and scene persistence") {
    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    const engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramid.isValid());

    // Invalid handles are rejected cleanly.
    const auto badDel = ed::deleteEntity(state, engine::EntityId{});
    ARU_EXPECT(!badDel.has_value() && badDel.error().code == aru::base::ErrorCode::InvalidHandle);
    const auto badTr = ed::setEntityTransform(state, engine::EntityId{}, {}, engine::TransformComponent{.position = {1.0f, 0.0f, 0.0f}});
    ARU_EXPECT(!badTr.has_value() && badTr.error().code == aru::base::ErrorCode::InvalidHandle);
    const auto badVis = ed::setEntityVisible(state, engine::EntityId{}, false);
    ARU_EXPECT(!badVis.has_value() && badVis.error().code == aru::base::ErrorCode::InvalidHandle);

    // 1. Add Cube primitive
    ARU_EXPECT(ed::addPrimitiveEntity(state, engine::PrimitiveMeshKind::Cube).has_value());
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(7u));
    const engine::EntityId added    = state.selectedEntity;
    const uint64_t         addedUid = state.scene.entityUid(added);
    ARU_EXPECT(state.scene.isAlive(added) && addedUid != 0u);
    const auto* initialTrPtr = state.scene.transforms().get(added);
    ARU_EXPECT(initialTrPtr != nullptr);
    if (initialTrPtr == nullptr) {
        return;
    }
    const engine::TransformComponent initialTr = *initialTrPtr;
    engine::TransformComponent       movedTr   = initialTr;
    movedTr.position                           = {2.5f, 1.5f, -1.0f};
    movedTr.rotation_euler                      = {0.0f, 0.75f, 0.0f};

    // 2. Transform entity
    ARU_EXPECT(ed::setEntityTransform(state, added, initialTr, movedTr).has_value());
    ARU_EXPECT(approxEq(state.scene.transforms().get(added)->position.x, 2.5f));
    ARU_EXPECT(approxEq(state.scene.transforms().get(added)->position.y, 1.5f));
    ARU_EXPECT(approxEq(state.scene.transforms().get(added)->position.z, -1.0f));

    // 3. Hide entity
    ARU_EXPECT(ed::setEntityVisible(state, added, false).has_value());
    ARU_EXPECT(!state.scene.meshRenderers().get(added)->visible);

    // Save active scene before deletion into %TEMP%
    TempFileGuard tempFile{.path = makeTempArucsnPath("workspace_io")};
    ARU_EXPECT(!tempFile.path.empty());
    if (!tempFile.path.empty()) {
        ARU_EXPECT(ed::saveActiveScene(state, tempFile.path).has_value());
    }

    // 4. Delete entity
    ARU_EXPECT(ed::deleteEntity(state, added).has_value());
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(6u));
    ARU_EXPECT(!state.scene.isAlive(added));
    ARU_EXPECT(!state.scene.findEntityByUid(addedUid).isValid());
    ARU_EXPECT_EQ(state.selectedEntity, pyramid);

    // Undo Delete -> entity restored with moved transform and hidden visibility
    const auto uDel = state.commandHistory.undo();
    ARU_EXPECT(uDel.has_value() && uDel.value());
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(7u));
    const engine::EntityId restored = state.scene.findEntityByUid(addedUid);
    ARU_EXPECT(restored.isValid() && state.selectedEntity == restored);
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->position.x, 2.5f));
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->rotation_euler.y, 0.75f));
    ARU_EXPECT(!state.scene.meshRenderers().get(restored)->visible);

    // Undo Visible -> visible restored to true
    const auto uVis = state.commandHistory.undo();
    ARU_EXPECT(uVis.has_value() && uVis.value());
    ARU_EXPECT(state.scene.meshRenderers().get(restored)->visible);

    // Undo Transform -> initial transform restored
    const auto uTr = state.commandHistory.undo();
    ARU_EXPECT(uTr.has_value() && uTr.value());
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->position.x, initialTr.position.x));
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->position.y, initialTr.position.y));
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->position.z, initialTr.position.z));

    // Undo Add -> back to 6 entities, Pyramid3D selected
    const auto uAdd = state.commandHistory.undo();
    ARU_EXPECT(uAdd.has_value() && uAdd.value());
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(6u));
    ARU_EXPECT(!state.scene.findEntityByUid(addedUid).isValid());
    ARU_EXPECT_EQ(state.selectedEntity, pyramid);

    // Redo all 4 steps
    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(7u));
    const engine::EntityId redone = state.scene.findEntityByUid(addedUid);
    ARU_EXPECT(redone.isValid() && state.selectedEntity == redone);
    ARU_EXPECT(state.scene.meshRenderers().get(redone)->visible);

    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT(approxEq(state.scene.transforms().get(redone)->position.x, 2.5f));

    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT(!state.scene.meshRenderers().get(redone)->visible);

    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(6u));
    ARU_EXPECT(!state.scene.findEntityByUid(addedUid).isValid());

    // Load saved scene into a fresh workspace and verify state restored + undo cleared
    if (!tempFile.path.empty()) {
        ed::EditorWorkspaceState loadedState{};
        ARU_EXPECT(ed::initEditorWorkspace(loadedState).has_value());
        ARU_EXPECT(ed::loadActiveScene(loadedState, tempFile.path).has_value());
        ARU_EXPECT_EQ(loadedState.scene.entityCount(), static_cast<size_t>(7u));
        ARU_EXPECT_EQ(loadedState.activeScenePath, tempFile.path);
        ARU_EXPECT_EQ(loadedState.commandHistory.undoCount(), static_cast<size_t>(0u));
        const engine::EntityId loadedAdded = loadedState.scene.findEntityByUid(addedUid);
        ARU_EXPECT(loadedAdded.isValid());
        if (loadedAdded.isValid()) {
            ARU_EXPECT(approxEq(loadedState.scene.transforms().get(loadedAdded)->position.x, 2.5f));
            ARU_EXPECT(approxEq(loadedState.scene.transforms().get(loadedAdded)->position.y, 1.5f));
            ARU_EXPECT(approxEq(loadedState.scene.transforms().get(loadedAdded)->position.z, -1.0f));
            ARU_EXPECT(!loadedState.scene.meshRenderers().get(loadedAdded)->visible);
        }
    }
}

ARU_TEST("editor.ViewportInteraction 3D/2D picking and gizmo math") {
    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    state.camera3D.viewport_size = {1280.0f, 720.0f};
    state.camera2D.viewport_size = {1280.0f, 720.0f};

    const engine::EntityId pyramid  = state.scene.findEntityByName("Pyramid3D");
    const engine::EntityId pedestal = state.scene.findEntityByName("PedestalCube");
    const engine::EntityId sprite   = state.scene.findEntityByName("HeroSprite");
    ARU_EXPECT(pyramid.isValid() && pedestal.isValid() && sprite.isValid());

    // pickEntity3D: viewport center hits Pyramid3D or PedestalCube; sky corner misses.
    const engine::EntityId hit3d = ed::pickEntity3D(state.scene, state.camera3D, {640.0f, 360.0f});
    ARU_EXPECT(hit3d.isValid() && (hit3d == pyramid || hit3d == pedestal));
    const engine::EntityId miss3d = ed::pickEntity3D(state.scene, state.camera3D, {0.0f, 0.0f});
    ARU_EXPECT(!miss3d.isValid());

    // pickEntity2D: viewport center hits HeroSprite; far corner misses.
    const engine::EntityId hit2d = ed::pickEntity2D(state.scene, state.camera2D, {640.0f, 360.0f});
    ARU_EXPECT_EQ(hit2d, sprite);
    const engine::EntityId miss2d = ed::pickEntity2D(state.scene, state.camera2D, {10.0f, 10.0f});
    ARU_EXPECT(!miss2d.isValid());

    // hitTestGizmoAxis: projected midpoints along X, Y, Z axes return X, Y, Z; far away returns None.
    const math::Vec3 gizmoOrigin{0.0f, 0.4f, 0.0f};
    const float      gizmoScale = std::max(state.camera3D.safeDistance() * 0.16f, 0.1f);
    const math::Vec2 pxX        = projectWorldToViewportPixel(state.camera3D, gizmoOrigin + ed::gizmoAxisDirection(ed::GizmoAxis::X) * (0.65f * gizmoScale));
    const math::Vec2 pxY        = projectWorldToViewportPixel(state.camera3D, gizmoOrigin + ed::gizmoAxisDirection(ed::GizmoAxis::Y) * (0.65f * gizmoScale));
    const math::Vec2 pxZ        = projectWorldToViewportPixel(state.camera3D, gizmoOrigin + ed::gizmoAxisDirection(ed::GizmoAxis::Z) * (0.65f * gizmoScale));
    ARU_EXPECT_EQ(ed::hitTestGizmoAxis(state.camera3D, gizmoOrigin, pxX), ed::GizmoAxis::X);
    ARU_EXPECT_EQ(ed::hitTestGizmoAxis(state.camera3D, gizmoOrigin, pxY), ed::GizmoAxis::Y);
    ARU_EXPECT_EQ(ed::hitTestGizmoAxis(state.camera3D, gizmoOrigin, pxZ), ed::GizmoAxis::Z);
    ARU_EXPECT_EQ(ed::hitTestGizmoAxis(state.camera3D, gizmoOrigin, {0.0f, 0.0f}), ed::GizmoAxis::None);

    // projectRayOntoAxis: exact delta along X, Y, Z and 0.0f for parallel rays.
    const math::Vec3 axisOrigin{0.0f, 0.0f, 0.0f};
    const float      sx = ed::projectRayOntoAxis(r3d::Ray3D{.origin = {3.5f, 0.0f, 5.0f}, .direction = {0.0f, 0.0f, -1.0f}}, axisOrigin, ed::gizmoAxisDirection(ed::GizmoAxis::X));
    const float      sy = ed::projectRayOntoAxis(r3d::Ray3D{.origin = {0.0f, -2.25f, 4.0f}, .direction = {0.0f, 0.0f, -1.0f}}, axisOrigin, ed::gizmoAxisDirection(ed::GizmoAxis::Y));
    const float      sz = ed::projectRayOntoAxis(r3d::Ray3D{.origin = {4.0f, 0.0f, 1.75f}, .direction = {-1.0f, 0.0f, 0.0f}}, axisOrigin, ed::gizmoAxisDirection(ed::GizmoAxis::Z));
    const float      sp = ed::projectRayOntoAxis(r3d::Ray3D{.origin = {0.0f, 1.0f, 0.0f}, .direction = {1.0f, 0.0f, 0.0f}}, axisOrigin, ed::gizmoAxisDirection(ed::GizmoAxis::X));
    ARU_EXPECT(approxEq(sx, 3.5f));
    ARU_EXPECT(approxEq(sy, -2.25f));
    ARU_EXPECT(approxEq(sz, 1.75f));
    ARU_EXPECT(approxEq(sp, 0.0f));
}

ARU_TEST("editor.buildEditorWorkspace 3 modes and DrawCommands") {
    constexpr uint64_t viewportTexId = 42u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    auto uiOwnerResult = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerResult.has_value());
    if (!uiOwnerResult.has_value()) {
        return;
    }

    ui::UiContextOwner    uiOwner = std::move(uiOwnerResult.value());
    ui::handle::UiContext uiCtx{*uiOwner};

    const ed::EditorFrameStats stats{
        .fps                = 60.0f,
        .drawCommands       = 128u,
        .gpuDrawCalls       = 2u,
        .layoutNodes        = 64u,
        .vramAllocatedBytes = 4096u,
        .allocationCount    = 4u,
        .validationErrors   = 0u,
        .validationWarnings = 0u,
        .lastHint           = ui::FrameRefreshHint::Continuous
    };

    // 1. Creator mode (ECS entity rows + +Cube + Entities: 6 + DotGrid + BezierEdge + ViewportTexture + Status Bar)
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Creator);
    state.bottomTabIndex = 0u;
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    const ed::EditorBuildResult creatorBuild = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
    uiCtx.endFrame();

    ARU_EXPECT(!creatorBuild.themeChanged);
    ARU_EXPECT(!creatorBuild.requestExit);
    ARU_EXPECT(hasViewportTextureCommand(uiCtx, viewportTexId));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::DotGrid) >= static_cast<size_t>(1u));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::BezierEdge) >= static_cast<size_t>(4u));
    ARU_EXPECT(hasTextContaining(uiCtx, "+Hold"));
    ARU_EXPECT(hasTextContaining(uiCtx, "+Press"));
    ARU_EXPECT(!hasTextContaining(uiCtx, "+Key"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Hold: W"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Press: Space"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Pyramid3D | 0.85"));
    ARU_EXPECT(hasTextContaining(uiCtx, "OrbitSphere | R=1.55"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Every fixed tick"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Pyramid3D"));
    ARU_EXPECT(hasTextContaining(uiCtx, "PedestalCube"));
    ARU_EXPECT(hasTextContaining(uiCtx, "OrbitSphere"));
    ARU_EXPECT(hasTextContaining(uiCtx, "MainCamera"));
    ARU_EXPECT(hasTextContaining(uiCtx, "SunLight"));
    ARU_EXPECT(hasTextContaining(uiCtx, "HeroSprite"));
    ARU_EXPECT(hasTextContaining(uiCtx, "+Cube"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Entities: 6"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Dist:"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Gizmo [On]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "GPU Draws: 2"));
    ARU_EXPECT(hasTextContaining(uiCtx, "UI Prims:"));
    ARU_EXPECT_EQ(uiCtx.theme().bgCanvas, ui::darkDefaultTheme().bgCanvas);

    // 2. Builder mode (ViewportTexture present)
    ARU_EXPECT(ed::setLayerMode(state, ed::EditorLayerMode::Builder).has_value());
    state.bottomTabIndex = 0u;
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    const ed::EditorBuildResult builderBuild = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
    uiCtx.endFrame();

    ARU_EXPECT(!builderBuild.themeChanged);
    ARU_EXPECT(hasViewportTextureCommand(uiCtx, viewportTexId));

    // 3. Systems mode + Portable profile (DotGrid + BezierEdge + [Vulkan-only] + 5 passes [ON] + ViewportTexture)
    ARU_EXPECT(ed::setLayerMode(state, ed::EditorLayerMode::Systems).has_value());
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::Portable);
    state.bottomTabIndex = 0u;
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    const ed::EditorBuildResult systemsBuild = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
    uiCtx.endFrame();

    ARU_EXPECT(!systemsBuild.themeChanged);
    ARU_EXPECT(hasViewportTextureCommand(uiCtx, viewportTexId));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::DotGrid) >= static_cast<size_t>(1u));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::BezierEdge) >= static_cast<size_t>(4u));
    ARU_EXPECT(hasTextContaining(uiCtx, "[Vulkan-only]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Scene3DPass [ON]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Grid3DPass [ON]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Gizmo3DPass [ON]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Sprite2DPass [ON]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "UiComposite [ON]"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Dist:"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Gizmo [On]"));

    // Switch viewport to 2D mode -> Viewport Header shows Ortho / Sprites
    ARU_EXPECT(ed::setViewportDimension(state, ed::ViewportDimension::Mode2D).has_value());
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
    uiCtx.endFrame();
    ARU_EXPECT(hasTextContaining(uiCtx, "Ortho"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Sprites:"));
    ARU_EXPECT(!hasTextContaining(uiCtx, "Gizmo [On]"));
    const auto undoDim = state.commandHistory.undo();
    ARU_EXPECT(undoDim.has_value() && undoDim.value());
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode3D);

    ARU_EXPECT(ed::setPassEnabled(state, state.sprite2dPassId, false).has_value());
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
    uiCtx.endFrame();
    ARU_EXPECT(hasTextContaining(uiCtx, "Sprite2DPass [OFF]"));
    ARU_EXPECT(!hasTextContaining(uiCtx, "Sprite2DPass [ON]"));

    const auto undoPass = state.commandHistory.undo();
    ARU_EXPECT(undoPass.has_value() && undoPass.value());
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
    uiCtx.endFrame();
    ARU_EXPECT(hasTextContaining(uiCtx, "Sprite2DPass [ON]"));

    // 4. setDarkTheme(false) switches ui.theme() to wireframeNeutralTheme(), Undo switches back to darkDefaultTheme()
    ARU_EXPECT(ed::setDarkTheme(state, false).has_value());
    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    const ed::EditorBuildResult wireBuild = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
    uiCtx.endFrame();

    ARU_EXPECT(wireBuild.themeChanged);
    ARU_EXPECT_EQ(uiCtx.theme().bgCanvas, ui::wireframeNeutralTheme().bgCanvas);
    ARU_EXPECT_EQ(uiCtx.theme().accentPrimary, ui::wireframeNeutralTheme().accentPrimary);

    const auto undoTheme = state.commandHistory.undo();
    ARU_EXPECT(undoTheme.has_value() && undoTheme.value());
    ARU_EXPECT(state.darkTheme);

    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    const ed::EditorBuildResult revertBuild = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
    uiCtx.endFrame();

    ARU_EXPECT(revertBuild.themeChanged);
    ARU_EXPECT_EQ(uiCtx.theme().bgCanvas, ui::darkDefaultTheme().bgCanvas);
    ARU_EXPECT_EQ(uiCtx.theme().accentPrimary, ui::darkDefaultTheme().accentPrimary);
}

ARU_TEST("editor.sceneSearchFilter and File Exit menu flow") {
    constexpr uint64_t viewportTexId = 99u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    auto uiOwnerResult = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerResult.has_value());
    if (!uiOwnerResult.has_value()) {
        return;
    }

    ui::UiContextOwner    uiOwner = std::move(uiOwnerResult.value());
    ui::handle::UiContext uiCtx{*uiOwner};

    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) -> ed::EditorBuildResult {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        const ed::EditorBuildResult res = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
        uiCtx.endFrame();
        return res;
    };

    // Frame 1: populate cached rects and confirm all 6 seeded ECS entity rows show initially.
    ARU_EXPECT(!runFrame({}).requestExit);
    const ui::WidgetId middleId    = ui::makeWidgetId("MiddleArea");
    const ui::WidgetId leftPanelId = ui::makeWidgetId("LeftPanel", middleId);
    const ui::WidgetId fileId      = ui::makeWidgetId("File", ui::makeWidgetId("MainMenuBar"));
    const auto         leftRect    = uiCtx.findWidgetRect(leftPanelId);
    const auto         fileRect    = uiCtx.findWidgetRect(fileId);
    ARU_EXPECT(leftRect.has_value() && !leftRect->empty());
    ARU_EXPECT(fileRect.has_value() && !fileRect->empty());
    if (!leftRect || !fileRect) {
        return;
    }
    ARU_EXPECT(hasExactTextInRect(uiCtx, "Pyramid3D", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "PedestalCube", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "OrbitSphere", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "MainCamera", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "SunLight", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "HeroSprite", *leftRect));

    // Apply case-insensitive sceneSearchFilter ("cam" -> only MainCamera visible in LeftPanel).
    state.sceneSearchFilter = "cam";
    ARU_EXPECT(!runFrame({}).requestExit);
    ARU_EXPECT(hasExactTextInRect(uiCtx, "MainCamera", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Pyramid3D", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "PedestalCube", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "OrbitSphere", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "SunLight", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "HeroSprite", *leftRect));
    state.sceneSearchFilter.clear();

    // Frame 2: click "File" menu trigger -> popup opens with "Exit" item.
    const math::Vec2 fileCenter = fileRect->center();
    const std::array<aru::windowing::Event, 2> openFileEv{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(fileCenter.x), .mouse_y = static_cast<int32_t>(fileCenter.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    ARU_EXPECT(!runFrame(openFileEv).requestExit);

    math::Rect exitRect{};
    bool       foundExit = false;
    for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
        if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && uiCtx.commandText(cmd) == "Exit") {
            exitRect  = cmd.bounds;
            foundExit = true;
            break;
        }
    }
    ARU_EXPECT(foundExit);
    if (!foundExit) {
        return;
    }

    // Release mouse from File trigger, then click "Exit" item -> requestExit == true without click-through.
    const std::array<aru::windowing::Event, 1> releaseEv{{
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    ARU_EXPECT(!runFrame(releaseEv).requestExit);

    const math::Vec2 exitCenter = exitRect.center();
    const std::array<aru::windowing::Event, 2> clickExitEv{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(exitCenter.x), .mouse_y = static_cast<int32_t>(exitCenter.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    const ed::EditorBuildResult exitBuild = runFrame(clickExitEv);
    ARU_EXPECT(exitBuild.requestExit);
    ARU_EXPECT(!uiCtx.focusedId().isValid());
}

ARU_TEST("editor.OpsiC preview lifecycle, behavior Undo/Redo, dirty flag, and TopBar launch") {
    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    // Default state: frozen Edit mode, clean scene, 7 seeded behavior nodes & 4 edges.
    ARU_EXPECT_EQ(state.previewState, ed::PreviewState::Editing);
    ARU_EXPECT(!state.sceneDirty);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(7u));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));

    const engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramid.isValid());
    if (!pyramid.isValid()) {
        return;
    }
    ARU_EXPECT(approxEq(state.scene.transforms().get(pyramid)->rotation_euler.y, 0.0f));

    // Preview lifecycle: startPreview -> evaluateBehaviorStep mutates Pyramid3D -> pausePreview freezes -> stopPreview restores exact 0.0f.
    ARU_EXPECT(ed::startPreview(state).has_value());
    ARU_EXPECT_EQ(state.previewState, ed::PreviewState::Previewing);
    ARU_EXPECT(state.justEnteredPreview);
    static_cast<void>(engine::evaluateBehaviorStep(state.scene, engine::BehaviorInputState{}, 0.5f, 0.5f, state.justEnteredPreview));
    state.justEnteredPreview = false;
    const float mutatedRotY  = state.scene.transforms().get(pyramid)->rotation_euler.y;
    ARU_EXPECT(std::fabs(mutatedRotY) > 0.1f);

    ed::pausePreview(state);
    ARU_EXPECT_EQ(state.previewState, ed::PreviewState::Paused);
    ARU_EXPECT(approxEq(state.scene.transforms().get(pyramid)->rotation_euler.y, mutatedRotY));

    ARU_EXPECT(ed::stopPreview(state).has_value());
    ARU_EXPECT_EQ(state.previewState, ed::PreviewState::Editing);
    const engine::EntityId pyramidAfterStop = state.scene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramidAfterStop.isValid());
    if (pyramidAfterStop.isValid()) {
        ARU_EXPECT(approxEq(state.scene.transforms().get(pyramidAfterStop)->rotation_euler.y, 0.0f));
    }
    ARU_EXPECT(!state.sceneDirty);

    // All 5 behavior Undo/Redo commands + dirty flag tracking.
    const auto trigRes = ed::addBehaviorNode(state, engine::BehaviorNodeKind::OnPlay);
    ARU_EXPECT(trigRes.has_value());
    const auto actRes = ed::addBehaviorNode(state, engine::BehaviorNodeKind::PulseScale);
    ARU_EXPECT(actRes.has_value());
    const auto midRes = ed::addBehaviorNode(state, engine::BehaviorNodeKind::MoveEntity);
    ARU_EXPECT(midRes.has_value());
    if (!trigRes || !actRes || !midRes) {
        return;
    }
    const uint32_t trigId = *trigRes;
    const uint32_t actId  = *actRes;
    const uint32_t midId  = *midRes;
    ARU_EXPECT(state.sceneDirty);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(10u));

    // Reject self-loop without pushing to CommandHistory.
    const size_t undoBeforeReject = state.commandHistory.undoCount();
    const auto   selfRes          = ed::connectBehaviorNodes(state, trigId, trigId);
    ARU_EXPECT(!selfRes.has_value());
    ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeReject);

    // Connect trig -> mid -> act.
    ARU_EXPECT(ed::connectBehaviorNodes(state, trigId, midId).has_value());
    ARU_EXPECT(ed::connectBehaviorNodes(state, midId, actId).has_value());
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(6u));

    // Reject duplicate and 2-node/3-node cycles without pushing to CommandHistory.
    const size_t undoBeforeEdgeReject = state.commandHistory.undoCount();
    ARU_EXPECT(!ed::connectBehaviorNodes(state, trigId, midId).has_value()); // duplicate
    ARU_EXPECT(!ed::connectBehaviorNodes(state, midId, trigId).has_value()); // 2-node cycle
    ARU_EXPECT(!ed::connectBehaviorNodes(state, actId, trigId).has_value()); // 3-node cycle
    ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeEdgeReject);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(6u));

    // UpdateBehaviorNode Undo/Redo.
    const engine::BehaviorNode* oldPtr = state.scene.behaviorGraph().findNode(midId);
    ARU_EXPECT(oldPtr != nullptr);
    if (oldPtr == nullptr) {
        return;
    }
    const engine::BehaviorNode oldNode = *oldPtr;
    engine::BehaviorNode       newNode = oldNode;
    newNode.scalar_a                    = 3.25f;
    newNode.enabled                    = false;
    ARU_EXPECT(ed::updateBehaviorNode(state, oldNode, newNode).has_value());
    ARU_EXPECT(approxEq(state.scene.behaviorGraph().findNode(midId)->scalar_a, 3.25f));
    ARU_EXPECT(!state.scene.behaviorGraph().findNode(midId)->enabled);
    ARU_EXPECT(state.commandHistory.undo().value_or(false));
    ARU_EXPECT(approxEq(state.scene.behaviorGraph().findNode(midId)->scalar_a, oldNode.scalar_a));
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId)->enabled);
    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT(approxEq(state.scene.behaviorGraph().findNode(midId)->scalar_a, 3.25f));
    ARU_EXPECT(!state.scene.behaviorGraph().findNode(midId)->enabled);

    // DisconnectBehaviorNodes Undo/Redo.
    ARU_EXPECT(ed::disconnectBehaviorNodes(state, midId, actId).has_value());
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(5u));
    ARU_EXPECT(state.commandHistory.undo().value_or(false));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(6u));
    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(5u));
    // Reconnect mid -> act via undo so removeBehaviorNode(midId) captures 2 incident edges!
    ARU_EXPECT(state.commandHistory.undo().value_or(false));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(6u));

    // RemoveBehaviorNode removes node + 2 incident edges; Undo restores node AND both incident edges!
    ARU_EXPECT(ed::removeBehaviorNode(state, midId).has_value());
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId) == nullptr);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(9u));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));
    ARU_EXPECT(state.commandHistory.undo().value_or(false));
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId) != nullptr);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(10u));
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(6u));
    ARU_EXPECT(state.commandHistory.redo().value_or(false));
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId) == nullptr);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edgeCount(), static_cast<size_t>(4u));

    // Undo back through remove(midId), update(midId), connect(midId, actId), connect(trigId, midId), and add(midId).
    ARU_EXPECT(state.commandHistory.undo().value_or(false)); // undo remove(midId)
    ARU_EXPECT(state.commandHistory.undo().value_or(false)); // undo update(midId)
    ARU_EXPECT(state.commandHistory.undo().value_or(false)); // undo connect(midId, actId)
    ARU_EXPECT(state.commandHistory.undo().value_or(false)); // undo connect(trigId, midId)
    ARU_EXPECT(state.commandHistory.undo().value_or(false)); // undo add(midId)
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId) == nullptr);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(9u));
    ARU_EXPECT(state.commandHistory.redo().value_or(false)); // redo add(mid)
    ARU_EXPECT(state.scene.behaviorGraph().findNode(midId) != nullptr);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().nodeCount(), static_cast<size_t>(10u));

    // sceneDirty clears on saveActiveScene and loadActiveScene.
    TempFileGuard tempFile{.path = makeTempArucsnPath("dirty_flag")};
    ARU_EXPECT(!tempFile.path.empty());
    if (!tempFile.path.empty()) {
        ARU_EXPECT(state.sceneDirty);
        ARU_EXPECT(ed::saveActiveScene(state, tempFile.path).has_value());
        ARU_EXPECT(!state.sceneDirty);

        ARU_EXPECT(ed::addPrimitiveEntity(state, engine::PrimitiveMeshKind::Sphere).has_value());
        ARU_EXPECT(state.sceneDirty);
        ARU_EXPECT(ed::loadActiveScene(state, tempFile.path).has_value());
        ARU_EXPECT(!state.sceneDirty);
    }

    // Dirty flag clears on File -> New Scene, and TopBar Play Scene / Stop Game buttons set runtime flags.
    ARU_EXPECT(ed::addPrimitiveEntity(state, engine::PrimitiveMeshKind::Cube).has_value());
    ARU_EXPECT(state.sceneDirty);

    auto uiOwnerResult = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerResult.has_value());
    if (!uiOwnerResult.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerResult.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const math::Rect           viewport{0.0f, 0.0f, 1280.0f, 720.0f};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) -> ed::EditorBuildResult {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        const ed::EditorBuildResult res = ed::buildEditorWorkspace(uiCtx, state, 77u, stats);
        uiCtx.endFrame();
        return res;
    };

    const auto clickRectCenter = [&](const math::Rect& rect) -> ed::EditorBuildResult {
        const math::Vec2 c = rect.center();
        const std::array<aru::windowing::Event, 2> pressEv{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(c.x), .mouse_y = static_cast<int32_t>(c.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        static_cast<void>(runFrame(pressEv));
        const std::array<aru::windowing::Event, 1> relEv{{
            {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        return runFrame(relEv);
    };

    // Frame 1: cache rects; click File -> New Scene to verify sceneDirty clears.
    static_cast<void>(runFrame({}));
    const ui::WidgetId topBarId = ui::makeWidgetId("TopBar");
    const ui::WidgetId fileId   = ui::makeWidgetId("File", ui::makeWidgetId("MainMenuBar"));
    const auto         fileRect = uiCtx.findWidgetRect(fileId);
    ARU_EXPECT(fileRect.has_value() && !fileRect->empty());
    if (fileRect.has_value()) {
        const math::Vec2 fileCenter = fileRect->center();
        const std::array<aru::windowing::Event, 2> openFileEv{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(fileCenter.x), .mouse_y = static_cast<int32_t>(fileCenter.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        static_cast<void>(runFrame(openFileEv));
        math::Rect newSceneRect{};
        bool       foundNewScene = false;
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && uiCtx.commandText(cmd) == "New Scene") {
                newSceneRect  = cmd.bounds;
                foundNewScene = true;
                break;
            }
        }
        ARU_EXPECT(foundNewScene);
        if (foundNewScene) {
            const std::array<aru::windowing::Event, 1> relEv{{
                {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            static_cast<void>(runFrame(relEv));
            const math::Vec2 nsCenter = newSceneRect.center();
            const std::array<aru::windowing::Event, 2> clickNewScene{{
                {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(nsCenter.x), .mouse_y = static_cast<int32_t>(nsCenter.y)},
                {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            static_cast<void>(runFrame(clickNewScene));
            static_cast<void>(runFrame(relEv));
            ARU_EXPECT(!state.sceneDirty);
        }
    }

    // TopBar Play Scene button click -> requestLaunchRuntime == true.
    state.runtimeGameRunning = false;
    static_cast<void>(runFrame({}));
    const auto playRect = uiCtx.findWidgetRect(ui::makeWidgetId("Play Scene", topBarId));
    ARU_EXPECT(playRect.has_value() && !playRect->empty());
    if (playRect.has_value()) {
        const ed::EditorBuildResult playRes = clickRectCenter(*playRect);
        ARU_EXPECT(playRes.requestLaunchRuntime);
        ARU_EXPECT(!playRes.requestStopRuntime);
    }

    // TopBar Stop Game button click (when runtimeGameRunning == true) -> requestStopRuntime == true.
    state.runtimeGameRunning = true;
    static_cast<void>(runFrame({}));
    const auto stopGameRect = uiCtx.findWidgetRect(ui::makeWidgetId("Stop Game", topBarId));
    ARU_EXPECT(stopGameRect.has_value() && !stopGameRect->empty());
    if (stopGameRect.has_value()) {
        const ed::EditorBuildResult stopRes = clickRectCenter(*stopGameRect);
        ARU_EXPECT(stopRes.requestStopRuntime);
        ARU_EXPECT(!stopRes.requestLaunchRuntime);
    }

    // Visual Behavior toolbar emits +Hold and +Press (never +Key), and Inspector Mode button toggles Hold <-> Press with Undo.
    state.runtimeGameRunning = false;
    state.layerMode          = ed::EditorLayerMode::Creator;
    state.bottomTabIndex     = 0u;
    state.inspectorTabIndex  = 0u;
    state.secTransformOpen   = false;
    state.secBehaviorOpen    = true;

    uint32_t holdNodeId = 0u;
    for (const engine::BehaviorNode& node : state.scene.behaviorGraph().nodes()) {
        if (node.kind == engine::BehaviorNodeKind::OnKeyHeld) {
            holdNodeId = node.id;
            break;
        }
    }
    ARU_EXPECT(holdNodeId != 0u);
    if (holdNodeId != 0u) {
        const aru::windowing::KeyCode holdKey = state.scene.behaviorGraph().findNode(holdNodeId)->key;
        const std::string             holdSub = std::string{"Hold: "} + std::string{engine::behaviorKeyName(holdKey)};
        const std::string             pressSub = std::string{"Press: "} + std::string{engine::behaviorKeyName(holdKey)};

        state.selectedBehaviorNodeId = holdNodeId;
        static_cast<void>(runFrame({}));

        ARU_EXPECT(hasTextContaining(uiCtx, "+Hold"));
        ARU_EXPECT(hasTextContaining(uiCtx, "+Press"));
        ARU_EXPECT(!hasTextContaining(uiCtx, "+Key"));
        ARU_EXPECT(hasTextContaining(uiCtx, "Mode: Hold"));
        ARU_EXPECT(hasTextContaining(uiCtx, holdSub));

        const auto findModeHoldCmd = [&]() -> std::optional<ui::UiDrawCommand> {
            for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
                if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && uiCtx.commandText(cmd) == "Mode: Hold") {
                    return cmd;
                }
            }
            return std::nullopt;
        };

        auto modeHoldCmd = findModeHoldCmd();
        ARU_EXPECT(modeHoldCmd.has_value());
        if (modeHoldCmd.has_value()) {
            // Inspector content is inside InspectorScroll; scroll down so "Mode: Hold" enters clipRect before clicking.
            const ui::WidgetId inspectorScrollId = ui::makeWidgetId("InspectorScroll", ui::makeWidgetId("RightPanel", ui::makeWidgetId("MiddleArea")));
            const auto         scrollRect        = uiCtx.findWidgetRect(inspectorScrollId);
            if (scrollRect.has_value() && !modeHoldCmd->clipRect.contains(modeHoldCmd->bounds.center())) {
                const math::Vec2 sc = scrollRect->center();
                const std::array<aru::windowing::Event, 2> scrollDownEv{{
                    {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sc.x), .mouse_y = static_cast<int32_t>(sc.y)},
                    {.type = aru::windowing::EventType::MouseScrolled, .scroll_delta_y = -20.0f}
                }};
                static_cast<void>(runFrame(scrollDownEv));
                modeHoldCmd = findModeHoldCmd();
                ARU_EXPECT(modeHoldCmd.has_value());
            }
        }
        if (modeHoldCmd.has_value()) {
            ARU_EXPECT(modeHoldCmd->clipRect.contains(modeHoldCmd->bounds.center()));
            static_cast<void>(clickRectCenter(modeHoldCmd->bounds));
            static_cast<void>(runFrame({}));

            const engine::BehaviorNode* afterToggle = state.scene.behaviorGraph().findNode(holdNodeId);
            ARU_EXPECT(afterToggle != nullptr && afterToggle->kind == engine::BehaviorNodeKind::OnKeyPressed);
            ARU_EXPECT(hasTextContaining(uiCtx, "Mode: Press"));
            ARU_EXPECT(hasTextContaining(uiCtx, pressSub));
            ARU_EXPECT(!hasTextContaining(uiCtx, "Mode: Hold"));

            const auto undoMode = state.commandHistory.undo();
            ARU_EXPECT(undoMode.has_value() && undoMode.value());
            static_cast<void>(runFrame({}));

            const engine::BehaviorNode* afterUndo = state.scene.behaviorGraph().findNode(holdNodeId);
            ARU_EXPECT(afterUndo != nullptr && afterUndo->kind == engine::BehaviorNodeKind::OnKeyHeld);
            ARU_EXPECT(hasTextContaining(uiCtx, "Mode: Hold"));
            ARU_EXPECT(hasTextContaining(uiCtx, holdSub));
        }
    }
}

ARU_TEST("editor.SpriteMicroEditor, material Undo/Redo, and shader hot-reload UI") {
    // 1. SpritePixelCanvas standalone operations
    {
        ed::SpritePixelCanvas canvas{};
        canvas.resetDefaultArt(16u);
        ARU_EXPECT_EQ(canvas.width, 16u);
        ARU_EXPECT_EQ(canvas.height, 16u);
        ARU_EXPECT_EQ(canvas.byteSpan().size(), static_cast<size_t>(16u * 16u * 4u));
        ARU_EXPECT(canvas.gpuDirty);

        const uint32_t distinctColor = ed::packRgba8(255u, 40u, 120u, 255u);
        canvas.gpuDirty              = false;
        const uint64_t revBeforeSet  = canvas.revision;
        ARU_EXPECT(canvas.setPixel(2u, 3u, distinctColor));
        ARU_EXPECT(canvas.gpuDirty);
        ARU_EXPECT_EQ(canvas.revision, revBeforeSet + 1u);
        ARU_EXPECT_EQ(canvas.getPixel(2u, 3u), distinctColor);

        // Identical color returns false without bumping revision or setting gpuDirty.
        canvas.gpuDirty = false;
        ARU_EXPECT(!canvas.setPixel(2u, 3u, distinctColor));
        ARU_EXPECT(!canvas.gpuDirty);
        ARU_EXPECT_EQ(canvas.revision, revBeforeSet + 1u);

        // MirrorX mirrors width - 1 - x.
        const uint32_t mirrorColor = ed::packRgba8(10u, 220u, 190u, 255u);
        canvas.mirrorX             = true;
        canvas.gpuDirty            = false;
        ARU_EXPECT(canvas.setPixel(1u, 4u, mirrorColor));
        ARU_EXPECT_EQ(canvas.getPixel(1u, 4u), mirrorColor);
        ARU_EXPECT_EQ(canvas.getPixel(14u, 4u), mirrorColor);
        canvas.mirrorX = false;

        // fill() and clearTransparent().
        const uint32_t fillColor = ed::packRgba8(55u, 66u, 77u, 255u);
        canvas.fill(fillColor);
        ARU_EXPECT_EQ(canvas.getPixel(0u, 0u), fillColor);
        ARU_EXPECT_EQ(canvas.getPixel(15u, 15u), fillColor);
        canvas.clearTransparent();
        ARU_EXPECT_EQ(canvas.getPixel(0u, 0u), uint32_t{0u});
        ARU_EXPECT_EQ(canvas.getPixel(15u, 15u), uint32_t{0u});

        // resize(8u) and resize(32u) preserve top-left overlap.
        const uint32_t markerA = ed::packRgba8(200u, 150u, 10u, 255u);
        const uint32_t markerB = ed::packRgba8(20u, 180u, 240u, 255u);
        ARU_EXPECT(canvas.setPixel(0u, 0u, markerA));
        ARU_EXPECT(canvas.setPixel(7u, 7u, markerB));
        ARU_EXPECT(canvas.setPixel(12u, 12u, distinctColor));

        canvas.resize(8u);
        ARU_EXPECT_EQ(canvas.width, 8u);
        ARU_EXPECT_EQ(canvas.height, 8u);
        ARU_EXPECT_EQ(canvas.byteSpan().size(), static_cast<size_t>(8u * 8u * 4u));
        ARU_EXPECT_EQ(canvas.getPixel(0u, 0u), markerA);
        ARU_EXPECT_EQ(canvas.getPixel(7u, 7u), markerB);

        canvas.resize(32u);
        ARU_EXPECT_EQ(canvas.width, 32u);
        ARU_EXPECT_EQ(canvas.height, 32u);
        ARU_EXPECT_EQ(canvas.byteSpan().size(), static_cast<size_t>(32u * 32u * 4u));
        ARU_EXPECT_EQ(canvas.getPixel(0u, 0u), markerA);
        ARU_EXPECT_EQ(canvas.getPixel(7u, 7u), markerB);
        ARU_EXPECT_EQ(canvas.getPixel(12u, 12u), uint32_t{0u});
    }

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    // 2. commitSpriteStroke() Undo/Redo across paint and resize.
    {
        state.spriteCanvas.resetDefaultArt(16u);
        const auto     origPixels = state.spriteCanvas.pixels;
        const uint32_t oldPixel   = state.spriteCanvas.getPixel(3u, 2u);
        const uint32_t newPixel   = ed::packRgba8(255u, 12u, 88u, 255u);
        ARU_EXPECT(oldPixel != newPixel);

        // No-op stroke does not push to CommandHistory.
        const size_t undoBeforeNoop = state.commandHistory.undoCount();
        ARU_EXPECT(ed::commitSpriteStroke(state, 16u, 16u, origPixels).has_value());
        ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeNoop);

        // Paint stroke Undo/Redo.
        ARU_EXPECT(state.spriteCanvas.setPixel(3u, 2u, newPixel));
        ARU_EXPECT(ed::commitSpriteStroke(state, 16u, 16u, origPixels).has_value());
        ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeNoop + 1u);
        ARU_EXPECT(state.commandHistory.undo().value_or(false));
        ARU_EXPECT_EQ(state.spriteCanvas.getPixel(3u, 2u), oldPixel);
        ARU_EXPECT(state.commandHistory.redo().value_or(false));
        ARU_EXPECT_EQ(state.spriteCanvas.getPixel(3u, 2u), newPixel);

        // Resize stroke: 16x16 -> 8x8 -> Undo (16x16) -> Redo (8x8).
        const auto pixels16 = state.spriteCanvas.pixels;
        state.spriteCanvas.resize(8u);
        ARU_EXPECT(ed::commitSpriteStroke(state, 16u, 16u, pixels16).has_value());
        ARU_EXPECT_EQ(state.spriteCanvas.width, 8u);
        ARU_EXPECT_EQ(state.spriteCanvas.height, 8u);

        ARU_EXPECT(state.commandHistory.undo().value_or(false));
        ARU_EXPECT_EQ(state.spriteCanvas.width, 16u);
        ARU_EXPECT_EQ(state.spriteCanvas.height, 16u);
        ARU_EXPECT_EQ(state.spriteCanvas.getPixel(3u, 2u), newPixel);

        ARU_EXPECT(state.commandHistory.redo().value_or(false));
        ARU_EXPECT_EQ(state.spriteCanvas.width, 8u);
        ARU_EXPECT_EQ(state.spriteCanvas.height, 8u);
        ARU_EXPECT_EQ(state.spriteCanvas.getPixel(3u, 2u), newPixel);
    }

    // 3. setEntityMaterial() Undo/Redo on Pyramid3D + no-op skip + invalid entity error.
    {
        const engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
        ARU_EXPECT(pyramid.isValid());
        const auto* meshPtr = state.scene.meshRenderers().get(pyramid);
        ARU_EXPECT(meshPtr != nullptr);
        if (pyramid.isValid() && meshPtr != nullptr) {
            const math::Vec4 oldColor    = meshPtr->color;
            const math::Vec4 oldRimColor = meshPtr->rim_color;
            const float      oldRimPower = meshPtr->rim_power;

            const auto badEnt = ed::setEntityMaterial(
                state,
                engine::EntityId{},
                oldColor,
                oldRimColor,
                oldRimPower,
                {1.0f, 0.0f, 0.0f, 1.0f},
                oldRimColor,
                oldRimPower
            );
            ARU_EXPECT(!badEnt.has_value());
            if (!badEnt.has_value()) {
                ARU_EXPECT_EQ(badEnt.error().code, aru::base::ErrorCode::InvalidHandle);
            }

            // No-op skip.
            const size_t undoBeforeMatNoop = state.commandHistory.undoCount();
            ARU_EXPECT(ed::setEntityMaterial(
                state,
                pyramid,
                oldColor,
                oldRimColor,
                oldRimPower,
                oldColor,
                oldRimColor,
                oldRimPower
            ).has_value());
            ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeMatNoop);

            // Real edit + Undo/Redo.
            const math::Vec4 newColor{0.92f, 0.38f, 0.28f, 1.0f};
            const math::Vec4 newRimColor{1.0f, 0.90f, 0.30f, 0.85f};
            const float      newRimPower = 5.5f;
            ARU_EXPECT(ed::setEntityMaterial(
                state,
                pyramid,
                oldColor,
                oldRimColor,
                oldRimPower,
                newColor,
                newRimColor,
                newRimPower
            ).has_value());
            ARU_EXPECT_EQ(state.commandHistory.undoCount(), undoBeforeMatNoop + 1u);
            const auto* afterEdit = state.scene.meshRenderers().get(pyramid);
            ARU_EXPECT(approxEq(afterEdit->color.x, newColor.x));
            ARU_EXPECT(approxEq(afterEdit->rim_color.y, newRimColor.y));
            ARU_EXPECT(approxEq(afterEdit->rim_power, newRimPower));

            ARU_EXPECT(state.commandHistory.undo().value_or(false));
            const auto* afterUndo = state.scene.meshRenderers().get(pyramid);
            ARU_EXPECT(approxEq(afterUndo->color.x, oldColor.x));
            ARU_EXPECT(approxEq(afterUndo->rim_color.y, oldRimColor.y));
            ARU_EXPECT(approxEq(afterUndo->rim_power, oldRimPower));

            ARU_EXPECT(state.commandHistory.redo().value_or(false));
            const auto* afterRedo = state.scene.meshRenderers().get(pyramid);
            ARU_EXPECT(approxEq(afterRedo->color.x, newColor.x));
            ARU_EXPECT(approxEq(afterRedo->rim_color.y, newRimColor.y));
            ARU_EXPECT(approxEq(afterRedo->rim_power, newRimPower));
        }
    }

    // 4. recordShaderReloadResult() updates matching entry & truncates diagnostic.
    {
        ed::recordShaderReloadResult(state, "mesh3d.slang", true, "compiled\n  cleanly");
        ARU_EXPECT(state.shaderStatuses[0].ok);
        ARU_EXPECT_EQ(state.shaderStatuses[0].status, std::string_view{"OK"});
        ARU_EXPECT_EQ(state.shaderStatuses[0].reloadCount, uint32_t{1u});
        ARU_EXPECT_EQ(state.shaderStatuses[0].lastDiagnostic, std::string_view{"compiled cleanly"});

        const std::string longDiag(180u, 'E');
        ed::recordShaderReloadResult(state, "grid3d.slang", false, longDiag);
        ARU_EXPECT(!state.shaderStatuses[1].ok);
        ARU_EXPECT_EQ(state.shaderStatuses[1].status, std::string_view{"ERR"});
        ARU_EXPECT_EQ(state.shaderStatuses[1].reloadCount, uint32_t{0u});
        ARU_EXPECT_EQ(state.shaderStatuses[1].lastDiagnostic.size(), static_cast<size_t>(123u));
        ARU_EXPECT(state.shaderStatuses[1].lastDiagnostic.ends_with("..."));
    }

    // 5. UI flow: Assets -> Reload Shaders, Builder -> Shaders, Creator -> Sprite Micro-Editor.
    constexpr uint64_t viewportTexId     = 42u;
    constexpr uint64_t customSpriteTexId = 555u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto findTextRect = [](const ui::handle::UiContext& ctx, std::string_view exactText, math::Rect& outRect) -> bool {
        for (const ui::UiDrawCommand& cmd : ctx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && ctx.commandText(cmd) == exactText) {
                outRect = cmd.bounds;
                return true;
            }
        }
        return false;
    };

    // 5a. Assets -> Reload Shaders menu flow + Creator -> Sprite Micro-Editor tab.
    {
        auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
        ARU_EXPECT(uiOwnerRes.has_value());
        if (!uiOwnerRes.has_value()) {
            return;
        }
        ui::UiContextOwner    uiOwner = std::move(uiOwnerRes.value());
        ui::handle::UiContext uiCtx{*uiOwner};

        state.layerMode      = ed::EditorLayerMode::Creator;
        state.bottomTabIndex = 2u; // Sprite Micro-Editor

        const auto runFrame = [&](std::span<const aru::windowing::Event> events) -> ed::EditorBuildResult {
            uiCtx.feedEvents(events);
            uiCtx.beginFrame(viewport, 1.0f / 60.0f);
            const ed::EditorBuildResult res = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats, customSpriteTexId);
            uiCtx.endFrame();
            return res;
        };

        // Frame 1: cache rects and confirm Sprite Micro-Editor displays "Export PNG" and ViewportTexture for customSpriteTexId.
        const ed::EditorBuildResult frame1 = runFrame({});
        ARU_EXPECT(!frame1.requestReloadShaders);
        ARU_EXPECT(!frame1.requestExportSpritePng);
        ARU_EXPECT(hasTextContaining(uiCtx, "Export PNG"));
        ARU_EXPECT(hasViewportTextureCommand(uiCtx, customSpriteTexId));

        // Click "Export PNG" -> requestExportSpritePng == true.
        math::Rect exportRect{};
        ARU_EXPECT(findTextRect(uiCtx, "Export PNG", exportRect));
        if (!exportRect.empty()) {
            const math::Vec2 c = exportRect.center();
            const std::array<aru::windowing::Event, 2> pressExport{{
                {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(c.x), .mouse_y = static_cast<int32_t>(c.y)},
                {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            static_cast<void>(runFrame(pressExport));
            const std::array<aru::windowing::Event, 1> relExport{{
                {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            const ed::EditorBuildResult exportRes = runFrame(relExport);
            ARU_EXPECT(exportRes.requestExportSpritePng);
        }

        // Open Assets menu -> click "Reload Shaders" -> requestReloadShaders == true.
        const auto assetsRect = uiCtx.findWidgetRect(ui::makeWidgetId("Assets", ui::makeWidgetId("MainMenuBar")));
        ARU_EXPECT(assetsRect.has_value() && !assetsRect->empty());
        if (assetsRect.has_value()) {
            const math::Vec2 ac = assetsRect->center();
            const std::array<aru::windowing::Event, 2> openAssets{{
                {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(ac.x), .mouse_y = static_cast<int32_t>(ac.y)},
                {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            static_cast<void>(runFrame(openAssets));
            math::Rect reloadItemRect{};
            const bool foundReloadItem = findTextRect(uiCtx, "Reload Shaders", reloadItemRect);
            ARU_EXPECT(foundReloadItem);
            if (foundReloadItem) {
                const std::array<aru::windowing::Event, 1> relMouse{{
                    {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
                }};
                static_cast<void>(runFrame(relMouse));
                const math::Vec2 rc = reloadItemRect.center();
                const std::array<aru::windowing::Event, 2> clickReload{{
                    {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(rc.x), .mouse_y = static_cast<int32_t>(rc.y)},
                    {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
                }};
                const ed::EditorBuildResult reloadMenuRes = runFrame(clickReload);
                ARU_EXPECT(reloadMenuRes.requestReloadShaders);
            }
        }
    }

    // 5b. Builder -> Shaders tab displays "Reload Shaders", "Auto-Watch", and status lines ("[OK]", "[ERR]").
    {
        auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
        ARU_EXPECT(uiOwnerRes.has_value());
        if (!uiOwnerRes.has_value()) {
            return;
        }
        ui::UiContextOwner    uiOwner = std::move(uiOwnerRes.value());
        ui::handle::UiContext uiCtx{*uiOwner};

        state.layerMode      = ed::EditorLayerMode::Builder;
        state.bottomTabIndex = 1u; // Shaders

        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats, customSpriteTexId));
        uiCtx.endFrame();

        ARU_EXPECT(hasTextContaining(uiCtx, "Reload Shaders"));
        ARU_EXPECT(hasTextContaining(uiCtx, "Auto-Watch"));
        ARU_EXPECT(hasTextContaining(uiCtx, "[OK]"));
        ARU_EXPECT(hasTextContaining(uiCtx, "[ERR]"));
        ARU_EXPECT(hasTextContaining(uiCtx, "mesh3d.slang"));
        ARU_EXPECT(hasTextContaining(uiCtx, "grid3d.slang"));
    }
}

ARU_TEST("editor.LayoutConfig, SettingsPopover, and polish draw primitives") {
    constexpr uint64_t viewportTexId = 42u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    // Default EditorLayoutConfig placement contract.
    ARU_EXPECT_EQ(state.layoutConfig.refreshModePlacement, ed::ControlPlacement::SettingsPopover);
    ARU_EXPECT_EQ(state.layoutConfig.themePlacement, ed::ControlPlacement::SettingsPopover);
    ARU_EXPECT_EQ(state.layoutConfig.profilePlacement, ed::ControlPlacement::TopBar);

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) -> ed::EditorBuildResult {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        const ed::EditorBuildResult res = ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats);
        uiCtx.endFrame();
        return res;
    };

    const auto findTextRect = [&](std::string_view exactText, math::Rect& outRect) -> bool {
        for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
            if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && uiCtx.commandText(cmd) == exactText) {
                outRect = cmd.bounds;
                return true;
            }
        }
        return false;
    };

    // Frame 1: cache rects; verify polish primitives and clean default TopBar.
    static_cast<void>(runFrame({}));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::Icon) > static_cast<size_t>(0u));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::SoftShadow) > static_cast<size_t>(0u));
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::GradientRoundedRect) > static_cast<size_t>(0u));

    const ui::WidgetId topBarId   = ui::makeWidgetId("TopBar");
    const ui::WidgetId settingsId = ui::makeWidgetId("Settings", topBarId);
    const auto         topBarRect = uiCtx.findWidgetRect(topBarId);
    const auto         settingsRt = uiCtx.findWidgetRect(settingsId);
    ARU_EXPECT(topBarRect.has_value() && !topBarRect->empty());
    ARU_EXPECT(settingsRt.has_value() && !settingsRt->empty());
    if (!topBarRect || !settingsRt) {
        return;
    }

    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Auto", *topBarRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "60Hz", *topBarRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Uncapped", *topBarRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Theme", *topBarRect));

    // Click Settings button -> SettingsPopover opens with refresh & theme controls.
    const math::Vec2 sc = settingsRt->center();
    const std::array<aru::windowing::Event, 2> pressSettings{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sc.x), .mouse_y = static_cast<int32_t>(sc.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    const std::array<aru::windowing::Event, 1> mouseUp{{
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    static_cast<void>(runFrame(pressSettings));
    static_cast<void>(runFrame(mouseUp));
    ARU_EXPECT(state.settingsPopoverOpen);

    // Extra frame so SettingsPopover child widgets populate prevFrameRects.
    static_cast<void>(runFrame({}));
    const auto popoverRect = uiCtx.findWidgetRect(ui::makeWidgetId("SettingsPopover"));
    ARU_EXPECT(popoverRect.has_value() && !popoverRect->empty());
    if (popoverRect.has_value()) {
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Auto", *popoverRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "60Hz", *popoverRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Uncapped", *popoverRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Dark", *popoverRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Wireframe", *popoverRect));
    }

    // Click "60Hz" inside SettingsPopover -> uiCtx.refreshMode() == UiRefreshMode::PowerSaver.
    math::Rect hzRect{};
    ARU_EXPECT(findTextRect("60Hz", hzRect));
    if (!hzRect.empty()) {
        const math::Vec2 hc = hzRect.center();
        const std::array<aru::windowing::Event, 2> press60{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(hc.x), .mouse_y = static_cast<int32_t>(hc.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        static_cast<void>(runFrame(press60));
        static_cast<void>(runFrame(mouseUp));
        ARU_EXPECT_EQ(uiCtx.refreshMode(), ui::UiRefreshMode::PowerSaver);
    }

    // Changing layoutConfig.refreshModePlacement to TopBar immediately renders Auto/60Hz/Uncapped in TopBar.
    state.settingsPopoverOpen               = false;
    state.layoutConfig.refreshModePlacement = ed::ControlPlacement::TopBar;
    static_cast<void>(runFrame({}));
    const auto topBarRectUpdated = uiCtx.findWidgetRect(topBarId);
    ARU_EXPECT(topBarRectUpdated.has_value() && !topBarRectUpdated->empty());
    if (topBarRectUpdated.has_value()) {
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Auto", *topBarRectUpdated));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "60Hz", *topBarRectUpdated));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Uncapped", *topBarRectUpdated));
    }
}

int main() {
    return aru::test::runAllTests();
}
