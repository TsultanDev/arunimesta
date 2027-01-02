module;
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

export module aru.renderer:graph.FrameProfiler;

import aru.core;
import :graph.RenderGraph;

export namespace aru::renderer {
    struct PassTimingResult {
        std::string    name{};
        RenderPassKind kind{RenderPassKind::Custom};
        double         cpu_time_ms{0.0};
        double         gpu_time_ms{0.0};
        uint32_t       draw_calls{0u};
    };

    struct FrameProfileSnapshot {
        double                        total_cpu_ms{0.0};
        double                        total_gpu_ms{0.0};
        double                        smoothed_cpu_ms{0.0};
        double                        smoothed_gpu_ms{0.0};
        bool                          gpu_timing_valid{false};
        std::vector<PassTimingResult> passes{};
    };

    struct FrameProfilerDesc {
        uint32_t max_frames_in_flight{2u};
        uint32_t max_passes_per_frame{16u};
    };

    class FrameProfiler;
    using FrameProfilerHandle = aru::base::Handle<FrameProfiler>;
}

namespace aru::renderer {
    struct FrameProfilerPendingPass {
        std::string    name{};
        RenderPassKind kind{RenderPassKind::Custom};
        int64_t        cpu_start_ns{0};
        double         cpu_time_ms{0.0};
        uint32_t       draw_calls{0u};
        bool           gpu_written{false};
    };

    struct FrameProfilerSlot {
        aru::graphics::QueryPoolHandle        query_pool{};
        std::vector<FrameProfilerPendingPass> passes{};
        std::vector<uint64_t>                 timestamp_scratch{};
        uint32_t                              pass_count{0u};
        bool                                  has_pending{false};
    };
}

export namespace aru::renderer {
    class FrameProfiler {
        std::vector<FrameProfilerSlot> slots{};
        uint32_t                       max_passes{16u};
        float                          timestamp_period_ns{0.0f};
        bool                           gpu_supported{false};
        FrameProfileSnapshot           last_snapshot{};

        FrameProfiler() = default;

        friend aru::base::Result<FrameProfilerHandle> createFrameProfiler(aru::graphics::Device& device, const FrameProfilerDesc& desc);

        public:
        ~FrameProfiler() noexcept = default;

        FrameProfiler(const FrameProfiler&)            = delete("Pinned engine object; manage via Handle<T>");
        FrameProfiler& operator=(const FrameProfiler&) = delete("Pinned engine object; manage via Handle<T>");

        FrameProfiler(FrameProfiler&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        FrameProfiler& operator=(FrameProfiler&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<void> beginFrame(
            aru::graphics::Device&              device,
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot
        );
        [[nodiscard]] uint32_t beginPass(
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot,
            std::string_view                    name,
            RenderPassKind                      kind = RenderPassKind::Custom
        );
        void endPass(
            const aru::graphics::CommandBuffer& cmd,
            uint32_t                            frame_slot,
            uint32_t                            pass_index,
            uint32_t                            draw_calls = 0u
        );
        void endFrame(uint32_t frame_slot) noexcept;

        [[nodiscard]] aru::base::Result<bool> resolveSlot(
            aru::graphics::Device& device,
            uint32_t               frame_slot,
            bool                   wait = true
        );
        void syncToRenderGraph(RenderGraph& graph) const noexcept;

        [[nodiscard]] const FrameProfileSnapshot& lastSnapshot() const noexcept;
        [[nodiscard]] bool                        isGpuTimingSupported() const noexcept;
        void                                      destroy(aru::graphics::Device& device) noexcept;
    };

    static_assert(aru::base::PinnedObject<FrameProfiler>);

    [[nodiscard]] aru::base::Result<FrameProfilerHandle> createFrameProfiler(
        aru::graphics::Device&   device,
        const FrameProfilerDesc& desc = {}
    );
}
