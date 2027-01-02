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
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Theme", *popoverRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Obsidian Slate", *popoverRect));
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

ARU_TEST("editor.Four layout presets and interactive ViewportHeader chips") {
    constexpr uint64_t viewportTexId = 55u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };

    const auto viewportRectOf = [&]() -> std::optional<math::Rect> {
        return uiCtx.findWidgetRect(ui::makeWidgetId("ViewportColumn", ui::makeWidgetId("MiddleArea")));
    };

    // Classic baseline.
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::Classic);
    runFrame({});
    const auto classicVp = viewportRectOf();
    ARU_EXPECT(classicVp.has_value() && !classicVp->empty());
    ARU_EXPECT(uiCtx.findWidgetRect(ui::makeWidgetId("BottomDock")).has_value());
    ARU_EXPECT(hasTextContaining(uiCtx, "Layout: Classic"));

    // Wide preset puts LeftPanel into RightStack -> viewport widens significantly.
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::Wide);
    runFrame({});
    const auto wideVp = viewportRectOf();
    ARU_EXPECT(wideVp.has_value() && classicVp.has_value() && wideVp->width > classicVp->width + 100.0f);
    ARU_EXPECT(uiCtx.findWidgetRect(ui::makeWidgetId("RightStack", ui::makeWidgetId("MiddleArea"))).has_value());
    ARU_EXPECT(hasTextContaining(uiCtx, "Layout: Wide"));

    // Focus preset hides LeftPanel and BottomDock -> viewport spans full height.
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::Focus);
    runFrame({});
    const auto focusVp = viewportRectOf();
    ARU_EXPECT(focusVp.has_value() && classicVp.has_value() && focusVp->height > classicVp->height + 100.0f);
    ARU_EXPECT(!uiCtx.findWidgetRect(ui::makeWidgetId("BottomDock")).has_value());
    ARU_EXPECT(hasTextContaining(uiCtx, "Layout: Focus"));

    // Node Studio preset expands BottomDock taller than Classic.
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::NodeStudio);
    runFrame({});
    const auto nodeBottom = uiCtx.findWidgetRect(ui::makeWidgetId("BottomDock"));
    const auto nodeVp     = viewportRectOf();
    ARU_EXPECT(nodeBottom.has_value() && nodeVp.has_value() && classicVp.has_value());
    if (nodeBottom.has_value() && nodeVp.has_value() && classicVp.has_value()) {
        ARU_EXPECT(nodeVp->height < classicVp->height - 60.0f);
    }
    ARU_EXPECT(hasTextContaining(uiCtx, "Layout: Node Studio"));

    // Interactive Grid chip in ViewportHeader toggles state.gridEnabled.
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::Classic);
    runFrame({});
    ARU_EXPECT(state.gridEnabled);
    math::Rect gridChipRect{};
    bool       foundGridChip = false;
    for (const ui::UiDrawCommand& cmd : uiCtx.drawCommands()) {
        if (cmd.kind == ui::DrawPrimitiveKind::TextGlyph && uiCtx.commandText(cmd) == "Grid [On]") {
            gridChipRect  = cmd.bounds;
            foundGridChip = true;
            break;
        }
    }
    ARU_EXPECT(foundGridChip);
    if (foundGridChip) {
        const math::Vec2 gc = gridChipRect.center();
        const std::array<aru::windowing::Event, 2> pressGrid{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(gc.x), .mouse_y = static_cast<int32_t>(gc.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        const std::array<aru::windowing::Event, 1> mouseUp{{
            {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        runFrame(pressGrid);
        runFrame(mouseUp);
        ARU_EXPECT(!state.gridEnabled);
    }
}

ARU_TEST("editor.ViewportHeader fits inside 1280x720 Classic and TopBar is centered") {
    constexpr uint64_t viewportTexId = 66u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::Classic);

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    uiCtx.beginFrame(viewport, 1.0f / 60.0f);
    static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
    uiCtx.endFrame();

    const ui::WidgetId vpColId    = ui::makeWidgetId("ViewportColumn", ui::makeWidgetId("MiddleArea"));
    const ui::WidgetId vpHeaderId = ui::makeWidgetId("ViewportHeader", vpColId);
    const auto         vpHdrRect  = uiCtx.findWidgetRect(vpHeaderId);
    ARU_EXPECT(vpHdrRect.has_value() && !vpHdrRect->empty());

    const auto layoutBtnRect = uiCtx.findWidgetRect(ui::makeWidgetId("Layout: Classic", vpHeaderId));
    ARU_EXPECT(layoutBtnRect.has_value() && !layoutBtnRect->empty());
    if (vpHdrRect.has_value() && layoutBtnRect.has_value()) {
        ARU_EXPECT(layoutBtnRect->right() <= vpHdrRect->right() + 0.5f);
        ARU_EXPECT(layoutBtnRect->bottom() <= vpHdrRect->bottom() + 0.5f);
        ARU_EXPECT(layoutBtnRect->y >= vpHdrRect->y - 0.5f);
    }

    const ui::WidgetId topBarId   = ui::makeWidgetId("TopBar");
    const auto         topBarRect = uiCtx.findWidgetRect(topBarId);
    const auto         playRect   = uiCtx.findWidgetRect(ui::makeWidgetId("Play Scene", topBarId));
    ARU_EXPECT(topBarRect.has_value() && playRect.has_value());
    if (topBarRect.has_value() && playRect.has_value()) {
        const float topCenterY  = topBarRect->center().y;
        const float playCenterY = playRect->center().y;
        ARU_EXPECT(math::approxEqual(topCenterY, playCenterY, 1.5f));
    }
}

ARU_TEST("editor.SettingsPopover LayoutPreset dropdown Z-order and no click-through") {
    constexpr uint64_t viewportTexId = 77u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    state.settingsPopoverOpen = true;

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };
    const std::array<aru::windowing::Event, 1> mouseUp{{
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
    }};

    // Frame 1: populate cached rects for SettingsPopover & LayoutPresetDropdown.
    runFrame({});
    const ui::WidgetId popoverId = ui::makeWidgetId("SettingsPopover");
    const ui::WidgetId secId     = ui::makeWidgetId("EditorSettingsSection", popoverId);
    const ui::WidgetId dropId    = ui::makeWidgetId("LayoutPresetDropdown", secId);
    const auto         dropRect  = uiCtx.findWidgetRect(dropId);
    ARU_EXPECT(dropRect.has_value() && !dropRect->empty());
    if (!dropRect.has_value()) {
        return;
    }

    // Click LayoutPresetDropdown to open it.
    const math::Vec2 dc = dropRect->center();
    const std::array<aru::windowing::Event, 2> pressDrop{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(dc.x), .mouse_y = static_cast<int32_t>(dc.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    runFrame(pressDrop);
    runFrame(mouseUp);

    // Every dropdown option must render AFTER SettingsPopover children (Target Profile, UI Animations).
    std::optional<size_t> targetProfileIdx{};
    std::optional<size_t> uiAnimationsIdx{};
    std::optional<size_t> wideOptIdx{};
    std::optional<size_t> focusOptIdx{};
    std::optional<size_t> nodeOptIdx{};
    math::Rect            focusOptRect{};
    const auto            cmds = uiCtx.drawCommands();
    for (size_t i = 0u; i < cmds.size(); ++i) {
        if (cmds[i].kind != ui::DrawPrimitiveKind::TextGlyph) {
            continue;
        }
        const std::string_view txt = uiCtx.commandText(cmds[i]);
        if (txt == "Target Profile") {
            targetProfileIdx = i;
        }
        else if (txt == "UI Animations") {
            uiAnimationsIdx = i;
        }
        else if (txt == "Wide") {
            wideOptIdx = i;
        }
        else if (txt == "Focus") {
            focusOptIdx  = i;
            focusOptRect = cmds[i].bounds;
        }
        else if (txt == "Node Studio") {
            nodeOptIdx = i;
        }
    }
    ARU_EXPECT(targetProfileIdx.has_value());
    ARU_EXPECT(uiAnimationsIdx.has_value());
    ARU_EXPECT(wideOptIdx.has_value());
    ARU_EXPECT(focusOptIdx.has_value());
    ARU_EXPECT(nodeOptIdx.has_value());
    if (targetProfileIdx && uiAnimationsIdx && wideOptIdx && focusOptIdx && nodeOptIdx) {
        ARU_EXPECT(*wideOptIdx > *targetProfileIdx);
        ARU_EXPECT(*wideOptIdx > *uiAnimationsIdx);
        ARU_EXPECT(*focusOptIdx > *targetProfileIdx);
        ARU_EXPECT(*focusOptIdx > *uiAnimationsIdx);
        ARU_EXPECT(*nodeOptIdx > *uiAnimationsIdx);
    }

    // Click "Focus" inside open dropdown -> switches layout preset without touching Target Profile or toggles.
    const auto prevProfile = state.targetProfile;
    const auto prevRefresh = state.layoutConfig.refreshModePlacement;
    const auto prevTheme   = state.layoutConfig.themePlacement;
    if (!focusOptRect.empty()) {
        const math::Vec2 fc = focusOptRect.center();
        const std::array<aru::windowing::Event, 2> pressFocus{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(fc.x), .mouse_y = static_cast<int32_t>(fc.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        runFrame(pressFocus);
        runFrame(mouseUp);
    }
    ARU_EXPECT_EQ(state.layoutConfig.layoutPreset, ed::EditorLayoutPreset::Focus);
    ARU_EXPECT_EQ(state.targetProfile, prevProfile);
    ARU_EXPECT_EQ(state.layoutConfig.refreshModePlacement, prevRefresh);
    ARU_EXPECT_EQ(state.layoutConfig.themePlacement, prevTheme);
    ARU_EXPECT(state.settingsPopoverOpen);
}

ARU_TEST("editor.Inspector Material Color Picker popover and swatch Undo/Redo") {
    constexpr uint64_t viewportTexId = 88u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    state.layerMode         = ed::EditorLayerMode::Creator;
    state.inspectorTabIndex = 0u;
    state.secTransformOpen  = false;
    state.secMaterialOpen   = true;
    state.secBehaviorOpen   = false;

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.gpuDrawCalls = 2u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };
    const std::array<aru::windowing::Event, 1> mouseUp{{
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
    }};

    // Frame 1-2: populate cached rects so colorSwatch returns its solved rect.
    runFrame({});
    runFrame({});
    ARU_EXPECT(!state.materialPickerOpen);
    ARU_EXPECT(hasTextContaining(uiCtx, "Base Color"));
    ARU_EXPECT(hasTextContaining(uiCtx, "#"));

    const math::Rect swatchRect = state.materialPickerButtonRect;
    ARU_EXPECT(!swatchRect.empty());
    const math::Vec2 sc = swatchRect.center();
    const std::array<aru::windowing::Event, 2> openPicker{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(sc.x), .mouse_y = static_cast<int32_t>(sc.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    runFrame(openPicker);
    runFrame(mouseUp);
    ARU_EXPECT(state.materialPickerOpen);

    // Frame after opening: popover renders Material Color header and RGB sliders.
    runFrame({});
    const auto pickerRect = uiCtx.findWidgetRect(ui::makeWidgetId("MaterialColorPickerPopover"));
    ARU_EXPECT(pickerRect.has_value() && !pickerRect->empty());
    if (pickerRect.has_value()) {
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Material Color", *pickerRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Red", *pickerRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Green", *pickerRect));
        ARU_EXPECT(hasExactTextInRect(uiCtx, "Blue", *pickerRect));
    }

    // Click "Coral" preset swatch inside popover -> updates material color with Undo support.
    const auto* beforeMesh = state.scene.meshRenderers().get(state.selectedEntity);
    ARU_EXPECT(beforeMesh != nullptr);
    if (beforeMesh != nullptr) {
        const math::Vec4 origColor = beforeMesh->color;
        const ui::WidgetId coralId = ui::makeWidgetId(
            "Coral",
            ui::makeWidgetId("PickerPresets", ui::makeWidgetId("MaterialColorPickerPopover"))
        );
        const auto coralRect = uiCtx.findWidgetRect(coralId);
        ARU_EXPECT(coralRect.has_value() && !coralRect->empty());
        if (coralRect.has_value()) {
            const math::Vec2 cc = coralRect->center();
            const std::array<aru::windowing::Event, 2> pressCoral{{
                {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(cc.x), .mouse_y = static_cast<int32_t>(cc.y)},
                {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
            }};
            runFrame(pressCoral);
            runFrame(mouseUp);
            const auto* afterMesh = state.scene.meshRenderers().get(state.selectedEntity);
            ARU_EXPECT(afterMesh != nullptr && afterMesh->color != origColor);
            ARU_EXPECT(state.commandHistory.undo().value_or(false));
            const auto* undoneMesh = state.scene.meshRenderers().get(state.selectedEntity);
            ARU_EXPECT(undoneMesh != nullptr && undoneMesh->color == origColor);
        }
    }
}

ARU_TEST("editor.PhaseUI4 BottomDock linking badge, Console Clear Logs, and Memory cards") {
    constexpr uint64_t viewportTexId = 99u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.fps = 60.0f, .vramAllocatedBytes = 2048u * 1024u, .allocationCount = 7u};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };

    // 1. Creator -> Visual Behavior shows Linking badge when pendingLinkFromNodeId != 0.
    state.layerMode             = ed::EditorLayerMode::Creator;
    state.bottomTabIndex        = 0u;
    state.pendingLinkFromNodeId = 1u;
    runFrame({});
    ARU_EXPECT(hasTextContaining(uiCtx, "Linking #1"));

    // 2. Builder -> Console / Logs Clear Logs button empties consoleLogs.
    state.pendingLinkFromNodeId = 0u;
    state.layerMode             = ed::EditorLayerMode::Builder;
    state.bottomTabIndex        = 0u;
    state.consoleLogs.push_back("[Shader] test log line");
    runFrame({});
    runFrame({});
    const auto clearRect = uiCtx.findWidgetRect(
        ui::makeWidgetId("Clear Logs", ui::makeWidgetId("ConsoleToolbar", ui::makeWidgetId("BottomDock")))
    );
    ARU_EXPECT(clearRect.has_value() && !clearRect->empty());
    if (clearRect.has_value()) {
        const math::Vec2 c = clearRect->center();
        const std::array<aru::windowing::Event, 2> pressClear{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(c.x), .mouse_y = static_cast<int32_t>(c.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        const std::array<aru::windowing::Event, 1> mouseUp{{
            {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        runFrame(pressClear);
        runFrame(mouseUp);
        ARU_EXPECT(state.consoleLogs.empty());
    }

    // 3. Systems -> Memory Budget renders GpuMemoryCard and FrameHealthCard.
    state.layerMode      = ed::EditorLayerMode::Systems;
    state.bottomTabIndex = 1u;
    runFrame({});
    ARU_EXPECT(uiCtx.findWidgetRect(
        ui::makeWidgetId("GpuMemoryCard", ui::makeWidgetId("MemoryCardsRow", ui::makeWidgetId("BottomDock")))
    ).has_value());
    ARU_EXPECT(uiCtx.findWidgetRect(
        ui::makeWidgetId("FrameHealthCard", ui::makeWidgetId("MemoryCardsRow", ui::makeWidgetId("BottomDock")))
    ).has_value());
    ARU_EXPECT(hasTextContaining(uiCtx, "GPU Memory"));
    ARU_EXPECT(hasTextContaining(uiCtx, "Frame Health"));
}

ARU_TEST("editor.PhaseUI5 default-OFF UI Animations toggle and toast overlay auto-expiry") {
    constexpr uint64_t viewportTexId = 101u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    ARU_EXPECT(!state.uiAnimationsEnabled);

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.fps = 60.0f};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events, float dt = 1.0f / 60.0f) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, dt);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };

    // Animations start OFF by default -> reducedMotion() is true.
    runFrame({});
    ARU_EXPECT(uiCtx.reducedMotion());

    // Open SettingsPopover and click "UI Animations" toggle -> enables animations.
    state.settingsPopoverOpen = true;
    runFrame({});
    runFrame({});
    const ui::WidgetId toggleId = ui::makeWidgetId(
        "UI Animations",
        ui::makeWidgetId("EditorSettingsSection", ui::makeWidgetId("SettingsPopover"))
    );
    const auto toggleRect = uiCtx.findWidgetRect(toggleId);
    ARU_EXPECT(toggleRect.has_value() && !toggleRect->empty());
    if (toggleRect.has_value()) {
        const math::Vec2 tc = toggleRect->center();
        const std::array<aru::windowing::Event, 2> pressToggle{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(tc.x), .mouse_y = static_cast<int32_t>(tc.y)},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        const std::array<aru::windowing::Event, 1> mouseUp{{
            {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
        }};
        runFrame(pressToggle);
        runFrame(mouseUp);
    }
    ARU_EXPECT(state.uiAnimationsEnabled);
    runFrame({});
    ARU_EXPECT(!uiCtx.reducedMotion());

    // Toast overlay renders message and auto-expires cleanly back to Idle.
    state.settingsPopoverOpen = false;
    state.uiAnimationsEnabled = false;
    ed::pushEditorToast(state, "Scene saved");
    runFrame({}, 0.016f);
    ARU_EXPECT(hasTextContaining(uiCtx, "Scene saved"));
    ARU_EXPECT_EQ(uiCtx.refreshHint(), ui::FrameRefreshHint::Continuous);

    for (int i = 0; i < 65; ++i) {
        runFrame({}, 0.05f);
    }
    ARU_EXPECT(state.toasts.empty());
    ARU_EXPECT_EQ(uiCtx.refreshHint(), ui::FrameRefreshHint::Idle);
}

ARU_TEST("editor.PhaseUI6 Command Palette Ctrl+K, fuzzy filter, execution, and theme presets") {
    constexpr uint64_t viewportTexId = 102u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    ARU_EXPECT_EQ(state.themePreset, ed::EditorThemePreset::ObsidianSlate);

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.fps = 60.0f};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events, float dt = 1.0f / 60.0f) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, dt);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };

    // 1. Ctrl+K opens Command Palette and focuses search box.
    const std::array<aru::windowing::Event, 2> ctrlKDown{{
        {.type = aru::windowing::EventType::KeyDown, .key = aru::windowing::KeyCode::LeftControl},
        {.type = aru::windowing::EventType::KeyDown, .key = aru::windowing::KeyCode::K}
    }};
    const std::array<aru::windowing::Event, 2> ctrlKUp{{
        {.type = aru::windowing::EventType::KeyUp, .key = aru::windowing::KeyCode::K},
        {.type = aru::windowing::EventType::KeyUp, .key = aru::windowing::KeyCode::LeftControl}
    }};
    runFrame(ctrlKDown);
    runFrame(ctrlKUp);
    ARU_EXPECT(state.commandPaletteOpen);
    ARU_EXPECT(hasTextContaining(uiCtx, "Command Palette"));

    // 2. Type "Light Studio" -> filters to "Theme: Light Studio".
    const std::string_view query = "Light Studio";
    std::vector<aru::windowing::Event> textEvents{};
    textEvents.reserve(query.size());
    for (const char ch : query) {
        textEvents.push_back({.type = aru::windowing::EventType::TextInput, .codepoint = static_cast<uint32_t>(ch)});
    }
    runFrame(textEvents);
    ARU_EXPECT(hasTextContaining(uiCtx, "Theme: Light Studio"));

    // 3. Press Enter -> executes command, closes palette, switches theme to Light Studio, pushes toast.
    const std::array<aru::windowing::Event, 1> enterDown{{
        {.type = aru::windowing::EventType::KeyDown, .key = aru::windowing::KeyCode::Enter}
    }};
    const std::array<aru::windowing::Event, 1> enterUp{{
        {.type = aru::windowing::EventType::KeyUp, .key = aru::windowing::KeyCode::Enter}
    }};
    runFrame(enterDown);
    runFrame(enterUp);
    ARU_EXPECT(!state.commandPaletteOpen);
    ARU_EXPECT_EQ(state.themePreset, ed::EditorThemePreset::LightStudio);
    ARU_EXPECT_EQ(uiCtx.theme().bgCanvas, ui::lightStudioTheme().bgCanvas);
    ARU_EXPECT(!state.toasts.empty());

    // 4. With UI Animations enabled, switching to Graphite Pro cross-fades and settles cleanly to Idle.
    state.toasts.clear();
    state.uiAnimationsEnabled = true;
    runFrame({});
    ed::applyThemePreset(state, ed::EditorThemePreset::GraphitePro);
    runFrame({}, 0.016f);
    ARU_EXPECT_EQ(uiCtx.refreshHint(), ui::FrameRefreshHint::Continuous);
    ARU_EXPECT(state.themeCrossFadeActive);

    // Expire toast and finish cross-fade.
    for (int i = 0; i < 65; ++i) {
        runFrame({}, 0.05f);
    }
    ARU_EXPECT(!state.themeCrossFadeActive);
    ARU_EXPECT_EQ(uiCtx.theme().bgCanvas, ui::graphiteProTheme().bgCanvas);
    ARU_EXPECT(state.toasts.empty());
    ARU_EXPECT_EQ(uiCtx.refreshHint(), ui::FrameRefreshHint::Idle);
}

ARU_TEST("editor.UX Behavior drag-to-wire, port right-click unlink, canvas context menu, focus camera, and Search button") {
    constexpr uint64_t viewportTexId = 103u;
    const math::Rect   viewport{0.0f, 0.0f, 1280.0f, 720.0f};

    ed::EditorWorkspaceState state{};
    ARU_EXPECT(ed::initEditorWorkspace(state).has_value());
    ed::applyLayoutPreset(state, ed::EditorLayoutPreset::NodeStudio);
    state.toasts.clear();
    state.layerMode      = ed::EditorLayerMode::Creator;
    state.bottomTabIndex = 0u;

    auto uiOwnerRes = ui::createUiContext(ui::darkDefaultTheme());
    ARU_EXPECT(uiOwnerRes.has_value());
    if (!uiOwnerRes.has_value()) {
        return;
    }
    ui::UiContextOwner         uiOwner = std::move(uiOwnerRes.value());
    ui::handle::UiContext      uiCtx{*uiOwner};
    const ed::EditorFrameStats stats{.fps = 60.0f};

    const auto runFrame = [&](std::span<const aru::windowing::Event> events) {
        uiCtx.feedEvents(events);
        uiCtx.beginFrame(viewport, 1.0f / 60.0f);
        static_cast<void>(ed::buildEditorWorkspace(uiCtx, state, viewportTexId, stats));
        uiCtx.endFrame();
    };

    // Move seeded nodes below the test viewport so our fresh trigger & action pair are isolated and unobstructed.
    for (const auto& existing : state.scene.behaviorGraph().nodes()) {
        if (auto* mut = state.scene.behaviorGraph().findNode(existing.id)) {
            mut->editor_position.y += 500.0f;
        }
    }

    // Add a fresh trigger & action pair at known positions inside visible canvas.
    const auto trigRes = ed::addBehaviorNode(state, engine::BehaviorNodeKind::OnTick);
    const auto actRes  = ed::addBehaviorNode(state, engine::BehaviorNodeKind::RotateEntity);
    ARU_EXPECT(trigRes.has_value() && actRes.has_value());
    if (!trigRes.has_value() || !actRes.has_value()) {
        return;
    }
    const uint32_t trigId = trigRes.value();
    const uint32_t actId  = actRes.value();
    if (auto* t = state.scene.behaviorGraph().findNode(trigId)) {
        t->editor_position = {40.0f, 20.0f};
    }
    if (auto* a = state.scene.behaviorGraph().findNode(actId)) {
        a->editor_position = {320.0f, 20.0f};
    }

    runFrame({});
    runFrame({});

    // TopBar displays "Search (Ctrl+K)" quick-command button.
    ARU_EXPECT(hasTextContaining(uiCtx, "Search (Ctrl+K)"));

    // Compute screen positions of trigger output port and action body via cached node rects.
    const ui::WidgetId canvasId = ui::makeWidgetId("BehaviorCanvas", ui::makeWidgetId("BottomDock"));
    const auto         trigRect = uiCtx.findWidgetRect(ui::makeWidgetId(std::format("bnode_{}", trigId), canvasId));
    const auto         actRect  = uiCtx.findWidgetRect(ui::makeWidgetId(std::format("bnode_{}", actId), canvasId));
    ARU_EXPECT(trigRect.has_value() && actRect.has_value());
    if (!trigRect.has_value() || !actRect.has_value()) {
        return;
    }

    const size_t edgesBefore = state.scene.behaviorGraph().edges().size();
    const math::Vec2 outPort{trigRect->right(), trigRect->y + trigRect->height * 0.5f};
    const math::Vec2 targetCenter = actRect->center();

    // Drag from trigger output port and drop onto action node -> connects directly!
    const std::array<aru::windowing::Event, 2> pressOut{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(outPort.x), .mouse_y = static_cast<int32_t>(outPort.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    runFrame(pressOut);
    ARU_EXPECT(state.pendingLinkDragActive);
    ARU_EXPECT_EQ(state.pendingLinkFromNodeId, trigId);

    const std::array<aru::windowing::Event, 2> dropOnAct{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(targetCenter.x), .mouse_y = static_cast<int32_t>(targetCenter.y)},
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Left}
    }};
    runFrame(dropOnAct);
    ARU_EXPECT(!state.pendingLinkDragActive);
    ARU_EXPECT_EQ(state.pendingLinkFromNodeId, 0u);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edges().size(), edgesBefore + 1u);

    // Right-click trigger output port -> removes outgoing edge cleanly.
    const std::array<aru::windowing::Event, 2> rightOut{{
        {.type = aru::windowing::EventType::MouseMoved, .mouse_x = static_cast<int32_t>(outPort.x), .mouse_y = static_cast<int32_t>(outPort.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Right}
    }};
    const std::array<aru::windowing::Event, 1> rightUp{{
        {.type = aru::windowing::EventType::MouseButtonUp, .mouse_button = aru::windowing::MouseButton::Right}
    }};
    runFrame(rightOut);
    runFrame(rightUp);
    ARU_EXPECT_EQ(state.scene.behaviorGraph().edges().size(), edgesBefore);

    // Right-click empty canvas -> opens GraphContextMenu.
    const auto canvasRect = uiCtx.findWidgetRect(canvasId);
    ARU_EXPECT(canvasRect.has_value());
    if (canvasRect.has_value()) {
        const int32_t ex = static_cast<int32_t>(canvasRect->right() - 60.0f);
        const int32_t ey = static_cast<int32_t>(canvasRect->bottom() - 40.0f);
        const std::array<aru::windowing::Event, 2> rcEmpty{{
            {.type = aru::windowing::EventType::MouseMoved, .mouse_x = ex, .mouse_y = ey},
            {.type = aru::windowing::EventType::MouseButtonDown, .mouse_button = aru::windowing::MouseButton::Right}
        }};
        runFrame(rcEmpty);
        runFrame(rightUp);
        ARU_EXPECT(state.graphContextMenuOpen);
        runFrame({});
        ARU_EXPECT(hasTextContaining(uiCtx, "+ OnTick"));
        ARU_EXPECT(hasTextContaining(uiCtx, "+ Rotate"));
    }

    // focusCameraOnSelectedEntity aligns camera3D.target to selected entity world position.
    state.graphContextMenuOpen = false;
    state.camera3D.target      = {99.0f, 99.0f, 99.0f};
    ed::focusCameraOnSelectedEntity(state);
    const math::Vec3 expectedPos = state.scene.worldPosition(state.selectedEntity);
    ARU_EXPECT(std::abs(state.camera3D.target.x - expectedPos.x) < 1e-4f);
    ARU_EXPECT(std::abs(state.camera3D.target.y - expectedPos.y) < 1e-4f);
    ARU_EXPECT(std::abs(state.camera3D.target.z - expectedPos.z) < 1e-4f);
}

int main() {
    return aru::test::runAllTests();
}
