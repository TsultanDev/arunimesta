module;
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.editor:Types;

import aru.core;
import aru.renderer;
import aru.ui;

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

    inline constexpr aru::ui::CommandTypeId cmdSetLayerMode     = 1u;
    inline constexpr aru::ui::CommandTypeId cmdSetTargetProfile = 2u;
    inline constexpr aru::ui::CommandTypeId cmdSetPlaying       = 3u;
    inline constexpr aru::ui::CommandTypeId cmdSetTriangleSpeed = 4u;
    inline constexpr aru::ui::CommandTypeId cmdSetTriangleScale = 5u;
    inline constexpr aru::ui::CommandTypeId cmdSetDarkTheme     = 6u;
    inline constexpr aru::ui::CommandTypeId cmdSetWireframe     = 7u;
    inline constexpr aru::ui::CommandTypeId cmdSetPassEnabled   = 8u;

    struct EditorWorkspaceState {
        EditorLayerMode              layerMode{EditorLayerMode::Creator};
        TargetBuildProfile           targetProfile{TargetBuildProfile::Portable};
        bool                         darkTheme{true};
        bool                         playing{true};
        bool                         wireframePipeline{false};
        bool                         gridEnabled{true};
        bool                         hasIconTexture{false};
        bool                         secPlaybackOpen{true};
        bool                         secTransformOpen{true};
        bool                         secGraphicsOpen{true};
        float                        triangleSpeed{1.0f};
        float                        triangleScale{1.0f};
        float                        leftSplitRatio{0.22f};
        float                        rightSplitRatio{0.76f};
        float                        bottomSplitRatio{0.68f};
        uint32_t                     selectedItemIndex{0u};
        uint32_t                     selectedPassIndex{0u};
        uint32_t                     spriteCountTarget{64u};
        uint32_t                     bottomTabIndex{0u};
        uint32_t                     inspectorTabIndex{0u};
        uint32_t                     activeTransformTool{0u};
        std::array<bool, 4>          itemVisible{true, true, true, true};
        std::string                  sceneSearchFilter{};
        aru::renderer::RenderGraph   renderGraph{};
        aru::render2d::Camera2D      camera2D{};
        aru::renderer::RenderPassId  sprite2dPassId{aru::renderer::invalidRenderPassId};
        aru::renderer::RenderPassId  trianglePassId{aru::renderer::invalidRenderPassId};
        aru::renderer::RenderPassId  uiPassId{aru::renderer::invalidRenderPassId};
        std::vector<EditorGraphNode> behaviorNodes{};
        std::vector<EditorGraphNode> renderGraphNodes{};
        aru::ui::CommandHistory      commandHistory{128u};
        std::vector<std::string>     consoleLogs{};
    };
}
