#include "test_harness.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

import aru.editor;
import aru.renderer;
import aru.ui;
import aru.core;

namespace {
    namespace ed   = aru::editor;
    namespace ui   = aru::ui;
    namespace math = aru::math;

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

ARU_TEST("editor.initEditorWorkspace and CommandHistory Undo/Redo") {
    ed::EditorWorkspaceState state{};
    const auto               initRes = ed::initEditorWorkspace(state);
    ARU_EXPECT(initRes.has_value());
    if (!initRes.has_value()) {
        return;
    }

    // Verify initial state and seeded node graphs
    ARU_EXPECT_EQ(state.layerMode, ed::EditorLayerMode::Creator);
    ARU_EXPECT_EQ(state.targetProfile, ed::TargetBuildProfile::Portable);
    ARU_EXPECT_EQ(state.viewportDimension, ed::ViewportDimension::Mode3D);
    ARU_EXPECT(state.darkTheme);
    ARU_EXPECT(state.playing);
    ARU_EXPECT(!state.wireframePipeline);
    ARU_EXPECT(state.gizmoEnabled);
    ARU_EXPECT(state.gridEnabled);
    ARU_EXPECT_EQ(state.itemVisible.size(), static_cast<size_t>(5u));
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

    // 1. Creator mode (default Visual Behavior tab -> DotGrid + BezierEdge + ViewportTexture + Status Bar)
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

    // 3. Systems mode + Portable profile (DotGrid + BezierEdge + [Vulkan-only] + ViewportTexture)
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

    // Frame 1: populate cached rects and confirm all Creator rows show initially.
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
    ARU_EXPECT(hasExactTextInRect(uiCtx, "Camera", *leftRect));
    ARU_EXPECT(hasExactTextInRect(uiCtx, "Light", *leftRect));

    // Apply case-insensitive sceneSearchFilter ("cam" -> only Camera visible in LeftPanel).
    state.sceneSearchFilter = "cam";
    ARU_EXPECT(!runFrame({}).requestExit);
    ARU_EXPECT(hasExactTextInRect(uiCtx, "Camera", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Pyramid3D", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "PedestalCube", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "OrbitSphere", *leftRect));
    ARU_EXPECT(!hasExactTextInRect(uiCtx, "Light", *leftRect));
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
