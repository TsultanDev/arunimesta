module;
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.editor:Types;

import aru.core;
import aru.renderer;
import aru.engine;
import aru.ui;
import :SpriteMicroEditor;

export namespace aru::editor {
    enum class EditorLayerMode : uint32_t {
        Creator = 0,
        Builder = 1,
        Systems = 2
    };

    [[nodiscard]] constexpr std::string_view editorLayerModeName(EditorLayerMode mode) noexcept {
        switch (mode) {
            case EditorLayerMode::Creator:
                return "Creator";
            case EditorLayerMode::Builder:
                return "Builder";
            case EditorLayerMode::Systems:
                return "Systems";
            default:
                return "Unknown";
        }
    }

    enum class TargetBuildProfile : uint32_t {
        Portable        = 0,
        DedicatedVulkan = 1
    };

    [[nodiscard]] constexpr std::string_view targetBuildProfileName(TargetBuildProfile profile) noexcept {
        switch (profile) {
            case TargetBuildProfile::Portable:
                return "Portable";
            case TargetBuildProfile::DedicatedVulkan:
                return "Vulkan";
            default:
                return "Unknown";
        }
    }

    enum class ViewportDimension : uint32_t {
        Mode3D = 0,
        Mode2D = 1
    };

    [[nodiscard]] constexpr std::string_view viewportDimensionName(ViewportDimension dim) noexcept {
        switch (dim) {
            case ViewportDimension::Mode3D:
                return "3D";
            case ViewportDimension::Mode2D:
                return "2D";
            default:
                return "Unknown";
        }
    }

    enum class PreviewState : uint32_t {
        Editing    = 0,
        Previewing = 1,
        Paused     = 2
    };

    [[nodiscard]] constexpr std::string_view previewStateName(PreviewState state) noexcept {
        switch (state) {
            case PreviewState::Editing:
                return "EDIT";
            case PreviewState::Previewing:
                return "PREVIEW";
            case PreviewState::Paused:
                return "PAUSED";
            default:
                return "Unknown";
        }
    }

    enum class ControlPlacement : uint32_t {
        SettingsPopover = 0,
        TopBar          = 1,
        Both            = 2
    };

    enum class EditorLayoutPreset : uint32_t {
        Classic    = 0,
        Wide       = 1,
        Focus      = 2,
        NodeStudio = 3
    };

    [[nodiscard]] constexpr std::string_view editorLayoutPresetName(EditorLayoutPreset preset) noexcept {
        switch (preset) {
            case EditorLayoutPreset::Classic:
                return "Classic";
            case EditorLayoutPreset::Wide:
                return "Wide";
            case EditorLayoutPreset::Focus:
                return "Focus";
            case EditorLayoutPreset::NodeStudio:
                return "Node Studio";
            default:
                return "Classic";
        }
    }

    enum class EditorThemePreset : uint32_t {
        ObsidianSlate = 0,
        GraphitePro   = 1,
        LightStudio   = 2,
        Wireframe     = 3
    };

    [[nodiscard]] constexpr std::string_view editorThemePresetName(EditorThemePreset preset) noexcept {
        switch (preset) {
            case EditorThemePreset::ObsidianSlate:
                return "Obsidian Slate";
            case EditorThemePreset::GraphitePro:
                return "Graphite Pro";
            case EditorThemePreset::LightStudio:
                return "Light Studio";
            case EditorThemePreset::Wireframe:
                return "Wireframe";
            default:
                return "Obsidian Slate";
        }
    }

    struct EditorLayoutConfig {
        EditorLayoutPreset layoutPreset{EditorLayoutPreset::Classic};
        ControlPlacement   refreshModePlacement{ControlPlacement::SettingsPopover};
        ControlPlacement   themePlacement{ControlPlacement::SettingsPopover};
        ControlPlacement   profilePlacement{ControlPlacement::TopBar};
        bool               showStatusBar{true};
        bool               showViewportHeader{true};
    };

    struct EditorFrameStats {
        float                     fps{0.0f};
        uint32_t                  drawCommands{0u};
        uint32_t                  gpuDrawCalls{2u};
        uint32_t                  layoutNodes{0u};
        uint64_t                  vramAllocatedBytes{0u};
        uint64_t                  allocationCount{0u};
        uint64_t                  validationErrors{0u};
        uint64_t                  validationWarnings{0u};
        aru::ui::FrameRefreshHint lastHint{aru::ui::FrameRefreshHint::Idle};
    };

    struct EditorGraphNode {
        std::string     id{};
        std::string     title{};
        aru::math::Vec2 position{};
    };

