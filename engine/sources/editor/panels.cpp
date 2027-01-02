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

        struct MaterialSwatch {
            std::string_view name{};
            aru::math::Vec4  color{};
        };

        inline constexpr std::array<MaterialSwatch, 6> kMaterialSwatches{
            MaterialSwatch{.name = "White", .color = {0.92f, 0.94f, 0.98f, 1.0f}},
            MaterialSwatch{.name = "Cyan", .color = {0.16f, 0.78f, 0.94f, 1.0f}},
            MaterialSwatch{.name = "Gold", .color = {0.96f, 0.74f, 0.22f, 1.0f}},
            MaterialSwatch{.name = "Coral", .color = {0.92f, 0.38f, 0.28f, 1.0f}},
            MaterialSwatch{.name = "Green", .color = {0.24f, 0.80f, 0.48f, 1.0f}},
            MaterialSwatch{.name = "Slate", .color = {0.36f, 0.42f, 0.52f, 1.0f}}
        };

        [[nodiscard]] std::string formatHexRgb(const aru::math::Vec4& c) {
            const auto toByte = [](float v) noexcept -> uint32_t {
                return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
            };
            return std::format("#{:02X}{:02X}{:02X}", toByte(c.x), toByte(c.y), toByte(c.z));
        }

        [[nodiscard]] constexpr aru::ui::Color colorFromVec4(const aru::math::Vec4& v) noexcept {
            return {v.x, v.y, v.z, v.w};
        }

        [[nodiscard]] constexpr aru::ui::Color colorFromPackedRgba8(uint32_t packed) noexcept {
            return aru::ui::Color::fromRgba8(
                static_cast<uint8_t>(packed & 0xFFu),
                static_cast<uint8_t>((packed >> 8u) & 0xFFu),
                static_cast<uint8_t>((packed >> 16u) & 0xFFu),
                255u
            );
        }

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

        [[nodiscard]] bool matchesSubsequenceCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
            if (needle.empty()) {
                return true;
            }
            size_t ni = 0u;
            for (const char hc : haystack) {
                const int hl = std::tolower(static_cast<unsigned char>(hc));
                const int nl = std::tolower(static_cast<unsigned char>(needle[ni]));
                if (hl == nl) {
                    ++ni;
                    if (ni >= needle.size()) {
                        return true;
                    }
                }
            }
            return false;
        }

        enum class PaletteActionId : uint32_t {
            LayoutClassic = 0,
            LayoutWide,
            LayoutFocus,
            LayoutNodeStudio,
            ThemeObsidian,
            ThemeGraphite,
            ThemeLight,
            ThemeWireframe,
            ModeCreator,
            ModeBuilder,
            ModeSystems,
            NewScene,
            SaveScene,
            OpenScene,
            PreviewToggle,
            StopPreview,
            SwitchDimension,
            ToggleGrid,
            ToggleGizmo,
            ToggleWireframe,
            AddCube,
            ReloadShaders,
            ToggleAnimations,
            OpenSettings
        };

        struct PaletteCommand {
            PaletteActionId   id{};
            std::string_view  title{};
            std::string_view  category{};
            aru::ui::UiIconId icon{aru::ui::UiIconId::None};
        };

        inline constexpr std::array<PaletteCommand, 24> kPaletteCommands{
            PaletteCommand{.id = PaletteActionId::LayoutClassic, .title = "Layout: Classic", .category = "Layout", .icon = aru::ui::UiIconId::Layers},
            PaletteCommand{.id = PaletteActionId::LayoutWide, .title = "Layout: Wide", .category = "Layout", .icon = aru::ui::UiIconId::Layers},
            PaletteCommand{.id = PaletteActionId::LayoutFocus, .title = "Layout: Focus", .category = "Layout", .icon = aru::ui::UiIconId::Layers},
            PaletteCommand{.id = PaletteActionId::LayoutNodeStudio, .title = "Layout: Node Studio", .category = "Layout", .icon = aru::ui::UiIconId::Node},
            PaletteCommand{.id = PaletteActionId::ThemeObsidian, .title = "Theme: Obsidian Slate", .category = "Theme", .icon = aru::ui::UiIconId::Palette},
            PaletteCommand{.id = PaletteActionId::ThemeGraphite, .title = "Theme: Graphite Pro", .category = "Theme", .icon = aru::ui::UiIconId::Palette},
            PaletteCommand{.id = PaletteActionId::ThemeLight, .title = "Theme: Light Studio", .category = "Theme", .icon = aru::ui::UiIconId::Palette},
            PaletteCommand{.id = PaletteActionId::ThemeWireframe, .title = "Theme: Wireframe", .category = "Theme", .icon = aru::ui::UiIconId::Palette},
            PaletteCommand{.id = PaletteActionId::ModeCreator, .title = "Mode: Creator", .category = "Mode", .icon = aru::ui::UiIconId::Creator},
            PaletteCommand{.id = PaletteActionId::ModeBuilder, .title = "Mode: Builder", .category = "Mode", .icon = aru::ui::UiIconId::Builder},
            PaletteCommand{.id = PaletteActionId::ModeSystems, .title = "Mode: Systems", .category = "Mode", .icon = aru::ui::UiIconId::Systems},
            PaletteCommand{.id = PaletteActionId::NewScene, .title = "New Scene", .category = "Scene", .icon = aru::ui::UiIconId::Plus},
            PaletteCommand{.id = PaletteActionId::SaveScene, .title = "Save Scene (.arucsn)", .category = "Scene", .icon = aru::ui::UiIconId::Check},
            PaletteCommand{.id = PaletteActionId::OpenScene, .title = "Open Scene (.arucsn)", .category = "Scene", .icon = aru::ui::UiIconId::Search},
            PaletteCommand{.id = PaletteActionId::PreviewToggle, .title = "Preview / Pause", .category = "Scene", .icon = aru::ui::UiIconId::Play},
            PaletteCommand{.id = PaletteActionId::StopPreview, .title = "Stop Preview", .category = "Scene", .icon = aru::ui::UiIconId::Stop},
            PaletteCommand{.id = PaletteActionId::SwitchDimension, .title = "Switch 3D / 2D", .category = "Viewport", .icon = aru::ui::UiIconId::Camera},
            PaletteCommand{.id = PaletteActionId::ToggleGrid, .title = "Toggle Grid", .category = "Viewport", .icon = aru::ui::UiIconId::Layers},
            PaletteCommand{.id = PaletteActionId::ToggleGizmo, .title = "Toggle Gizmo", .category = "Viewport", .icon = aru::ui::UiIconId::Move},
            PaletteCommand{.id = PaletteActionId::ToggleWireframe, .title = "Toggle Wireframe", .category = "Viewport", .icon = aru::ui::UiIconId::Cube},
            PaletteCommand{.id = PaletteActionId::AddCube, .title = "Add Cube Entity", .category = "Scene", .icon = aru::ui::UiIconId::Cube},
            PaletteCommand{.id = PaletteActionId::ReloadShaders, .title = "Reload Shaders", .category = "Tools", .icon = aru::ui::UiIconId::Refresh},
            PaletteCommand{.id = PaletteActionId::ToggleAnimations, .title = "Toggle UI Animations", .category = "Settings", .icon = aru::ui::UiIconId::Settings},
            PaletteCommand{.id = PaletteActionId::OpenSettings, .title = "Open Editor Settings", .category = "Settings", .icon = aru::ui::UiIconId::Settings}
        };

        void executePaletteAction(
            PaletteActionId       actionId,
            EditorWorkspaceState& state,
            EditorBuildResult&    result
        ) {
            switch (actionId) {
                case PaletteActionId::LayoutClassic:
                    applyLayoutPreset(state, EditorLayoutPreset::Classic);
                    break;
                case PaletteActionId::LayoutWide:
                    applyLayoutPreset(state, EditorLayoutPreset::Wide);
                    break;
                case PaletteActionId::LayoutFocus:
                    applyLayoutPreset(state, EditorLayoutPreset::Focus);
                    break;
                case PaletteActionId::LayoutNodeStudio:
                    applyLayoutPreset(state, EditorLayoutPreset::NodeStudio);
                    break;
                case PaletteActionId::ThemeObsidian:
                    applyThemePreset(state, EditorThemePreset::ObsidianSlate);
                    break;
                case PaletteActionId::ThemeGraphite:
                    applyThemePreset(state, EditorThemePreset::GraphitePro);
                    break;
                case PaletteActionId::ThemeLight:
                    applyThemePreset(state, EditorThemePreset::LightStudio);
                    break;
                case PaletteActionId::ThemeWireframe:
                    applyThemePreset(state, EditorThemePreset::Wireframe);
                    break;
                case PaletteActionId::ModeCreator:
                    static_cast<void>(setLayerMode(state, EditorLayerMode::Creator));
                    break;
                case PaletteActionId::ModeBuilder:
                    static_cast<void>(setLayerMode(state, EditorLayerMode::Builder));
                    break;
                case PaletteActionId::ModeSystems:
                    static_cast<void>(setLayerMode(state, EditorLayerMode::Systems));
                    break;
                case PaletteActionId::NewScene:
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
                    pushEditorToast(state, "New scene created");
                    break;
                case PaletteActionId::SaveScene:
                    if (saveActiveScene(state).has_value()) {
                        pushEditorToast(state, "Scene saved");
                    }
                    else {
                        pushEditorToast(state, "Save scene failed", true);
                    }
                    break;
                case PaletteActionId::OpenScene:
                    if (loadActiveScene(state).has_value()) {
                        pushEditorToast(state, "Scene loaded");
                    }
                    else {
                        pushEditorToast(state, "Open scene failed", true);
                    }
                    break;
                case PaletteActionId::PreviewToggle:
                    if (state.previewState == PreviewState::Previewing) {
                        pausePreview(state);
                    }
                    else {
                        static_cast<void>(startPreview(state));
                    }
                    break;
                case PaletteActionId::StopPreview:
                    static_cast<void>(stopPreview(state));
                    break;
                case PaletteActionId::SwitchDimension: {
                    const ViewportDimension nextDim = (state.viewportDimension == ViewportDimension::Mode3D)
                        ? ViewportDimension::Mode2D
                        : ViewportDimension::Mode3D;
                    static_cast<void>(setViewportDimension(state, nextDim));
                    break;
                }
                case PaletteActionId::ToggleGrid:
                    static_cast<void>(setPassEnabled(state, state.grid3dPassId, !state.gridEnabled));
                    break;
                case PaletteActionId::ToggleGizmo:
                    static_cast<void>(setPassEnabled(state, state.gizmo3dPassId, !state.gizmoEnabled));
                    break;
                case PaletteActionId::ToggleWireframe:
                    static_cast<void>(setWireframe(state, !state.wireframePipeline));
                    break;
                case PaletteActionId::AddCube:
                    static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Cube));
                    pushEditorToast(state, "Cube entity added");
                    break;
                case PaletteActionId::ReloadShaders:
                    result.requestReloadShaders = true;
                    pushEditorToast(state, "Reloading shaders...");
                    break;
                case PaletteActionId::ToggleAnimations:
                    state.uiAnimationsEnabled = !state.uiAnimationsEnabled;
                    pushEditorToast(state, state.uiAnimationsEnabled ? "UI Animations: ON" : "UI Animations: OFF");
                    break;
                case PaletteActionId::OpenSettings:
                    state.settingsPopoverOpen = true;
                    break;
                default:
                    break;
            }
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
                .padding        = aru::math::EdgeInsets::symmetric(6.0f, 2.0f),
                .gap            = 4.0f,
                .crossAlign     = aru::ui::LayoutAlign::Center,
                .drawBackground = true,
                .drawBorder     = true,
                .surface        = aru::ui::PanelSurface::TopBar
            });

            const bool isPreviewing = (state.previewState == PreviewState::Previewing);
            const bool isPaused     = (state.previewState == PreviewState::Paused);
            if (aru::ui::button(ui, "Preview", aru::ui::ButtonDesc{
                    .selected  = isPreviewing,
                    .tone      = isPreviewing ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                    .icon      = aru::ui::UiIconId::Play,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Preview Behavior"
                }).clicked) {
                static_cast<void>(startPreview(state));
            }
            if (aru::ui::button(ui, "Pause", aru::ui::ButtonDesc{
                    .selected  = isPaused,
                    .tone      = isPaused ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Default,
                    .icon      = aru::ui::UiIconId::Pause,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Pause Preview"
                }).clicked) {
                pausePreview(state);
            }
            if (aru::ui::button(ui, "Stop", aru::ui::ButtonDesc{
                    .selected  = false,
                    .tone      = aru::ui::ButtonTone::Default,
                    .icon      = aru::ui::UiIconId::Stop,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Stop Preview"
                }).clicked) {
                static_cast<void>(stopPreview(state));
            }
            aru::ui::separatorVertical(ui, 18.0f);

            aru::ui::labelStyled(ui, "Triggers:", aru::ui::UiFontStyle::MonoSmall, theme.textMuted);
            if (aru::ui::button(ui, "+Tick", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add OnTick Trigger"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnTick));
            }
            if (aru::ui::button(ui, "+Hold", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add OnKeyHeld Trigger"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnKeyHeld));
            }
            if (aru::ui::button(ui, "+Press", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add OnKeyPressed Trigger"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::OnKeyPressed));
            }
            aru::ui::separatorVertical(ui, 18.0f);

            aru::ui::labelStyled(ui, "Actions:", aru::ui::UiFontStyle::MonoSmall, theme.textMuted);
            if (aru::ui::button(ui, "+Rot", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add Rotate Action"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::RotateEntity));
            }
            if (aru::ui::button(ui, "+Mov", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add Move Action"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::MoveEntity));
            }
            if (aru::ui::button(ui, "+Clr", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add SetColor Action"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::SetColor));
            }
            if (aru::ui::button(ui, "+Vis", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall, .tooltip = "Add ToggleVisible Action"}).clicked) {
                static_cast<void>(addBehaviorNode(state, aru::engine::BehaviorNodeKind::ToggleVisible));
            }
            aru::ui::separatorVertical(ui, 18.0f);

            const bool linkPending = (state.pendingLinkFromNodeId != 0u);
            if (aru::ui::button(ui, "Link", aru::ui::ButtonDesc{
                    .selected  = linkPending,
                    .tone      = linkPending ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Ghost,
                    .icon      = aru::ui::UiIconId::Node,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Link Selected Node"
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
            if (aru::ui::button(ui, "Unlink", aru::ui::ButtonDesc{
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Remove Outgoing Links"
                }).clicked) {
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
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .icon      = aru::ui::UiIconId::Trash,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Delete Selected Node"
                }).clicked) {
                if (state.selectedBehaviorNodeId != 0u) {
                    static_cast<void>(removeBehaviorNode(state, state.selectedBehaviorNodeId));
                }
            }

            const auto                             nodesSpan = state.scene.behaviorGraph().nodes();
            const auto                             edgesSpan = state.scene.behaviorGraph().edges();
            std::vector<aru::engine::BehaviorNode> nodesSnapshot(nodesSpan.begin(), nodesSpan.end());
            std::vector<aru::engine::BehaviorEdge> edgesSnapshot(edgesSpan.begin(), edgesSpan.end());

            aru::ui::spacer(ui);
            if (linkPending) {
                aru::ui::badge(
                    ui,
                    std::format("Linking #{} -> Target", state.pendingLinkFromNodeId),
                    theme.accentSecondary,
                    aru::ui::UiIconId::Node
                );
            }
            else {
                aru::ui::badge(
                    ui,
                    std::format("{}N / {}E", nodesSnapshot.size(), edgesSnapshot.size()),
                    theme.textSecondary,
                    aru::ui::UiIconId::Node
                );
            }
            if (aru::ui::button(ui, "Fit", aru::ui::ButtonDesc{
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .icon      = aru::ui::UiIconId::Search,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Reset / Fit Graph View"
                }).clicked) {
                state.requestFitBehaviorCanvas = true;
            }
            aru::ui::endPanel(ui);

            auto findSnapshotNode = [&](uint32_t nodeId) noexcept -> const aru::engine::BehaviorNode* {
                for (const aru::engine::BehaviorNode& n : nodesSnapshot) {
                    if (n.id == nodeId) {
                        return &n;
                    }
                }
                return nullptr;
            };

            if (state.requestFitBehaviorCanvas) {
                aru::ui::resetGraphCanvasView(ui, "BehaviorCanvas");
                state.requestFitBehaviorCanvas = false;
            }

            const auto& in = ui.input();
            const bool  leftReleased = in.isMouseButtonReleased(aru::windowing::MouseButton::Left);

            aru::ui::beginGraphCanvas(ui, "BehaviorCanvas");
            for (const aru::engine::BehaviorEdge& edge : edgesSnapshot) {
                const aru::engine::BehaviorNode* fromNode = findSnapshotNode(edge.from_node_id);
                const aru::engine::BehaviorNode* toNode   = findSnapshotNode(edge.to_node_id);
                if (fromNode != nullptr && toNode != nullptr) {
                    aru::ui::Color edgeCol = theme.nodeTransformTop;
                    if (!fromNode->enabled) {
                        edgeCol = theme.borderStrong;
                    }
                    else if (aru::engine::isBehaviorTrigger(fromNode->kind)) {
                        edgeCol = theme.nodeTriggerTop;
                    }
                    else if (fromNode->kind == aru::engine::BehaviorNodeKind::SetColor ||
                             fromNode->kind == aru::engine::BehaviorNodeKind::ToggleVisible) {
                        edgeCol = theme.nodeMaterialTop;
                    }
                    const aru::math::Vec2 fromPos{fromNode->editor_position.x + nodeSize.x, fromNode->editor_position.y + nodeSize.y * 0.5f};
                    const aru::math::Vec2 toPos{toNode->editor_position.x, toNode->editor_position.y + nodeSize.y * 0.5f};
                    aru::ui::graphEdge(ui, fromPos, toPos, edgeCol);
                }
            }

            // Live preview wire while linking from an output port or Link button.
            if (state.pendingLinkFromNodeId != 0u) {
                if (const aru::engine::BehaviorNode* fromNode = findSnapshotNode(state.pendingLinkFromNodeId); fromNode != nullptr) {
                    const aru::math::Vec2 fromPos{fromNode->editor_position.x + nodeSize.x, fromNode->editor_position.y + nodeSize.y * 0.5f};
                    aru::ui::graphEdge(ui, fromPos, state.lastBehaviorMouseWorldPos, theme.accentSecondary);
                }
            }

            bool dropConnectedThisFrame = false;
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
                nodeDesc.selected             = (state.selectedBehaviorNodeId == node.id);
                nodeDesc.linkingSource        = (state.pendingLinkFromNodeId == node.id);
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
                if (nodeRes.outputPortPressed) {
                    state.pendingLinkFromNodeId  = node.id;
                    state.pendingLinkDragActive  = true;
                    state.selectedBehaviorNodeId = node.id;
                    state.graphContextMenuOpen   = false;
                }
                else if (state.pendingLinkDragActive && leftReleased &&
                         (nodeRes.hovered || nodeRes.inputPortHovered) &&
                         state.pendingLinkFromNodeId != 0u && state.pendingLinkFromNodeId != node.id) {
                    const auto linkRes = connectBehaviorNodes(state, state.pendingLinkFromNodeId, node.id);
                    if (linkRes.has_value()) {
                        pushEditorToast(state, "Nodes linked");
                    }
                    else {
                        appendConsoleLog(state, std::format("[Behavior] Link rejected: {}", linkRes.error().message));
                        pushEditorToast(state, "Link rejected", true);
                    }
                    state.pendingLinkFromNodeId = 0u;
                    state.pendingLinkDragActive = false;
                    dropConnectedThisFrame      = true;
                }
                if (nodeRes.outputPortRightClicked) {
                    std::vector<aru::engine::BehaviorEdge> outgoing{};
                    for (const aru::engine::BehaviorEdge& edge : state.scene.behaviorGraph().edges()) {
                        if (edge.from_node_id == node.id) {
                            outgoing.push_back(edge);
                        }
                    }
                    for (const aru::engine::BehaviorEdge& edge : outgoing) {
                        static_cast<void>(disconnectBehaviorNodes(state, edge.from_node_id, edge.to_node_id));
                    }
                    if (!outgoing.empty()) {
                        pushEditorToast(state, "Unlinked output");
                    }
                }
                else if (nodeRes.inputPortRightClicked) {
                    std::vector<aru::engine::BehaviorEdge> incoming{};
                    for (const aru::engine::BehaviorEdge& edge : state.scene.behaviorGraph().edges()) {
                        if (edge.to_node_id == node.id) {
                            incoming.push_back(edge);
                        }
                    }
                    for (const aru::engine::BehaviorEdge& edge : incoming) {
                        static_cast<void>(disconnectBehaviorNodes(state, edge.from_node_id, edge.to_node_id));
                    }
                    if (!incoming.empty()) {
                        pushEditorToast(state, "Unlinked input");
                    }
                }
                else if (nodeRes.rightClicked) {
                    state.selectedBehaviorNodeId     = node.id;
                    state.graphContextMenuNodeId     = node.id;
                    state.graphContextMenuScreenPos  = {static_cast<float>(in.mouseX()), static_cast<float>(in.mouseY())};
                    state.graphContextMenuWorldPos   = node.editor_position;
                    state.graphContextMenuOpen       = true;
                    state.settingsPopoverOpen        = false;
                    state.materialPickerOpen         = false;
                }
                if (nodeRes.clicked) {
                    if (state.pendingLinkFromNodeId != 0u && state.pendingLinkFromNodeId != node.id) {
                        const auto linkRes = connectBehaviorNodes(state, state.pendingLinkFromNodeId, node.id);
                        if (linkRes.has_value()) {
                            pushEditorToast(state, "Nodes linked");
                        }
                        else {
                            appendConsoleLog(state, std::format("[Behavior] Link rejected: {}", linkRes.error().message));
                            pushEditorToast(state, "Link rejected", true);
                        }
                        state.pendingLinkFromNodeId = 0u;
                        state.pendingLinkDragActive = false;
                    }
                    state.selectedBehaviorNodeId = node.id;
                }
                if (nodeRes.doubleClicked &&
                    (node.kind == aru::engine::BehaviorNodeKind::OnKeyHeld ||
                     node.kind == aru::engine::BehaviorNodeKind::OnKeyPressed)) {
                    const aru::engine::BehaviorNode oldNode = node;
                    aru::engine::BehaviorNode       edited  = oldNode;
                    edited.kind = (oldNode.kind == aru::engine::BehaviorNodeKind::OnKeyHeld)
                        ? aru::engine::BehaviorNodeKind::OnKeyPressed
                        : aru::engine::BehaviorNodeKind::OnKeyHeld;
                    static_cast<void>(updateBehaviorNode(state, oldNode, edited));
                    pushEditorToast(state, edited.kind == aru::engine::BehaviorNodeKind::OnKeyHeld ? "Mode: Hold" : "Mode: Press");
                }
            }
            const aru::ui::GraphCanvasResult canvasRes = aru::ui::endGraphCanvas(ui);
            state.behaviorCanvasHovered     = canvasRes.hovered;
            state.lastBehaviorMouseWorldPos = canvasRes.mouseWorldPos;
            if (state.pendingLinkDragActive && leftReleased && !dropConnectedThisFrame) {
                state.pendingLinkDragActive = false;
                state.pendingLinkFromNodeId = 0u;
            }
            if (canvasRes.doubleClickedEmpty) {
                aru::ui::resetGraphCanvasView(ui, "BehaviorCanvas");
                pushEditorToast(state, "Graph view reset");
            }
            if (canvasRes.rightClickedEmpty) {
                state.graphContextMenuOpen      = true;
                state.graphContextMenuNodeId    = 0u;
                state.graphContextMenuScreenPos = canvasRes.mouseScreenPos;
                state.graphContextMenuWorldPos  = canvasRes.mouseWorldPos;
                state.settingsPopoverOpen       = false;
                state.materialPickerOpen        = false;
            }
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
                    .crossAlign     = aru::ui::LayoutAlign::Center,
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
            struct AssetEntry {
                std::string_view kindTag{};
                std::string_view path{};
                std::string_view note{};
                bool             isShader{true};
            };
            constexpr std::array<AssetEntry, 7> assets{
                AssetEntry{"SLANG", "shaders/mesh3d.slang", "Vertex + Fragment BDA", true},
                AssetEntry{"SLANG", "shaders/grid3d.slang", "Infinite Floor Grid", true},
                AssetEntry{"SLANG", "shaders/gizmo3d.slang", "Transform + Triad", true},
                AssetEntry{"SLANG", "shaders/sprite2d.slang", "Instanced + Bindless", true},
                AssetEntry{"SLANG", "shaders/triangle.slang", "Vertex + Fragment", true},
                AssetEntry{"SLANG", "shaders/ui.slang", "SDF + Bindless", true},
                AssetEntry{"FONT", "editor://font_atlas", "TTF 512x512 / fallback", false}
            };

            aru::ui::beginScrollRegion(ui, "AssetScroll", aru::ui::ScrollRegionDesc{
                .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                .gap     = 4.0f
            });
            for (size_t i = 0u; i < assets.size(); ++i) {
                const AssetEntry& asset = assets[i];
                const std::string rowId = std::format("AssetRow{}", i);
                aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(24.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(6.0f, 0.0f),
                    .gap            = 8.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = (i % 2u == 0u),
                    .drawBorder     = false,
                    .surface        = aru::ui::PanelSurface::Canvas
                });
                aru::ui::badge(ui, asset.kindTag, asset.isShader ? theme.accentPrimary : theme.accentSecondary);
                aru::ui::labelStyled(ui, asset.path, aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                aru::ui::spacer(ui);
                aru::ui::labelStyled(ui, asset.note, aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                aru::ui::endPanel(ui);
            }
            aru::ui::endScrollRegion(ui);
        }
    }

    aru::ui::ThemeTokens themeTokensForPreset(EditorThemePreset preset) noexcept {
        switch (preset) {
            case EditorThemePreset::GraphitePro:
                return aru::ui::graphiteProTheme();
            case EditorThemePreset::LightStudio:
                return aru::ui::lightStudioTheme();
            case EditorThemePreset::Wireframe:
                return aru::ui::wireframeNeutralTheme();
            case EditorThemePreset::ObsidianSlate:
            default:
                return aru::ui::darkDefaultTheme();
        }
    }

    void applyThemePreset(EditorWorkspaceState& state, EditorThemePreset preset) {
        state.themePreset = preset;
        state.darkTheme   = (preset != EditorThemePreset::Wireframe);
        ++state.themeCrossFadeGeneration;
        pushEditorToast(state, std::format("Theme: {}", editorThemePresetName(preset)));
    }

    void focusCameraOnSelectedEntity(EditorWorkspaceState& state) noexcept {
        if (!state.scene.isAlive(state.selectedEntity)) {
            return;
        }
        const aru::math::Vec3 worldPos = state.scene.worldPosition(state.selectedEntity);
        if (state.viewportDimension == ViewportDimension::Mode3D) {
            state.camera3D.target = worldPos;
        }
        else {
            state.camera2D.position = {worldPos.x, worldPos.y};
        }
        state.focusCameraOnSelectedRequested = true;
        pushEditorToast(state, std::format("Focused: {}", entityDisplayName(state.scene, state.selectedEntity)));
    }

    void pushEditorToast(EditorWorkspaceState& state, std::string message, bool isError) {
        constexpr size_t maxToasts = 3u;
        if (state.toasts.size() >= maxToasts) {
            state.toasts.erase(state.toasts.begin());
        }
        state.toasts.push_back(EditorToast{
            .message          = std::move(message),
            .remainingSeconds = 2.6f,
            .isError          = isError
        });
    }

    void applyLayoutPreset(EditorWorkspaceState& state, EditorLayoutPreset preset) noexcept {
        state.layoutConfig.layoutPreset = preset;
        switch (preset) {
            case EditorLayoutPreset::Classic:
                state.leftSplitRatio   = 0.21f;
                state.rightSplitRatio  = 0.77f;
                state.bottomSplitRatio = 0.68f;
                break;
            case EditorLayoutPreset::Wide:
                state.leftSplitRatio   = 0.22f;
                state.rightSplitRatio  = 0.72f;
                state.bottomSplitRatio = 0.74f;
                break;
            case EditorLayoutPreset::Focus:
                state.rightSplitRatio  = 0.80f;
                state.bottomSplitRatio = 0.85f;
                break;
            case EditorLayoutPreset::NodeStudio:
                state.leftSplitRatio   = 0.19f;
                state.rightSplitRatio  = 0.78f;
                state.bottomSplitRatio = 0.48f;
                break;
            default:
                break;
        }
        pushEditorToast(state, std::format("Layout: {}", editorLayoutPresetName(preset)));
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
                pushEditorToast(state, "New scene created");
            }
            if (aru::ui::menuItem(ui, "Save Scene (.arucsn)")) {
                if (saveActiveScene(state).has_value()) {
                    pushEditorToast(state, "Scene saved");
                }
                else {
                    pushEditorToast(state, "Save scene failed", true);
                }
            }
            if (aru::ui::menuItem(ui, "Open Scene (.arucsn)")) {
                if (loadActiveScene(state).has_value()) {
                    pushEditorToast(state, "Scene loaded");
                }
                else {
                    pushEditorToast(state, "Open scene failed", true);
                }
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
            if (aru::ui::menuItem(ui, "Command Palette", "Ctrl+K")) {
                state.commandPaletteOpen          = true;
                state.commandPaletteJustOpened    = true;
                state.commandPaletteSelectedIndex = 0u;
                state.commandPaletteQuery.clear();
                state.settingsPopoverOpen         = false;
                state.materialPickerOpen          = false;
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
                pushEditorToast(state, "Reloading shaders...");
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
            aru::ui::menuSeparator(ui);
            if (aru::ui::menuItem(ui, "Layout: Classic")) {
                applyLayoutPreset(state, EditorLayoutPreset::Classic);
            }
            if (aru::ui::menuItem(ui, "Layout: Wide")) {
                applyLayoutPreset(state, EditorLayoutPreset::Wide);
            }
            if (aru::ui::menuItem(ui, "Layout: Focus")) {
                applyLayoutPreset(state, EditorLayoutPreset::Focus);
            }
            if (aru::ui::menuItem(ui, "Layout: Node Studio")) {
                applyLayoutPreset(state, EditorLayoutPreset::NodeStudio);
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
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::TopBar,
            .sharpCorners   = true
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
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Segmented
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
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Segmented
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
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Segmented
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

        if (aru::ui::button(ui, "Search (Ctrl+K)", aru::ui::ButtonDesc{
                .tone      = aru::ui::ButtonTone::Ghost,
                .icon      = aru::ui::UiIconId::Search,
                .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                .tooltip   = "Command Palette (Ctrl+K)"
            }).clicked) {
            state.commandPaletteOpen          = true;
            state.commandPaletteJustOpened    = true;
            state.commandPaletteSelectedIndex = 0u;
            state.commandPaletteQuery.clear();
            state.settingsPopoverOpen         = false;
            state.materialPickerOpen          = false;
            state.graphContextMenuOpen        = false;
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
        constexpr std::array<std::string_view, 4> themeOptions{"Obsidian Slate", "Graphite Pro", "Light Studio", "Wireframe"};
        uint32_t themeIndex = static_cast<uint32_t>(state.themePreset);
        if (aru::ui::dropdown(ui, "ThemePresetDropdown", themeOptions, themeIndex, aru::ui::SizeSpec::fill())) {
            applyThemePreset(state, static_cast<EditorThemePreset>(themeIndex));
        }

        // Placed before layout toggles so the opened dropdown popup stays inside SettingsPopover bounds.
        aru::ui::labelStyled(ui, "Layout Preset", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        constexpr std::array<std::string_view, 4> layoutOptions{"Classic", "Wide", "Focus", "Node Studio"};
        uint32_t layoutIndex = static_cast<uint32_t>(state.layoutConfig.layoutPreset);
        if (aru::ui::dropdown(ui, "LayoutPresetDropdown", layoutOptions, layoutIndex, aru::ui::SizeSpec::fill())) {
            applyLayoutPreset(state, static_cast<EditorLayoutPreset>(layoutIndex));
        }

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

        if (aru::ui::toggle(ui, "UI Animations", state.uiAnimationsEnabled)) {
            ui.setReducedMotion(!state.uiAnimationsEnabled);
        }

        ui.popId();
    }

    void buildSettingsPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result) {
        if (!state.settingsPopoverOpen) {
            return;
        }

        constexpr float popW = 284.0f;
        constexpr float popH = 372.0f;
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
            .crossAlign     = aru::ui::LayoutAlign::Center,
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

    void buildMaterialColorPickerPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state) {
        if (!state.materialPickerOpen) {
            return;
        }
        const aru::engine::MeshRendererComponent* mesh = state.scene.isAlive(state.selectedEntity)
            ? state.scene.meshRenderers().get(state.selectedEntity)
            : nullptr;
        if (mesh == nullptr) {
            state.materialPickerOpen = false;
            return;
        }

        constexpr float popW = 264.0f;
        constexpr float popH = 228.0f;
        aru::math::Rect popRect{720.0f, 220.0f, popW, popH};
        if (!state.materialPickerButtonRect.empty()) {
            const float x = std::max(8.0f, state.materialPickerButtonRect.x - popW - 8.0f);
            const float y = std::max(40.0f, state.materialPickerButtonRect.y - 40.0f);
            popRect       = {x, y, popW, popH};
        }

        const aru::ui::ThemeTokens theme       = ui.theme();
        const aru::ui::SharedElementSnapshot heroSnap = ui.animations().animateSharedElement(
            aru::ui::makeWidgetId("MaterialPickerHero"),
            popRect,
            theme.radiusMd,
            theme.bgElevated,
            aru::ui::springSmooth()
        );
        const aru::math::Rect animatedPopRect = heroSnap.valid ? heroSnap.rect : popRect;
        const aru::math::Vec4      oldColor    = mesh->color;
        const aru::math::Vec4      oldRimColor = mesh->rim_color;
        const float                oldRimPower = mesh->rim_power;
        aru::math::Vec4            edited      = oldColor;
        bool                       changed     = false;

        aru::ui::beginOverlayPanel(ui, "MaterialColorPickerPopover", animatedPopRect, aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fixed(animatedPopRect.width),
            .height         = aru::ui::SizeSpec::fixed(animatedPopRect.height),
            .padding        = aru::math::EdgeInsets::uniform(8.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .surface        = aru::ui::PanelSurface::Elevated
        });

        aru::ui::beginPanel(ui, "PickerHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = {},
            .gap            = 6.0f,
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = false,
            .drawBorder     = false
        });
        aru::ui::icon(ui, aru::ui::UiIconId::Palette, 14.0f, theme.accentPrimary);
        aru::ui::labelStyled(ui, "Material Color", aru::ui::UiFontStyle::Heading, theme.textPrimary);
        aru::ui::spacer(ui);
        aru::ui::labelStyled(ui, formatHexRgb(oldColor), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::endPanel(ui);

        aru::ui::separatorHorizontal(ui);

        static_cast<void>(aru::ui::colorSwatch(
            ui,
            "PickerPreview",
            colorFromVec4(oldColor),
            aru::ui::ColorSwatchDesc{
                .selected = false,
                .width    = aru::ui::SizeSpec::fill(),
                .height   = 26.0f
            }
        ));

        const aru::ui::Color colR = aru::ui::Color::fromRgba8(232, 84, 92, 255);
        const aru::ui::Color colG = aru::ui::Color::fromRgba8(76, 201, 126, 255);
        const aru::ui::Color colB = aru::ui::Color::fromRgba8(59, 158, 255, 255);
        if (aru::ui::sliderFloatRow(ui, "Red", edited.x, 0.0f, 1.0f, std::format("{:.0f}", edited.x * 255.0f), colR)) {
            changed = true;
        }
        if (aru::ui::sliderFloatRow(ui, "Green", edited.y, 0.0f, 1.0f, std::format("{:.0f}", edited.y * 255.0f), colG)) {
            changed = true;
        }
        if (aru::ui::sliderFloatRow(ui, "Blue", edited.z, 0.0f, 1.0f, std::format("{:.0f}", edited.z * 255.0f), colB)) {
            changed = true;
        }

        aru::ui::beginPanel(ui, "PickerPresets", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = {},
            .gap            = 4.0f,
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = false,
            .drawBorder     = false
        });
        for (const MaterialSwatch& swatch : kMaterialSwatches) {
            const bool isActive = (std::abs(oldColor.x - swatch.color.x) < 0.03f &&
                                   std::abs(oldColor.y - swatch.color.y) < 0.03f &&
                                   std::abs(oldColor.z - swatch.color.z) < 0.03f);
            if (aru::ui::colorSwatch(
                    ui,
                    swatch.name,
                    colorFromVec4(swatch.color),
                    aru::ui::ColorSwatchDesc{
                        .selected = isActive,
                        .width    = aru::ui::SizeSpec::fill(),
                        .height   = 22.0f,
                        .tooltip  = swatch.name
                    }
                ).clicked) {
                edited  = swatch.color;
                changed = true;
            }
        }
        aru::ui::endPanel(ui);

        aru::ui::endOverlayPanel(ui);

        if (changed) {
            static_cast<void>(setEntityMaterial(
                state,
                state.selectedEntity,
                oldColor,
                oldRimColor,
                oldRimPower,
                edited,
                oldRimColor,
                oldRimPower
            ));
        }

        if (aru::ui::shouldCloseOverlay(ui, popRect, state.materialPickerButtonRect)) {
            state.materialPickerOpen = false;
        }
    }

    void buildCommandPaletteOverlay(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        EditorBuildResult&          result
    ) {
        if (!state.commandPaletteOpen) {
            return;
        }

        const aru::ui::ThemeTokens theme       = ui.theme();
        const auto                 rootRectOpt = ui.findWidgetRect(aru::ui::makeWidgetId("__aru_ui_root"));
        const aru::math::Rect      vp          = rootRectOpt.has_value()
            ? *rootRectOpt
            : aru::math::Rect{0.0f, 0.0f, 1280.0f, 720.0f};

        constexpr float palW = 520.0f;
        constexpr float palH = 340.0f;
        const aru::math::Rect palRect{
            vp.x + std::max(8.0f, (vp.width - palW) * 0.5f),
            vp.y + std::max(28.0f, (vp.height - palH) * 0.25f),
            std::min(palW, std::max(240.0f, vp.width - 16.0f)),
            std::min(palH, std::max(180.0f, vp.height - 40.0f))
        };

        std::vector<const PaletteCommand*> filtered{};
        filtered.reserve(kPaletteCommands.size());
        for (const PaletteCommand& cmd : kPaletteCommands) {
            if (containsCaseInsensitive(cmd.title, state.commandPaletteQuery) ||
                containsCaseInsensitive(cmd.category, state.commandPaletteQuery) ||
                matchesSubsequenceCaseInsensitive(cmd.title, state.commandPaletteQuery)) {
                filtered.push_back(&cmd);
            }
        }

        const auto& in = ui.input();
        if (!filtered.empty()) {
            const uint32_t count = static_cast<uint32_t>(filtered.size());
            if (state.commandPaletteSelectedIndex >= count) {
                state.commandPaletteSelectedIndex = count - 1u;
            }
            if (in.isKeyPressed(aru::windowing::KeyCode::Down)) {
                state.commandPaletteSelectedIndex = (state.commandPaletteSelectedIndex + 1u) % count;
            }
            else if (in.isKeyPressed(aru::windowing::KeyCode::Up)) {
                state.commandPaletteSelectedIndex = (state.commandPaletteSelectedIndex + count - 1u) % count;
            }
        }
        else {
            state.commandPaletteSelectedIndex = 0u;
        }

        bool executedFromEnter = false;
        if (!filtered.empty() && in.isKeyPressed(aru::windowing::KeyCode::Enter)) {
            executePaletteAction(filtered[state.commandPaletteSelectedIndex]->id, state, result);
            state.commandPaletteOpen = false;
            executedFromEnter        = true;
            return;
        }

        aru::ui::beginOverlayPanel(ui, "CommandPaletteOverlay", palRect, aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fixed(palRect.width),
            .height         = aru::ui::SizeSpec::fixed(palRect.height),
            .padding        = aru::math::EdgeInsets::uniform(10.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .surface        = aru::ui::PanelSurface::Elevated
        });

        aru::ui::beginPanel(ui, "PaletteHeader", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Row,
            .width          = aru::ui::SizeSpec::fill(),
            .height         = aru::ui::SizeSpec::fixed(24.0f),
            .padding        = {},
            .gap            = 6.0f,
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = false,
            .drawBorder     = false
        });
        aru::ui::icon(ui, aru::ui::UiIconId::Search, 14.0f, theme.accentPrimary);
        aru::ui::labelStyled(ui, "Command Palette", aru::ui::UiFontStyle::Heading, theme.textPrimary);
        aru::ui::spacer(ui);
        aru::ui::badge(ui, "Esc", theme.textSecondary);
        aru::ui::endPanel(ui);

        if (aru::ui::searchBox(ui, "CommandPaletteSearch", "Type a command...", state.commandPaletteQuery, 64u)) {
            state.commandPaletteSelectedIndex = 0u;
        }
        if (state.commandPaletteJustOpened) {
            const auto searchId = aru::ui::makeWidgetId(
                "CommandPaletteSearch",
                aru::ui::makeWidgetId("CommandPaletteOverlay")
            );
            ui.setFocusedId(searchId);
            state.commandPaletteJustOpened = false;
        }

        aru::ui::separatorHorizontal(ui);

        aru::ui::beginScrollRegion(ui, "CommandPaletteResults", aru::ui::ScrollRegionDesc{
            .width  = aru::ui::SizeSpec::fill(),
            .height = aru::ui::SizeSpec::fill(),
            .gap    = 3.0f
        });

        if (filtered.empty()) {
            aru::ui::labelStyled(ui, "No matching commands", aru::ui::UiFontStyle::Body, theme.textMuted);
        }
        else {
            for (uint32_t i = 0u; i < static_cast<uint32_t>(filtered.size()); ++i) {
                const PaletteCommand& cmd        = *filtered[i];
                const bool            isSelected = (i == state.commandPaletteSelectedIndex);
                const std::string     rowScope   = std::format("PalRow{}", i);
                ui.pushId(rowScope);
                aru::ui::beginPanel(ui, "Row", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(4.0f, 0.0f),
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = false,
                    .drawBorder     = false
                });
                if (aru::ui::button(ui, cmd.title, aru::ui::ButtonDesc{
                        .selected      = isSelected,
                        .tone          = aru::ui::ButtonTone::Ghost,
                        .width         = aru::ui::SizeSpec::fill(),
                        .alignLeft     = true,
                        .icon          = cmd.icon,
                        .accentBarLeft = true
                    }).clicked) {
                    executePaletteAction(cmd.id, state, result);
                    state.commandPaletteOpen = false;
                    aru::ui::endPanel(ui);
                    ui.popId();
                    break;
                }
                aru::ui::badge(ui, cmd.category, isSelected ? theme.accentPrimary : theme.textSecondary);
                aru::ui::endPanel(ui);
                ui.popId();
            }
        }

        aru::ui::endScrollRegion(ui);
        aru::ui::endOverlayPanel(ui);

        if (!executedFromEnter && aru::ui::shouldCloseOverlay(ui, palRect, {})) {
            state.commandPaletteOpen = false;
        }
    }

    void buildGraphContextMenuOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state) {
        if (!state.graphContextMenuOpen) {
            return;
        }

        const aru::ui::ThemeTokens theme     = ui.theme();
        const bool                 isNodeCtx = (state.graphContextMenuNodeId != 0u);
        constexpr float            menuW     = 200.0f;
        const float                menuH     = isNodeCtx ? 156.0f : 238.0f;
        const aru::math::Rect      menuRect{
            state.graphContextMenuScreenPos.x,
            state.graphContextMenuScreenPos.y,
            menuW,
            menuH
        };

        auto spawnAtCursor = [&](aru::engine::BehaviorNodeKind kind) {
            const auto addRes = addBehaviorNode(state, kind);
            if (addRes.has_value()) {
                if (aru::engine::BehaviorNode* node = state.scene.behaviorGraph().findNode(addRes.value()); node != nullptr) {
                    node->editor_position = state.graphContextMenuWorldPos;
                }
                pushEditorToast(state, std::format("Added {}", aru::engine::behaviorNodeKindName(kind)));
            }
            state.graphContextMenuOpen = false;
        };

        aru::ui::beginOverlayPanel(ui, "GraphContextMenu", menuRect, aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = aru::ui::SizeSpec::fixed(menuW),
            .height         = aru::ui::SizeSpec::fixed(menuH),
            .padding        = aru::math::EdgeInsets::uniform(6.0f),
            .gap            = 3.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .surface        = aru::ui::PanelSurface::Elevated
        });

        const auto itemDesc = aru::ui::ButtonDesc{
            .tone      = aru::ui::ButtonTone::Ghost,
            .width     = aru::ui::SizeSpec::fill(),
            .alignLeft = true,
            .fontStyle = aru::ui::UiFontStyle::MonoSmall
        };

        if (isNodeCtx) {
            const uint32_t nodeId = state.graphContextMenuNodeId;
            if (const aru::engine::BehaviorNode* node = state.scene.behaviorGraph().findNode(nodeId)) {
                aru::ui::labelStyled(ui, std::format("Node #{} Actions", nodeId), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                if (aru::ui::button(ui, node->enabled ? "Disable Node" : "Enable Node", itemDesc).clicked) {
                    const aru::engine::BehaviorNode oldNode = *node;
                    aru::engine::BehaviorNode       edited  = oldNode;
                    edited.enabled                          = !oldNode.enabled;
                    static_cast<void>(updateBehaviorNode(state, oldNode, edited));
                    state.graphContextMenuOpen = false;
                }
                if (aru::ui::button(ui, "Start Link", itemDesc).clicked) {
                    state.pendingLinkFromNodeId = nodeId;
                    state.pendingLinkDragActive = false;
                    state.graphContextMenuOpen  = false;
                }
                if (!aru::engine::isBehaviorTrigger(node->kind) && state.scene.isAlive(state.selectedEntity)) {
                    if (aru::ui::button(ui, "Bind Selected Entity", itemDesc).clicked) {
                        const aru::engine::BehaviorNode oldNode = *node;
                        aru::engine::BehaviorNode       edited  = oldNode;
                        edited.target_entity_uid                = state.scene.entityUid(state.selectedEntity);
                        static_cast<void>(updateBehaviorNode(state, oldNode, edited));
                        state.graphContextMenuOpen = false;
                        pushEditorToast(state, "Bound target entity");
                    }
                }
                if (aru::ui::button(ui, "Unlink Outgoing", itemDesc).clicked) {
                    std::vector<aru::engine::BehaviorEdge> outgoing{};
                    for (const aru::engine::BehaviorEdge& edge : state.scene.behaviorGraph().edges()) {
                        if (edge.from_node_id == nodeId) {
                            outgoing.push_back(edge);
                        }
                    }
                    for (const aru::engine::BehaviorEdge& edge : outgoing) {
                        static_cast<void>(disconnectBehaviorNodes(state, edge.from_node_id, edge.to_node_id));
                    }
                    state.graphContextMenuOpen = false;
                    pushEditorToast(state, "Unlinked outgoing");
                }
                if (aru::ui::button(ui, "Delete Node", itemDesc).clicked) {
                    static_cast<void>(removeBehaviorNode(state, nodeId));
                    state.graphContextMenuOpen = false;
                    pushEditorToast(state, "Node deleted (Ctrl+Z)");
                }
            }
            else {
                state.graphContextMenuOpen = false;
            }
        }
        else {
            aru::ui::labelStyled(ui, "Add Behavior Node", aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
            if (aru::ui::button(ui, "+ OnTick", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::OnTick);
            }
            if (aru::ui::button(ui, "+ OnKeyHeld", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::OnKeyHeld);
            }
            if (aru::ui::button(ui, "+ OnKeyPressed", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::OnKeyPressed);
            }
            if (aru::ui::button(ui, "+ Rotate", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::RotateEntity);
            }
            if (aru::ui::button(ui, "+ Move", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::MoveEntity);
            }
            if (aru::ui::button(ui, "+ SetColor", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::SetColor);
            }
            if (aru::ui::button(ui, "+ ToggleVisible", itemDesc).clicked) {
                spawnAtCursor(aru::engine::BehaviorNodeKind::ToggleVisible);
            }
            aru::ui::separatorHorizontal(ui);
            if (aru::ui::button(ui, "Fit View", itemDesc).clicked) {
                state.requestFitBehaviorCanvas = true;
                state.graphContextMenuOpen     = false;
            }
        }

        aru::ui::endOverlayPanel(ui);

        if (aru::ui::shouldCloseOverlay(ui, menuRect, {})) {
            state.graphContextMenuOpen = false;
        }
    }

    void buildToastOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state) {
        if (state.toasts.empty()) {
            return;
        }

        const float dt = ui.deltaSeconds();
        if (dt > 0.0f) {
            for (EditorToast& toast : state.toasts) {
                toast.remainingSeconds -= dt;
            }
            std::erase_if(state.toasts, [](const EditorToast& toast) noexcept {
                return toast.remainingSeconds <= 0.0f;
            });
        }
        if (state.toasts.empty()) {
            return;
        }

        ui.requestContinuousRefresh();

        const aru::ui::ThemeTokens theme = ui.theme();
        const auto                 rootRectOpt = ui.findWidgetRect(aru::ui::makeWidgetId("__aru_ui_root"));
        const aru::math::Rect      vp = rootRectOpt.has_value()
            ? *rootRectOpt
            : aru::math::Rect{0.0f, 0.0f, 1280.0f, 720.0f};

        constexpr float toastW       = 276.0f;
        constexpr float toastH       = 36.0f;
        constexpr float toastGap     = 6.0f;
        constexpr float marginRight  = 12.0f;
        constexpr float marginBottom = 34.0f;

        const size_t count = std::min<size_t>(state.toasts.size(), 3u);
        for (size_t i = 0u; i < count; ++i) {
            const EditorToast&   toast = state.toasts[state.toasts.size() - 1u - i];
            const aru::ui::Color tint  = toast.isError ? theme.statusError : theme.accentPrimary;
            const float          y     = vp.bottom() - marginBottom - toastH - static_cast<float>(i) * (toastH + toastGap);
            const aru::math::Rect rect{
                vp.right() - marginRight - toastW,
                y,
                toastW,
                toastH
            };
            const std::string toastId = std::format("EditorToast_{}", i);
            aru::ui::beginOverlayPanel(ui, toastId, rect, aru::ui::PanelDesc{
                .direction      = aru::ui::LayoutDirection::Row,
                .width          = aru::ui::SizeSpec::fixed(toastW),
                .height         = aru::ui::SizeSpec::fixed(toastH),
                .padding        = aru::math::EdgeInsets::symmetric(8.0f, 0.0f),
                .gap            = 8.0f,
                .crossAlign     = aru::ui::LayoutAlign::Center,
                .drawBackground = true,
                .drawBorder     = true,
                .elevated       = true,
                .blocksInput    = false
            });
            aru::ui::icon(
                ui,
                toast.isError ? aru::ui::UiIconId::Stop : aru::ui::UiIconId::Check,
                13.0f,
                tint
            );
            aru::ui::badge(ui, toast.isError ? "ERR" : "OK", tint);
            aru::ui::labelStyled(ui, toast.message, aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
            aru::ui::endOverlayPanel(ui);
        }
    }

    void buildLeftPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        aru::ui::SizeSpec           widthOverride,
        aru::ui::SizeSpec           heightOverride,
        bool                        useOverrides
    ) {
        const aru::ui::ThemeTokens theme     = ui.theme();
        const float                leftRatio = aru::math::clamp(state.leftSplitRatio, 0.12f, 0.40f);
        const aru::ui::SizeSpec    panelW    = useOverrides ? widthOverride : aru::ui::SizeSpec::fraction(leftRatio);
        const aru::ui::SizeSpec    panelH    = useOverrides ? heightOverride : aru::ui::SizeSpec::fill();

        aru::ui::beginPanel(ui, "LeftPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = panelW,
            .height         = panelH,
            .padding        = aru::math::EdgeInsets::uniform(6.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Panel,
            .sharpCorners   = true
        });

        const bool isSystems = (state.layerMode == EditorLayerMode::Systems);
        if (isSystems) {
            aru::ui::panelHeader(
                ui,
                "Passes & Resources",
                aru::ui::UiIconId::Layers,
                std::format("{}", state.renderGraph.passes().size())
            );
        }
        else {
            aru::ui::panelHeader(
                ui,
                (state.layerMode == EditorLayerMode::Creator) ? "Objects / Scene" : "Hierarchy",
                aru::ui::UiIconId::Cube,
                std::format("{}", state.scene.entityCount())
            );
        }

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
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = {},
                    .gap            = 4.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                const bool isSelected = (state.selectedPassIndex == i);
                if (aru::ui::button(ui, displayLabel, aru::ui::ButtonDesc{
                        .selected      = isSelected,
                        .tone          = aru::ui::ButtonTone::Ghost,
                        .width         = aru::ui::SizeSpec::fill(),
                        .alignLeft     = true,
                        .icon          = aru::ui::UiIconId::Layers,
                        .muted         = !pass.enabled,
                        .accentBarLeft = true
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
                .height         = aru::ui::SizeSpec::fixed(28.0f),
                .padding        = {},
                .gap            = 4.0f,
                .crossAlign     = aru::ui::LayoutAlign::Center,
                .drawBackground = false,
                .drawBorder     = false,
                .elevated       = false
            });
            if (aru::ui::button(ui, "+Cube", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Add Cube"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Cube));
            }
            if (aru::ui::button(ui, "+Pyr", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Add Pyramid"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Pyramid));
            }
            if (aru::ui::button(ui, "+Sph", aru::ui::ButtonDesc{
                    .width     = aru::ui::SizeSpec::fill(),
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Add Sphere"
                }).clicked) {
                static_cast<void>(addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Sphere));
            }
            if (aru::ui::button(ui, "Del", aru::ui::ButtonDesc{
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .width     = aru::ui::SizeSpec::fill(),
                    .icon      = aru::ui::UiIconId::Trash,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Delete Selected"
                }).clicked) {
                if (state.scene.isAlive(state.selectedEntity)) {
                    const std::string deletedName{entityDisplayName(state.scene, state.selectedEntity)};
                    if (deleteEntity(state, state.selectedEntity).has_value()) {
                        pushEditorToast(state, std::format("Deleted {} (Ctrl+Z)", deletedName));
                    }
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
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = {},
                    .gap            = 4.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = false,
                    .drawBorder     = false,
                    .elevated       = false
                });
                const bool isSelected = (state.selectedEntity == entity);
                const auto rowBtn     = aru::ui::button(ui, entityName, aru::ui::ButtonDesc{
                    .selected      = isSelected,
                    .tone          = aru::ui::ButtonTone::Ghost,
                    .width         = aru::ui::SizeSpec::fill(),
                    .alignLeft     = true,
                    .icon          = entityIcon(state.scene, entity),
                    .muted         = (hasRenderable && !visible),
                    .accentBarLeft = true
                });
                if (rowBtn.clicked) {
                    state.selectedEntity = entity;
                }
                if (rowBtn.doubleClicked) {
                    state.selectedEntity = entity;
                    focusCameraOnSelectedEntity(state);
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
                .height         = aru::ui::SizeSpec::fixed(34.0f),
                .padding        = aru::math::EdgeInsets::symmetric(8.0f, 3.0f),
                .gap            = 5.0f,
                .crossAlign     = aru::ui::LayoutAlign::Center,
                .drawBackground = true,
                .drawBorder     = true,
                .elevated       = false,
                .surface        = aru::ui::PanelSurface::Panel,
                .sharpCorners   = true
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
            const std::string_view dirtySuffix = state.sceneDirty ? "*" : "";
            aru::ui::badge(ui, std::format("[{}{}]", previewStateName(state.previewState), dirtySuffix), stateTint, stateIcon);

            if (state.viewportDimension == ViewportDimension::Mode3D) {
                if (aru::ui::button(ui, state.wireframePipeline ? "Wire" : "Shaded", aru::ui::ButtonDesc{
                        .selected  = state.wireframePipeline,
                        .tone      = state.wireframePipeline ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                        .tooltip   = "Toggle Wireframe"
                    }).clicked) {
                    static_cast<void>(setWireframe(state, !state.wireframePipeline));
                }
                if (aru::ui::button(ui, state.gridEnabled ? "Grid [On]" : "Grid [Off]", aru::ui::ButtonDesc{
                        .selected  = state.gridEnabled,
                        .tone      = state.gridEnabled ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                        .tooltip   = "Toggle 3D Grid"
                    }).clicked) {
                    static_cast<void>(setPassEnabled(state, state.grid3dPassId, !state.gridEnabled));
                }
                if (aru::ui::button(ui, state.gizmoEnabled ? "Gizmo [On]" : "Gizmo [Off]", aru::ui::ButtonDesc{
                        .selected  = state.gizmoEnabled,
                        .tone      = state.gizmoEnabled ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                        .tooltip   = "Toggle Transform Gizmo"
                    }).clicked) {
                    static_cast<void>(setPassEnabled(state, state.gizmo3dPassId, !state.gizmoEnabled));
                }
                aru::ui::spacer(ui);
                aru::ui::labelStyled(
                    ui,
                    std::format("Dist: {:.1f}m", state.camera3D.safeDistance()),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
            }
            else {
                aru::ui::labelStyled(
                    ui,
                    std::format("Ortho | Sprites: {}", state.spriteCountTarget),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
                aru::ui::spacer(ui);
                aru::ui::labelStyled(
                    ui,
                    std::format("Zoom: {:.2f}x", state.camera2D.safeZoom()),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
            }

            if (aru::ui::button(ui, std::format("Layout: {}", editorLayoutPresetName(state.layoutConfig.layoutPreset)), aru::ui::ButtonDesc{
                    .tone      = aru::ui::ButtonTone::Ghost,
                    .icon      = aru::ui::UiIconId::Layers,
                    .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                    .tooltip   = "Cycle Layout Preset"
                }).clicked) {
                const uint32_t nextIdx = (static_cast<uint32_t>(state.layoutConfig.layoutPreset) + 1u) % 4u;
                applyLayoutPreset(state, static_cast<EditorLayoutPreset>(nextIdx));
            }
            aru::ui::endPanel(ui);
        }

        result.viewport = aru::ui::viewportSlot(ui, "MainViewport", viewportTextureId, aru::ui::SizeSpec::fill(), aru::ui::SizeSpec::fill());
        aru::ui::endPanel(ui);
    }

    void buildInspectorPanel(
        aru::ui::handle::UiContext& ui,
        EditorWorkspaceState&       state,
        aru::ui::SizeSpec           widthOverride,
        aru::ui::SizeSpec           heightOverride,
        bool                        useOverrides
    ) {
        const aru::ui::ThemeTokens theme      = ui.theme();
        const float                rightRatio = aru::math::clamp(state.rightSplitRatio, 0.55f, 0.88f);
        const float                rightFrac  = aru::math::clamp(1.0f - rightRatio, 0.12f, 0.45f);
        const aru::ui::SizeSpec    panelW     = useOverrides ? widthOverride : aru::ui::SizeSpec::fraction(rightFrac);
        const aru::ui::SizeSpec    panelH     = useOverrides ? heightOverride : aru::ui::SizeSpec::fill();

        aru::ui::beginPanel(ui, "RightPanel", aru::ui::PanelDesc{
            .direction      = aru::ui::LayoutDirection::Column,
            .width          = panelW,
            .height         = panelH,
            .padding        = aru::math::EdgeInsets::uniform(6.0f),
            .gap            = 6.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Panel,
            .sharpCorners   = true
        });

        aru::ui::panelHeader(
            ui,
            "Properties",
            aru::ui::UiIconId::Settings,
            editorLayerModeName(state.layerMode)
        );

        constexpr std::array<std::string_view, 2> inspectorTabs{"Inspector", "Overrides"};
        static_cast<void>(aru::ui::tabBar(ui, "InspectorTabs", inspectorTabs, state.inspectorTabIndex));

        aru::ui::beginScrollRegion(ui, "InspectorScroll", aru::ui::ScrollRegionDesc{
            .width  = aru::ui::SizeSpec::fill(),
            .height = aru::ui::SizeSpec::fill(),
            .gap    = 6.0f
        });

        if (state.inspectorTabIndex == 0u) {
            auto renderBehaviorNodeSection = [&]() {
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
            };
            const bool prioritizeBehaviorNode = (state.selectedBehaviorNodeId != 0u) &&
                                                (state.layerMode == EditorLayerMode::Creator) &&
                                                (state.bottomTabIndex == 0u);

            if (state.scene.isAlive(state.selectedEntity)) {
                const std::string_view selName = entityDisplayName(state.scene, state.selectedEntity);
                const uint64_t         selUid  = state.scene.entityUid(state.selectedEntity);
                bool                   hasRenderable = false;
                const bool             currentVis    = isEntityVisible(state.scene, state.selectedEntity, hasRenderable);

                aru::ui::beginPanel(ui, "SelectedCard", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Column,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fit(),
                    .padding        = aru::math::EdgeInsets::symmetric(8.0f, 6.0f),
                    .gap            = 3.0f,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::Elevated
                });
                aru::ui::beginPanel(ui, "SelectedCardRow", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(24.0f),
                    .padding        = {},
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = false,
                    .drawBorder     = false
                });
                aru::ui::icon(ui, entityIcon(state.scene, state.selectedEntity), 14.0f, theme.accentPrimary);
                aru::ui::labelStyled(ui, selName, aru::ui::UiFontStyle::Heading, theme.textPrimary);
                aru::ui::spacer(ui);
                aru::ui::badge(ui, std::format("#{}", selUid), theme.textSecondary);
                if (aru::ui::button(ui, "Focus", aru::ui::ButtonDesc{
                        .tone     = aru::ui::ButtonTone::Ghost,
                        .width    = aru::ui::SizeSpec::fixed(24.0f),
                        .icon     = aru::ui::UiIconId::Camera,
                        .iconOnly = true,
                        .tooltip  = "Focus Camera (F)"
                    }).clicked) {
                    focusCameraOnSelectedEntity(state);
                }
                if (hasRenderable) {
                    if (aru::ui::button(ui, "Visible", aru::ui::ButtonDesc{
                            .tone     = aru::ui::ButtonTone::Ghost,
                            .width    = aru::ui::SizeSpec::fixed(26.0f),
                            .icon     = currentVis ? aru::ui::UiIconId::Eye : aru::ui::UiIconId::EyeOff,
                            .iconOnly = true,
                            .muted    = !currentVis,
                            .tooltip  = currentVis ? "Hide Entity" : "Show Entity"
                        }).clicked) {
                        static_cast<void>(setEntityVisible(state, state.selectedEntity, !currentVis));
                    }
                }
                aru::ui::endPanel(ui);
                if (const aru::engine::MeshRendererComponent* meshInfo = state.scene.meshRenderers().get(state.selectedEntity)) {
                    aru::ui::labelStyled(
                        ui,
                        std::format("Mesh: {}", aru::engine::primitiveMeshKindName(meshInfo->mesh_kind)),
                        aru::ui::UiFontStyle::MonoSmall,
                        theme.textSecondary
                    );
                }
                aru::ui::endPanel(ui);
            }
            else {
                aru::ui::labelStyled(ui, "Selected: <none>", aru::ui::UiFontStyle::Body, theme.textMuted);
            }

            if (prioritizeBehaviorNode) {
                renderBehaviorNodeSection();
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
                const aru::ui::Color axisX = aru::ui::Color::fromRgba8(232, 84, 92, 255);
                const aru::ui::Color axisY = aru::ui::Color::fromRgba8(76, 201, 126, 255);
                const aru::ui::Color axisZ = aru::ui::Color::fromRgba8(59, 158, 255, 255);

                if (const aru::engine::TransformComponent* tr = state.scene.transforms().get(state.selectedEntity)) {
                    if (aru::ui::collapsingHeader(ui, "Transform", state.secTransformOpen)) {
                        const aru::engine::TransformComponent oldTransform = *tr;
                        aru::engine::TransformComponent       edited       = oldTransform;
                        bool                                  changed      = false;

                        if (aru::ui::sliderFloatRow(ui, "Pos X", edited.position.x, -10.0f, 10.0f, std::format("{:.2f}", edited.position.x), axisX)) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Pos Y", edited.position.y, -10.0f, 10.0f, std::format("{:.2f}", edited.position.y), axisY)) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Pos Z", edited.position.z, -10.0f, 10.0f, std::format("{:.2f}", edited.position.z), axisZ)) {
                            changed = true;
                        }
                        if (aru::ui::sliderFloatRow(ui, "Rot Y", edited.rotation_euler.y, -3.14159f, 3.14159f, std::format("{:.2f}", edited.rotation_euler.y), axisY)) {
                            changed = true;
                        }
                        float uniformScale = std::clamp((edited.scale.x + edited.scale.y + edited.scale.z) / 3.0f, 0.1f, 4.0f);
                        if (aru::ui::sliderFloatRow(ui, "Scale", uniformScale, 0.1f, 4.0f, std::format("{:.2f}x", uniformScale), theme.accentPrimary)) {
                            edited.scale = {uniformScale, uniformScale, uniformScale};
                            changed      = true;
                        }
                        if (aru::ui::button(ui, "Reset Transform", aru::ui::ButtonDesc{
                                .tone      = aru::ui::ButtonTone::Ghost,
                                .width     = aru::ui::SizeSpec::fill(),
                                .icon      = aru::ui::UiIconId::Refresh,
                                .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                                .tooltip   = "Reset Position, Rotation, and Scale"
                            }).clicked) {
                            aru::engine::TransformComponent resetTr{};
                            static_cast<void>(setEntityTransform(state, state.selectedEntity, oldTransform, resetTr));
                            pushEditorToast(state, "Transform reset");
                        }
                        if (changed) {
                            static_cast<void>(setEntityTransform(state, state.selectedEntity, oldTransform, edited));
                        }
                    }
                }

                if (const aru::engine::MeshRendererComponent* mesh = state.scene.meshRenderers().get(state.selectedEntity)) {
                    if (aru::ui::collapsingHeader(ui, "Material", state.secMaterialOpen)) {
                        ui.pushId("MaterialSection");
                        const aru::math::Vec4 oldColor    = mesh->color;
                        const aru::math::Vec4 oldRimColor = mesh->rim_color;
                        const float           oldRimPower = mesh->rim_power;

                        aru::ui::beginPanel(ui, "MatBaseColorRow", aru::ui::PanelDesc{
                            .direction      = aru::ui::LayoutDirection::Row,
                            .width          = aru::ui::SizeSpec::fill(),
                            .height         = aru::ui::SizeSpec::fixed(26.0f),
                            .padding        = {},
                            .gap            = 6.0f,
                            .crossAlign     = aru::ui::LayoutAlign::Center,
                            .drawBackground = false,
                            .drawBorder     = false
                        });
                        aru::ui::labelStyled(ui, "Base Color", aru::ui::UiFontStyle::Body, theme.textSecondary);
                        aru::ui::spacer(ui);
                        aru::ui::labelStyled(ui, formatHexRgb(oldColor), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                        const aru::ui::ButtonResult pickerBtn = aru::ui::colorSwatch(
                            ui,
                            "BaseColorSwatch",
                            colorFromVec4(oldColor),
                            aru::ui::ColorSwatchDesc{
                                .selected = state.materialPickerOpen,
                                .width    = aru::ui::SizeSpec::fixed(44.0f),
                                .height   = 22.0f,
                                .tooltip  = "Open Color Picker"
                            }
                        );
                        state.materialPickerButtonRect = pickerBtn.rect;
                        if (pickerBtn.clicked) {
                            const bool opening = !state.materialPickerOpen;
                            state.materialPickerOpen = opening;
                            if (opening && !pickerBtn.rect.empty()) {
                                ui.animations().seedSharedElement(
                                    aru::ui::makeWidgetId("MaterialPickerHero"),
                                    pickerBtn.rect,
                                    theme.radiusSm,
                                    colorFromVec4(oldColor)
                                );
                            }
                        }
                        aru::ui::endPanel(ui);

                        aru::ui::beginPanel(ui, "MatSwatchRow", aru::ui::PanelDesc{
                            .direction      = aru::ui::LayoutDirection::Row,
                            .width          = aru::ui::SizeSpec::fill(),
                            .height         = aru::ui::SizeSpec::fixed(26.0f),
                            .padding        = {},
                            .gap            = 4.0f,
                            .crossAlign     = aru::ui::LayoutAlign::Center,
                            .drawBackground = false,
                            .drawBorder     = false
                        });
                        for (const MaterialSwatch& swatch : kMaterialSwatches) {
                            const bool isActive = (std::abs(oldColor.x - swatch.color.x) < 0.03f &&
                                                   std::abs(oldColor.y - swatch.color.y) < 0.03f &&
                                                   std::abs(oldColor.z - swatch.color.z) < 0.03f);
                            if (aru::ui::colorSwatch(
                                    ui,
                                    swatch.name,
                                    colorFromVec4(swatch.color),
                                    aru::ui::ColorSwatchDesc{
                                        .selected = isActive,
                                        .width    = aru::ui::SizeSpec::fill(),
                                        .height   = 22.0f,
                                        .tooltip  = swatch.name
                                    }
                                ).clicked) {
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

                        float editedRimPower = std::clamp(oldRimPower, 0.5f, 8.0f);
                        if (aru::ui::sliderFloatRow(ui, "Rim Power", editedRimPower, 0.5f, 8.0f, std::format("{:.2f}", editedRimPower), theme.accentSecondary)) {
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

            if (!prioritizeBehaviorNode) {
                renderBehaviorNodeSection();
            }

            if (state.viewportDimension == ViewportDimension::Mode3D) {
                aru::ui::labelStyled(ui, std::format("Camera3D Dist: {:.1f}m", state.camera3D.safeDistance()), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                if (!state.layoutConfig.showViewportHeader) {
                    bool gizmoToggle = state.gizmoEnabled;
                    if (aru::ui::toggle(ui, "Gizmo", gizmoToggle)) {
                        static_cast<void>(setPassEnabled(state, state.gizmo3dPassId, gizmoToggle));
                    }
                    bool gridToggle = state.gridEnabled;
                    if (aru::ui::toggle(ui, "Grid", gridToggle)) {
                        static_cast<void>(setPassEnabled(state, state.grid3dPassId, gridToggle));
                    }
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
            .padding        = aru::math::EdgeInsets::uniform(6.0f),
            .gap            = 4.0f,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::Panel,
            .sharpCorners   = true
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
                    .padding        = aru::math::EdgeInsets::symmetric(6.0f, 2.0f),
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::TopBar
                });
                aru::ui::beginPanel(ui, "SpriteSizePill", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fit(),
                    .height         = aru::ui::SizeSpec::fixed(26.0f),
                    .padding        = aru::math::EdgeInsets::uniform(2.0f),
                    .gap            = 2.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::Segmented
                });
                constexpr std::array<uint32_t, 3>         sizeOptions{8u, 16u, 32u};
                constexpr std::array<std::string_view, 3> sizeLabels{"8x8", "16x16", "32x32"};
                for (size_t i = 0u; i < sizeOptions.size(); ++i) {
                    const bool isSize = (canvas.width == sizeOptions[i] && canvas.height == sizeOptions[i]);
                    if (aru::ui::button(ui, sizeLabels[i], aru::ui::ButtonDesc{
                            .selected  = isSize,
                            .tone      = isSize ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                            .fontStyle = aru::ui::UiFontStyle::MonoSmall
                        }).clicked && !isSize) {
                        const uint32_t              oldW      = canvas.width;
                        const uint32_t              oldH      = canvas.height;
                        const std::vector<uint32_t> oldPixels = canvas.pixels;
                        canvas.resize(sizeOptions[i]);
                        static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                    }
                }
                aru::ui::endPanel(ui);

                aru::ui::beginPanel(ui, "SpriteToolPill", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fit(),
                    .height         = aru::ui::SizeSpec::fixed(26.0f),
                    .padding        = aru::math::EdgeInsets::uniform(2.0f),
                    .gap            = 2.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::Segmented
                });
                if (aru::ui::button(ui, "Brush", aru::ui::ButtonDesc{
                        .selected  = !canvas.eraserMode,
                        .tone      = !canvas.eraserMode ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    canvas.eraserMode = false;
                }
                if (aru::ui::button(ui, "Erase", aru::ui::ButtonDesc{
                        .selected  = canvas.eraserMode,
                        .tone      = canvas.eraserMode ? aru::ui::ButtonTone::Secondary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    canvas.eraserMode = true;
                }
                if (aru::ui::button(ui, "MirrorX", aru::ui::ButtonDesc{
                        .selected  = canvas.mirrorX,
                        .tone      = canvas.mirrorX ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Ghost,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    canvas.mirrorX = !canvas.mirrorX;
                }
                aru::ui::endPanel(ui);

                if (aru::ui::button(ui, "Fill", aru::ui::ButtonDesc{.fontStyle = aru::ui::UiFontStyle::MonoSmall}).clicked) {
                    const uint32_t              oldW      = canvas.width;
                    const uint32_t              oldH      = canvas.height;
                    const std::vector<uint32_t> oldPixels = canvas.pixels;
                    canvas.fill(canvas.activeColorRgba());
                    static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                }
                if (aru::ui::button(ui, "Clear", aru::ui::ButtonDesc{.tone = aru::ui::ButtonTone::Ghost, .fontStyle = aru::ui::UiFontStyle::MonoSmall}).clicked) {
                    const uint32_t              oldW      = canvas.width;
                    const uint32_t              oldH      = canvas.height;
                    const std::vector<uint32_t> oldPixels = canvas.pixels;
                    canvas.clearTransparent();
                    static_cast<void>(commitSpriteStroke(state, oldW, oldH, oldPixels));
                }
                aru::ui::spacer(ui);
                if (aru::ui::button(ui, "Use 2D", aru::ui::ButtonDesc{
                        .selected  = canvas.useInViewport,
                        .tone      = canvas.useInViewport ? aru::ui::ButtonTone::Primary : aru::ui::ButtonTone::Default,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    canvas.useInViewport = !canvas.useInViewport;
                }
                if (aru::ui::button(ui, "Export PNG", aru::ui::ButtonDesc{
                        .selected  = false,
                        .tone      = aru::ui::ButtonTone::Secondary,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    result.requestExportSpritePng = true;
                    pushEditorToast(state, "Exporting sprite PNG...");
                }
                aru::ui::endPanel(ui);

                aru::ui::beginPanel(ui, "SpriteBody", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fill(),
                    .padding        = aru::math::EdgeInsets::symmetric(6.0f, 4.0f),
                    .gap            = 10.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Start,
                    .drawBackground = false,
                    .drawBorder     = false
                });
                const aru::ui::PixelCanvasResult canvasRes = aru::ui::pixelCanvas(
                    ui,
                    "SpritePixelCanvas",
                    customSpriteTextureId,
                    canvas.width,
                    canvas.height,
                    aru::ui::SizeSpec::fixed(136.0f),
                    aru::ui::SizeSpec::fixed(136.0f)
                );
                if (canvasRes.pressed) {
                    state.spriteStrokeStartW      = canvas.width;
                    state.spriteStrokeStartH      = canvas.height;
                    state.spriteStrokeStartPixels = canvas.pixels;
                    state.spriteStrokeActive      = true;
                    state.spriteEraseStrokeActive = false;
                }
                if ((canvasRes.pressed || canvasRes.held) && canvasRes.pixelValid) {
                    if (!state.spriteStrokeActive) {
                        state.spriteStrokeStartW      = canvas.width;
                        state.spriteStrokeStartH      = canvas.height;
                        state.spriteStrokeStartPixels = canvas.pixels;
                        state.spriteStrokeActive      = true;
                        state.spriteEraseStrokeActive = false;
                    }
                    static_cast<void>(canvas.setPixel(canvasRes.pixelX, canvasRes.pixelY, canvas.activeColorRgba()));
                }
                if (canvasRes.rightPressed) {
                    state.spriteStrokeStartW      = canvas.width;
                    state.spriteStrokeStartH      = canvas.height;
                    state.spriteStrokeStartPixels = canvas.pixels;
                    state.spriteEraseStrokeActive = true;
                }
                if ((canvasRes.rightPressed || canvasRes.rightHeld) && canvasRes.pixelValid) {
                    if (!state.spriteEraseStrokeActive) {
                        state.spriteStrokeStartW      = canvas.width;
                        state.spriteStrokeStartH      = canvas.height;
                        state.spriteStrokeStartPixels = canvas.pixels;
                        state.spriteEraseStrokeActive = true;
                    }
                    static_cast<void>(canvas.setPixel(canvasRes.pixelX, canvasRes.pixelY, 0u));
                }
                if (canvasRes.released || (!canvasRes.held && state.spriteStrokeActive && !state.spriteEraseStrokeActive)) {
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
                if (canvasRes.rightReleased || (!canvasRes.rightHeld && state.spriteEraseStrokeActive)) {
                    if (state.spriteEraseStrokeActive) {
                        static_cast<void>(commitSpriteStroke(
                            state,
                            state.spriteStrokeStartW,
                            state.spriteStrokeStartH,
                            state.spriteStrokeStartPixels
                        ));
                        state.spriteEraseStrokeActive = false;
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
                aru::ui::beginPanel(ui, "SpriteStatusRow", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(24.0f),
                    .padding        = {},
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = false,
                    .drawBorder     = false
                });
                static_cast<void>(aru::ui::colorSwatch(
                    ui,
                    "ActiveSpriteColor",
                    canvas.eraserMode ? theme.bgCanvas : colorFromPackedRgba8(canvas.activeColorRgba()),
                    aru::ui::ColorSwatchDesc{
                        .selected = true,
                        .width    = aru::ui::SizeSpec::fixed(22.0f),
                        .height   = 18.0f
                    }
                ));
                const std::string coordStr = (canvasRes.hovered && canvasRes.pixelValid)
                    ? std::format(" | ({},{})", canvasRes.pixelX, canvasRes.pixelY)
                    : std::string{};
                aru::ui::labelStyled(
                    ui,
                    std::format(
                        "{}x{} | Tool: {} | {}{} | RClick: Erase",
                        canvas.width,
                        canvas.height,
                        canvas.eraserMode ? "Erase" : SpritePixelCanvas::paletteName(canvas.selectedColorIndex),
                        canvas.mirrorX ? "MirrorX" : "Single",
                        coordStr
                    ),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
                aru::ui::endPanel(ui);
                for (size_t row = 0u; row < 2u; ++row) {
                    const std::string rowId = std::format("SpritePalRow{}", row);
                    aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                        .direction      = aru::ui::LayoutDirection::Row,
                        .width          = aru::ui::SizeSpec::fill(),
                        .height         = aru::ui::SizeSpec::fixed(28.0f),
                        .padding        = {},
                        .gap            = 4.0f,
                        .crossAlign     = aru::ui::LayoutAlign::Center,
                        .drawBackground = false,
                        .drawBorder     = false,
                        .elevated       = false
                    });
                    for (size_t col = 0u; col < 6u; ++col) {
                        const size_t   idx      = row * 6u + col;
                        const bool     isPicked = !canvas.eraserMode && (canvas.selectedColorIndex == static_cast<uint32_t>(idx));
                        const uint32_t packed   = SpritePixelCanvas::palette()[idx];
                        if (aru::ui::colorSwatch(
                                ui,
                                SpritePixelCanvas::paletteName(idx),
                                colorFromPackedRgba8(packed),
                                aru::ui::ColorSwatchDesc{
                                    .selected = isPicked,
                                    .width    = aru::ui::SizeSpec::fixed(34.0f),
                                    .height   = 24.0f,
                                    .tooltip  = SpritePixelCanvas::paletteName(idx)
                                }
                            ).clicked) {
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
                aru::ui::beginPanel(ui, "ConsoleToolbar", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(28.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(6.0f, 1.0f),
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::TopBar
                });
                aru::ui::badge(ui, std::format("{} logs", state.consoleLogs.size()), theme.textSecondary);
                aru::ui::spacer(ui);
                if (aru::ui::button(ui, "Clear Logs", aru::ui::ButtonDesc{
                        .tone      = aru::ui::ButtonTone::Ghost,
                        .icon      = aru::ui::UiIconId::Trash,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall,
                        .tooltip   = "Clear Console Output"
                    }).clicked) {
                    state.consoleLogs.clear();
                }
                aru::ui::endPanel(ui);

                aru::ui::beginScrollRegion(ui, "ConsoleScroll", aru::ui::ScrollRegionDesc{
                    .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap     = 2.0f
                });
                constexpr size_t maxVisibleLogs = 32u;
                const size_t     startIdx       = (state.consoleLogs.size() > maxVisibleLogs) ? (state.consoleLogs.size() - maxVisibleLogs) : 0u;
                for (size_t i = startIdx; i < state.consoleLogs.size(); ++i) {
                    const std::string_view line    = state.consoleLogs[i];
                    const aru::ui::Color   lineCol = consoleLineColor(line, theme);
                    std::string_view       tag     = "INFO";
                    if (line.find("[Error]") != std::string_view::npos || line.find("[ERR]") != std::string_view::npos) {
                        tag = "ERR";
                    }
                    else if (line.find("[Undo]") != std::string_view::npos) {
                        tag = "UNDO";
                    }
                    else if (line.find("[Shader]") != std::string_view::npos) {
                        tag = "SHADER";
                    }

                    const std::string rowId = std::format("LogRow{}", i);
                    aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                        .direction      = aru::ui::LayoutDirection::Row,
                        .width          = aru::ui::SizeSpec::fill(),
                        .height         = aru::ui::SizeSpec::fixed(20.0f),
                        .padding        = aru::math::EdgeInsets::symmetric(4.0f, 0.0f),
                        .gap            = 6.0f,
                        .crossAlign     = aru::ui::LayoutAlign::Center,
                        .drawBackground = false,
                        .drawBorder     = false
                    });
                    aru::ui::badge(ui, tag, (tag == "INFO") ? theme.textSecondary : lineCol);
                    aru::ui::labelStyled(ui, line, aru::ui::UiFontStyle::MonoSmall, lineCol);
                    aru::ui::endPanel(ui);
                }
                aru::ui::endScrollRegion(ui);
            }
            else if (state.bottomTabIndex == 1u) {
                aru::ui::beginPanel(ui, "ShaderActions", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fixed(34.0f),
                    .padding        = aru::math::EdgeInsets::symmetric(6.0f, 2.0f),
                    .gap            = 6.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Center,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::TopBar
                });
                if (aru::ui::button(ui, "Reload Shaders", aru::ui::ButtonDesc{
                        .selected  = true,
                        .tone      = aru::ui::ButtonTone::Primary,
                        .icon      = aru::ui::UiIconId::Refresh,
                        .fontStyle = aru::ui::UiFontStyle::MonoSmall
                    }).clicked) {
                    result.requestReloadShaders = true;
                    pushEditorToast(state, "Reloading shaders...");
                }
                static_cast<void>(aru::ui::toggle(ui, "Auto-Watch", state.autoWatchShaders));
                aru::ui::spacer(ui);
                aru::ui::badge(ui, std::format("{} shaders", state.shaderStatuses.size()), theme.textSecondary);
                aru::ui::endPanel(ui);

                aru::ui::beginScrollRegion(ui, "ShaderScroll", aru::ui::ScrollRegionDesc{
                    .padding = aru::math::EdgeInsets::symmetric(4.0f, 2.0f),
                    .gap     = 4.0f
                });
                for (size_t i = 0u; i < state.shaderStatuses.size(); ++i) {
                    const ShaderHotReloadEntry& entry = state.shaderStatuses[i];
                    const std::string           rowId = std::format("ShaderRow{}", i);
                    aru::ui::beginPanel(ui, rowId, aru::ui::PanelDesc{
                        .direction      = aru::ui::LayoutDirection::Row,
                        .width          = aru::ui::SizeSpec::fill(),
                        .height         = aru::ui::SizeSpec::fixed(24.0f),
                        .padding        = aru::math::EdgeInsets::symmetric(6.0f, 0.0f),
                        .gap            = 8.0f,
                        .crossAlign     = aru::ui::LayoutAlign::Center,
                        .drawBackground = (i % 2u == 0u),
                        .drawBorder     = false,
                        .surface        = aru::ui::PanelSurface::Canvas
                    });
                    if (entry.ok) {
                        aru::ui::badge(ui, "[OK]", theme.statusOk, aru::ui::UiIconId::Check);
                        aru::ui::labelStyled(ui, entry.name, aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                        aru::ui::labelStyled(ui, entry.status, aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                    }
                    else {
                        aru::ui::badge(ui, "[ERR]", theme.statusError, aru::ui::UiIconId::Stop);
                        aru::ui::labelStyled(ui, entry.name, aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                        aru::ui::labelStyled(ui, entry.lastDiagnostic, aru::ui::UiFontStyle::MonoSmall, theme.statusError);
                    }
                    aru::ui::spacer(ui);
                    aru::ui::badge(ui, std::format("x{}", entry.reloadCount), theme.textSecondary);
                    aru::ui::endPanel(ui);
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
                aru::ui::beginPanel(ui, "MemoryCardsRow", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Row,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fill(),
                    .padding        = aru::math::EdgeInsets::uniform(6.0f),
                    .gap            = 8.0f,
                    .crossAlign     = aru::ui::LayoutAlign::Start,
                    .drawBackground = false,
                    .drawBorder     = false
                });

                aru::ui::beginPanel(ui, "GpuMemoryCard", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Column,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fit(),
                    .padding        = aru::math::EdgeInsets::uniform(10.0f),
                    .gap            = 6.0f,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::Elevated
                });
                aru::ui::panelHeader(ui, "GPU Memory", aru::ui::UiIconId::Layers, std::format("{} allocs", stats.allocationCount));
                aru::ui::labelStyled(ui, std::format("VRAM: {:.2f} MB ({} B)", vramMb, stats.vramAllocatedBytes), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
                aru::ui::labelStyled(ui, std::format("Allocations: {}", stats.allocationCount), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
                aru::ui::endPanel(ui);

                aru::ui::beginPanel(ui, "FrameHealthCard", aru::ui::PanelDesc{
                    .direction      = aru::ui::LayoutDirection::Column,
                    .width          = aru::ui::SizeSpec::fill(),
                    .height         = aru::ui::SizeSpec::fit(),
                    .padding        = aru::math::EdgeInsets::uniform(10.0f),
                    .gap            = 6.0f,
                    .drawBackground = true,
                    .drawBorder     = true,
                    .surface        = aru::ui::PanelSurface::Elevated
                });
                aru::ui::panelHeader(ui, "Frame Health", aru::ui::UiIconId::Check, std::format("{:.1f} FPS", stats.fps));
                aru::ui::badge(
                    ui,
                    std::format("Validation Errors: {}  Warnings: {}", stats.validationErrors, stats.validationWarnings),
                    (stats.validationErrors > 0u) ? theme.statusError : theme.statusOk,
                    (stats.validationErrors > 0u) ? aru::ui::UiIconId::Stop : aru::ui::UiIconId::Check
                );
                aru::ui::labelStyled(
                    ui,
                    std::format("Draw Commands: {}  Layout Nodes: {}", stats.drawCommands, stats.layoutNodes),
                    aru::ui::UiFontStyle::MonoSmall,
                    theme.textSecondary
                );
                aru::ui::endPanel(ui);

                aru::ui::endPanel(ui);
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
            .height         = aru::ui::SizeSpec::fixed(26.0f),
            .padding        = aru::math::EdgeInsets::symmetric(8.0f, 2.0f),
            .gap            = 10.0f,
            .crossAlign     = aru::ui::LayoutAlign::Center,
            .drawBackground = true,
            .drawBorder     = true,
            .elevated       = false,
            .surface        = aru::ui::PanelSurface::TopBar,
            .sharpCorners   = true
        });
        aru::ui::icon(
            ui,
            hasErr ? aru::ui::UiIconId::Stop : aru::ui::UiIconId::Check,
            12.0f,
            hasErr ? theme.statusError : theme.statusOk
        );
        aru::ui::labelStyled(ui, std::format("Mode: {}", editorLayerModeName(state.layerMode)), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(ui, std::format("Layout: {}", editorLayoutPresetName(state.layoutConfig.layoutPreset)), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(ui, std::format("Profile: {}", targetBuildProfileName(state.targetProfile)), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(ui, std::format("Hint: {}", refreshHintName(stats.lastHint)), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::spacer(ui);
        aru::ui::labelStyled(ui, std::format("FPS: {:.1f}", stats.fps), aru::ui::UiFontStyle::MonoSmall, theme.textPrimary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(ui, std::format("GPU Draws: {}", stats.gpuDrawCalls), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(ui, std::format("UI Prims: {}", stats.drawCommands), aru::ui::UiFontStyle::MonoSmall, theme.textSecondary);
        aru::ui::separatorVertical(ui, 12.0f);
        aru::ui::labelStyled(
            ui,
            std::format("ValErr: {}", stats.validationErrors),
            aru::ui::UiFontStyle::MonoSmall,
            hasErr ? theme.statusError : theme.statusOk
        );
        aru::ui::endPanel(ui);
    }
}
