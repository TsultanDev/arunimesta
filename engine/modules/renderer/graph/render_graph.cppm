module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.renderer:graph.RenderGraph;

import aru.core;

export namespace aru::renderer {
    using RenderPassId = uint32_t;

    inline constexpr auto invalid_render_pass_id = RenderPassId{0u};

    enum class RenderPassKind : uint32_t {
        Scene2D   = 0,
        Scene3D   = 1,
        UiOverlay   = 2,
        Custom      = 3,
        PostProcess = 4
    };

    [[nodiscard]] constexpr std::string_view renderPassKindName(RenderPassKind kind) noexcept {
        switch (kind) {
            case RenderPassKind::Scene2D:
                return "Scene2D";
            case RenderPassKind::Scene3D:
                return "Scene3D";
            case RenderPassKind::UiOverlay:
                return "UiOverlay";
            case RenderPassKind::PostProcess:
                return "PostProcess";
            case RenderPassKind::Custom:
            default:
                return "Custom";
        }
    }

    struct RenderPassDesc {
        std::string               name{};
        RenderPassKind            kind{RenderPassKind::Custom};
        bool                      enabled{true};
        bool                      vulkan_only{false};
        aru::graphics::ClearColor clear_color{0.08f, 0.10f, 0.14f, 1.0f};
    };

    struct RenderPassInfo {
        RenderPassId              id{invalid_render_pass_id};
        std::string               name{};
        RenderPassKind            kind{RenderPassKind::Custom};
        bool                      enabled{true};
        bool                      vulkan_only{false};
        aru::graphics::ClearColor clear_color{0.08f, 0.10f, 0.14f, 1.0f};
        uint32_t                  draw_calls{0u};
        uint32_t                  primitives{0u};
        double                    cpu_time_ms{0.0};
        double                    gpu_time_ms{0.0};
    };

    class RenderGraph {
        std::vector<RenderPassInfo> pass_list{};
        RenderPassId                next_pass_id{1u};

        public:
        void                                          clear() noexcept;
        RenderPassId                                  addPass(RenderPassDesc desc);
        [[nodiscard]] size_t                          passCount() const noexcept;
        [[nodiscard]] std::span<const RenderPassInfo> passes() const noexcept;
        [[nodiscard]] const RenderPassInfo*           findPass(RenderPassId id) const noexcept;
        [[nodiscard]] const RenderPassInfo*           findPassByName(std::string_view name) const noexcept;
        bool                                          setPassEnabled(RenderPassId id, bool enabled) noexcept;
        bool                                          setPassClearColor(RenderPassId id, const aru::graphics::ClearColor& clear_color) noexcept;
        void                                          beginFrameStats() noexcept;
        bool                                          recordPassStats(RenderPassId id, uint32_t draw_calls, uint32_t primitives) noexcept;
        bool                                          recordPassTimings(RenderPassId id, double cpu_time_ms, double gpu_time_ms) noexcept;
        [[nodiscard]] uint32_t                        totalDrawCalls() const noexcept;
        [[nodiscard]] uint32_t                        totalPrimitives() const noexcept;
        [[nodiscard]] double                          totalCpuTimeMs() const noexcept;
        [[nodiscard]] double                          totalGpuTimeMs() const noexcept;
        [[nodiscard]] size_t                          enabledPassCount() const noexcept;
    };
}