    inline constexpr aru::ui::CommandTypeId cmdSetLayerMode         = 1u;
    inline constexpr aru::ui::CommandTypeId cmdSetTargetProfile     = 2u;
    inline constexpr aru::ui::CommandTypeId cmdSetPlaying           = 3u;
    inline constexpr aru::ui::CommandTypeId cmdSetTriangleSpeed     = 4u;
    inline constexpr aru::ui::CommandTypeId cmdSetTriangleScale     = 5u;
    inline constexpr aru::ui::CommandTypeId cmdSetDarkTheme         = 6u;
    inline constexpr aru::ui::CommandTypeId cmdSetWireframe         = 7u;
    inline constexpr aru::ui::CommandTypeId cmdSetPassEnabled       = 8u;
    inline constexpr aru::ui::CommandTypeId cmdSetViewportDimension = 9u;
    inline constexpr aru::ui::CommandTypeId cmdAddEntity            = 10u;
    inline constexpr aru::ui::CommandTypeId cmdDeleteEntity         = 11u;
    inline constexpr aru::ui::CommandTypeId cmdSetEntityTransform      = 12u;
    inline constexpr aru::ui::CommandTypeId cmdSetEntityVisible        = 13u;
    inline constexpr aru::ui::CommandTypeId cmdAddBehaviorNode         = 14u;
    inline constexpr aru::ui::CommandTypeId cmdRemoveBehaviorNode      = 15u;
    inline constexpr aru::ui::CommandTypeId cmdConnectBehaviorNodes    = 16u;
    inline constexpr aru::ui::CommandTypeId cmdDisconnectBehaviorNodes = 17u;
    inline constexpr aru::ui::CommandTypeId cmdUpdateBehaviorNode      = 18u;
    inline constexpr aru::ui::CommandTypeId cmdPaintSpriteStroke       = 19u;
    inline constexpr aru::ui::CommandTypeId cmdSetEntityMaterial       = 20u;

    struct EntityTransformRecord {
        uint64_t                        entityUid{0u};
        aru::engine::TransformComponent oldTransform{};
        aru::engine::TransformComponent newTransform{};
    };

    struct EntityVisibilityRecord {
        uint64_t entityUid{0u};
        bool     oldVisible{true};
        bool     newVisible{true};
    };

    struct EntitySnapshotRecord {
        uint64_t                             uid{0u};
        std::string                          name{};
        uint64_t                             parentUid{0u};
        aru::engine::TransformComponent      transform{};
        bool                                 hasMesh{false};
        aru::engine::MeshRendererComponent   mesh{};
        bool                                 hasSprite{false};
        aru::engine::SpriteRendererComponent sprite{};
        bool                                 hasCamera{false};
        aru::engine::CameraComponent         camera{};
        bool                                 hasLight{false};
        aru::engine::LightComponent          light{};
    };

    struct BehaviorNodeSnapshotRecord {
        aru::engine::BehaviorNode              node{};
        std::vector<aru::engine::BehaviorEdge> incidentEdges{};
    };

    struct BehaviorEdgeRecord {
        aru::engine::BehaviorEdge edge{};
    };

    struct BehaviorNodeEditRecord {
        aru::engine::BehaviorNode oldNode{};
        aru::engine::BehaviorNode newNode{};
    };

    struct SpriteStrokeRecord {
        uint32_t              oldWidth{16u};
        uint32_t              oldHeight{16u};
        std::vector<uint32_t> oldPixels{};
        uint32_t              newWidth{16u};
        uint32_t              newHeight{16u};
        std::vector<uint32_t> newPixels{};
    };

    struct EntityMaterialRecord {
        uint64_t        entityUid{0u};
        aru::math::Vec4 oldColor{};
        aru::math::Vec4 oldRimColor{};
        float           oldRimPower{3.0f};
        aru::math::Vec4 newColor{};
        aru::math::Vec4 newRimColor{};
        float           newRimPower{3.0f};
    };

    struct ShaderHotReloadEntry {
        std::string name{};
        std::string status{"Ready"};
        std::string lastDiagnostic{};
        bool        ok{true};
        uint32_t    reloadCount{0u};
    };

    struct EditorToast {
        std::string message{};
        float       remainingSeconds{2.6f};
        bool        isError{false};
    };

