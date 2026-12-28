#include "test_harness.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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
        const float      w    = std::max(camera.viewportSize.x, 1.0f);
        const float      h    = std::max(camera.viewportSize.y, 1.0f);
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
    ARU_EXPECT(state.playing);
    ARU_EXPECT(!state.wireframePipeline);
    ARU_EXPECT(state.gizmoEnabled);
    ARU_EXPECT(state.gridEnabled);
    ARU_EXPECT_EQ(state.scene.entityCount(), static_cast<size_t>(6u));
    const engine::EntityId pyramid = state.scene.findEntityByName("Pyramid3D");
    ARU_EXPECT(pyramid.isValid());
    ARU_EXPECT_EQ(state.selectedEntity, pyramid);
    ARU_EXPECT_EQ(state.behaviorNodes.size(), static_cast<size_t>(3u));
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

    ARU_EXPECT(ed::setPlaying(state, false).has_value());
    ARU_EXPECT(!state.playing);

    ARU_EXPECT(ed::setDarkTheme(state, false).has_value());
    ARU_EXPECT(!state.darkTheme);

    ARU_EXPECT(ed::setWireframe(state, true).has_value());
    ARU_EXPECT(state.wireframePipeline);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(6u));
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
    ARU_EXPECT(state.playing);

    const auto u4 = state.commandHistory.undo();
    ARU_EXPECT(u4.has_value() && u4.value());
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::Portable);

    const auto u5 = state.commandHistory.undo();
    ARU_EXPECT(u5.has_value() && u5.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Builder);

    const auto u6 = state.commandHistory.undo();
    ARU_EXPECT(u6.has_value() && u6.value());
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Creator);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(0u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(6u));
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
    ARU_EXPECT(!state.playing);

    const auto r5 = state.commandHistory.redo();
    ARU_EXPECT(r5.has_value() && r5.value());
    ARU_EXPECT(!state.darkTheme);

    const auto r6 = state.commandHistory.redo();
    ARU_EXPECT(r6.has_value() && r6.value());
    ARU_EXPECT(state.wireframePipeline);

    ARU_EXPECT_EQ(state.commandHistory.undoCount(), static_cast<size_t>(6u));
    ARU_EXPECT_EQ(state.commandHistory.redoCount(), static_cast<size_t>(0u));
    const auto rExtra = state.commandHistory.redo();
    ARU_EXPECT(rExtra.has_value() && !rExtra.value());

    // RenderGraph pass enable/disable via CommandHistory Undo/Redo
    const auto invalidPassRes = ed::setPassEnabled(state, aru::renderer::invalidRenderPassId, false);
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
    movedTr.rotationEuler                      = {0.0f, 0.75f, 0.0f};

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
    ARU_EXPECT(approxEq(state.scene.transforms().get(restored)->rotationEuler.y, 0.75f));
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
    state.camera3D.viewportSize = {1280.0f, 720.0f};
    state.camera2D.viewportSize = {1280.0f, 720.0f};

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
    ARU_EXPECT(countDrawCommandsOfKind(uiCtx, ui::DrawPrimitiveKind::BezierEdge) >= static_cast<size_t>(2u));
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
        {.type = aru::windowing::EventType::MouseMoved, .mouseX = static_cast<int32_t>(fileCenter.x), .mouseY = static_cast<int32_t>(fileCenter.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouseButton = aru::windowing::MouseButton::Left}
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
        {.type = aru::windowing::EventType::MouseButtonUp, .mouseButton = aru::windowing::MouseButton::Left}
    }};
    ARU_EXPECT(!runFrame(releaseEv).requestExit);

    const math::Vec2 exitCenter = exitRect.center();
    const std::array<aru::windowing::Event, 2> clickExitEv{{
        {.type = aru::windowing::EventType::MouseMoved, .mouseX = static_cast<int32_t>(exitCenter.x), .mouseY = static_cast<int32_t>(exitCenter.y)},
        {.type = aru::windowing::EventType::MouseButtonDown, .mouseButton = aru::windowing::MouseButton::Left}
    }};
    const ed::EditorBuildResult exitBuild = runFrame(clickExitEv);
    ARU_EXPECT(exitBuild.requestExit);
    ARU_EXPECT(!uiCtx.focusedId().isValid());
}

int main() {
    return aru::test::runAllTests();
}