    struct EditorWorkspaceState {
        EditorLayerMode                         layerMode{EditorLayerMode::Creator};
        TargetBuildProfile                      targetProfile{TargetBuildProfile::Portable};
        ViewportDimension                       viewportDimension{ViewportDimension::Mode3D};
        PreviewState                            previewState{PreviewState::Editing};
        bool                                    darkTheme{true};
        bool                                    sceneDirty{false};
        bool                                    runtimeGameRunning{false};
        bool                                    justEnteredPreview{false};
        bool                                    wireframePipeline{false};
        bool                                    gridEnabled{true};
        bool                                    gizmoEnabled{true};
        bool                                    hasIconTexture{false};
        bool                                    secPlaybackOpen{true};
        bool                                    secTransformOpen{true};
        bool                                    secMaterialOpen{true};
        bool                                    secGraphicsOpen{true};
        bool                                    secBehaviorOpen{true};
        bool                                    spriteStrokeActive{false};
        bool                                    autoWatchShaders{false};
        float                                   triangleSpeed{1.0f};
        float                                   triangleScale{1.0f};
        float                                   leftSplitRatio{0.22f};
        float                                   rightSplitRatio{0.76f};
        float                                   bottomSplitRatio{0.68f};
        uint32_t                                selectedPassIndex{0u};
        uint32_t                                spriteCountTarget{64u};
        uint32_t                                bottomTabIndex{0u};
        uint32_t                                inspectorTabIndex{0u};
        uint32_t                                activeTransformTool{0u};
        uint32_t                                hoveredGizmoAxis{0u};
        uint32_t                                draggingGizmoAxis{0u};
        uint32_t                                selectedBehaviorNodeId{0u};
        uint32_t                                pendingLinkFromNodeId{0u};
        uint32_t                                spriteStrokeStartW{16u};
        uint32_t                                spriteStrokeStartH{16u};
        float                                   gizmoDragStartParam{0.0f};
        aru::engine::TransformComponent         gizmoDragStartTransform{};
        aru::engine::Scene                      scene{};
        aru::engine::EntityId                   selectedEntity{};
        SpritePixelCanvas                       spriteCanvas{};
        std::string                             spriteExportPath{"sprite_custom.png"};
        std::vector<uint32_t>                   spriteStrokeStartPixels{};
        std::array<ShaderHotReloadEntry, 5>     shaderStatuses{};
        std::string                             sceneName{"Default Showcase"};
        std::string                             activeScenePath{"scene_default.arucsn"};
        std::string                             previewSnapshotArucsn{};
        aru::engine::FixedStepClock             stepClock{};
        std::vector<EntityTransformRecord>      transformUndoRecords{};
        std::vector<EntityVisibilityRecord>     visibilityUndoRecords{};
        std::vector<EntitySnapshotRecord>       entityUndoRecords{};
        std::vector<BehaviorNodeSnapshotRecord> behaviorNodeUndoRecords{};
        std::vector<BehaviorEdgeRecord>         behaviorEdgeUndoRecords{};
        std::vector<BehaviorNodeEditRecord>     behaviorEditUndoRecords{};
        std::vector<SpriteStrokeRecord>         spriteUndoRecords{};
        std::vector<EntityMaterialRecord>       materialUndoRecords{};
        std::string                             sceneSearchFilter{};
        aru::renderer::RenderGraph              renderGraph{};
        aru::render3d::Camera3D                 camera3D{};
        aru::render2d::Camera2D                 camera2D{};
        aru::renderer::RenderPassId             scene3dPassId{aru::renderer::invalid_render_pass_id};
        aru::renderer::RenderPassId             grid3dPassId{aru::renderer::invalid_render_pass_id};
        aru::renderer::RenderPassId             gizmo3dPassId{aru::renderer::invalid_render_pass_id};
        aru::renderer::RenderPassId             sprite2dPassId{aru::renderer::invalid_render_pass_id};
        aru::renderer::RenderPassId             uiPassId{aru::renderer::invalid_render_pass_id};
        std::vector<EditorGraphNode>            renderGraphNodes{};
        aru::ui::CommandHistory                 commandHistory{128u};
        std::vector<std::string>                consoleLogs{};
        EditorLayoutConfig                      layoutConfig{};
        bool                                    settingsPopoverOpen{false};
        aru::math::Rect                         settingsButtonRect{};
        bool                                    materialPickerOpen{false};
        aru::math::Rect                         materialPickerButtonRect{};
        bool                                    uiAnimationsEnabled{false};
        std::vector<EditorToast>                toasts{};
        EditorThemePreset                       themePreset{EditorThemePreset::ObsidianSlate};
        EditorThemePreset                       appliedThemePreset{EditorThemePreset::ObsidianSlate};
        aru::ui::ThemeTokens                    themeCrossFadeFrom{};
        bool                                    themeCrossFadeActive{false};
        uint64_t                                themeCrossFadeGeneration{0u};
        bool                                    commandPaletteOpen{false};
        bool                                    commandPaletteJustOpened{false};
        std::string                             commandPaletteQuery{};
        uint32_t                                commandPaletteSelectedIndex{0u};
        bool                                    pendingLinkDragActive{false};
        bool                                    graphContextMenuOpen{false};
        aru::math::Vec2                         graphContextMenuScreenPos{};
        aru::math::Vec2                         graphContextMenuWorldPos{};
        aru::math::Vec2                         lastBehaviorMouseWorldPos{};
        uint32_t                                graphContextMenuNodeId{0u};
        bool                                    requestFitBehaviorCanvas{false};
        bool                                    focusCameraOnSelectedRequested{false};
        bool                                    behaviorCanvasHovered{false};
        bool                                    spriteEraseStrokeActive{false};
    };
}
