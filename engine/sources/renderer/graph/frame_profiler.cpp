module;
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <new>
#include <span>
#include <string>
#include <string_view>

module aru.renderer;

import aru.core;
import :graph.RenderGraph;
import :graph.FrameProfiler;

namespace aru::renderer {
    aru::base::Result<void> FrameProfiler::beginFrame(
        aru::graphics::Device&              device,
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot
    ) {
        if (frame_slot >= slots.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "FrameProfiler frame_slot is out of range.");
        }

        auto& slot = slots[frame_slot];
        if (slot.has_pending && gpu_supported && slot.query_pool.isValid()) {
            static_cast<void>(resolveSlot(device, frame_slot, false));
        }

        slot.pass_count  = 0u;
        slot.has_pending = false;

        if (gpu_supported && slot.query_pool.isValid()) {
            return cmd.resetQueryPool(slot.query_pool, 0u, max_passes * 2u);
        }
        return {};
    }

    uint32_t FrameProfiler::beginPass(
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        std::string_view                    name,
        RenderPassKind                      kind
    ) {
        if (frame_slot >= slots.size()) {
            return max_passes;
        }
        auto& slot = slots[frame_slot];
        if (slot.pass_count >= max_passes) {
            return max_passes;
        }

        const auto idx   = slot.pass_count++;
        auto&      entry = slot.passes[idx];
        entry.name         = std::string{name};
        entry.kind         = kind;
        entry.cpu_start_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        entry.cpu_time_ms  = 0.0;
        entry.draw_calls   = 0u;
        entry.gpu_written  = false;

        if (gpu_supported && slot.query_pool.isValid()) {
            if (cmd.writeTimestamp(slot.query_pool, idx * 2u, aru::graphics::PipelineStageFlag::TopOfPipe).has_value()) {
                entry.gpu_written = true;
            }
        }
        return idx;
    }

    void FrameProfiler::endPass(
        const aru::graphics::CommandBuffer& cmd,
        uint32_t                            frame_slot,
        uint32_t                            pass_index,
        uint32_t                            draw_calls
    ) {
        if (frame_slot >= slots.size() || pass_index >= max_passes) {
            return;
        }
        auto& slot = slots[frame_slot];
        if (pass_index >= slot.pass_count) {
            return;
        }

        auto&      entry  = slot.passes[pass_index];
        const auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        entry.cpu_time_ms = (now_ns >= entry.cpu_start_ns) ? (static_cast<double>(now_ns - entry.cpu_start_ns) * 1.0e-6) : 0.0;
        entry.draw_calls  = draw_calls;

        if (gpu_supported && entry.gpu_written && slot.query_pool.isValid()) {
            static_cast<void>(cmd.writeTimestamp(slot.query_pool, pass_index * 2u + 1u, aru::graphics::PipelineStageFlag::BottomOfPipe));
        }
    }

    void FrameProfiler::endFrame(uint32_t frame_slot) noexcept {
        if (frame_slot >= slots.size()) {
            return;
        }
        auto& slot       = slots[frame_slot];
        slot.has_pending = (slot.pass_count > 0u);

        if (!gpu_supported) {
            auto total_cpu = 0.0;
            last_snapshot.passes.resize(slot.pass_count);
            for (auto i = uint32_t{0u}; i < slot.pass_count; ++i) {
                const auto& p = slot.passes[i];
                total_cpu += p.cpu_time_ms;
                last_snapshot.passes[i] = PassTimingResult{
                    .name        = p.name,
                    .kind        = p.kind,
                    .cpu_time_ms = p.cpu_time_ms,
                    .gpu_time_ms = 0.0,
                    .draw_calls  = p.draw_calls
                };
            }
            last_snapshot.total_cpu_ms     = total_cpu;
            last_snapshot.total_gpu_ms     = 0.0;
            last_snapshot.smoothed_cpu_ms  = (last_snapshot.smoothed_cpu_ms <= 0.0) ? total_cpu : (last_snapshot.smoothed_cpu_ms * 0.85 + total_cpu * 0.15);
            last_snapshot.gpu_timing_valid = false;
        }
    }

    aru::base::Result<bool> FrameProfiler::resolveSlot(
        aru::graphics::Device& device,
        uint32_t               frame_slot,
        bool                   wait
    ) {
        if (frame_slot >= slots.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "FrameProfiler frame_slot is out of range.");
        }
        auto& slot = slots[frame_slot];
        if (!slot.has_pending || slot.pass_count == 0u) {
            return false;
        }

        auto gpu_ready = false;
        if (gpu_supported && slot.query_pool.isValid()) {
            const auto query_span = std::span<uint64_t>{slot.timestamp_scratch.data(), static_cast<size_t>(slot.pass_count) * 2u};
            const auto read_res   = device.readTimestampQueryResults(slot.query_pool, 0u, query_span, wait);
            if (!read_res) {
                return std::unexpected(read_res.error());
            }
            gpu_ready = *read_res;
            if (!gpu_ready) {
                return false;
            }
        }

        auto total_cpu = 0.0;
        auto total_gpu = 0.0;
        last_snapshot.passes.resize(slot.pass_count);
        for (auto i = uint32_t{0u}; i < slot.pass_count; ++i) {
            const auto& p      = slot.passes[i];
            auto        gpu_ms = 0.0;
            if (gpu_ready && p.gpu_written) {
                const auto t0 = slot.timestamp_scratch[i * 2u];
                const auto t1 = slot.timestamp_scratch[i * 2u + 1u];
                if (t1 >= t0) {
                    const auto delta_ns = static_cast<double>(t1 - t0) * static_cast<double>(timestamp_period_ns);
                    gpu_ms              = delta_ns * 1.0e-6;
                }
            }
            total_cpu += p.cpu_time_ms;
            total_gpu += gpu_ms;
            last_snapshot.passes[i] = PassTimingResult{
                .name        = p.name,
                .kind        = p.kind,
                .cpu_time_ms = p.cpu_time_ms,
                .gpu_time_ms = gpu_ms,
                .draw_calls  = p.draw_calls
            };
        }

        last_snapshot.total_cpu_ms     = total_cpu;
        last_snapshot.total_gpu_ms     = total_gpu;
        last_snapshot.smoothed_cpu_ms  = (last_snapshot.smoothed_cpu_ms <= 0.0) ? total_cpu : (last_snapshot.smoothed_cpu_ms * 0.85 + total_cpu * 0.15);
        last_snapshot.smoothed_gpu_ms  = (last_snapshot.smoothed_gpu_ms <= 0.0) ? total_gpu : (last_snapshot.smoothed_gpu_ms * 0.85 + total_gpu * 0.15);
        last_snapshot.gpu_timing_valid = gpu_ready;
        slot.has_pending               = false;
        return true;
    }

    void FrameProfiler::syncToRenderGraph(RenderGraph& graph) const noexcept {
        for (const auto& p : last_snapshot.passes) {
            if (const auto* info = graph.findPassByName(p.name)) {
                graph.recordPassTimings(info->id, p.cpu_time_ms, p.gpu_time_ms);
            }
        }
    }

    const FrameProfileSnapshot& FrameProfiler::lastSnapshot() const noexcept {
        return last_snapshot;
    }

    bool FrameProfiler::isGpuTimingSupported() const noexcept {
        return gpu_supported;
    }

    void FrameProfiler::destroy(aru::graphics::Device& device) noexcept {
        for (auto& slot : slots) {
            if (slot.query_pool.isValid()) {
                static_cast<void>(device.destroyQueryPool(slot.query_pool));
                slot.query_pool = {};
            }
            slot.passes.clear();
            slot.timestamp_scratch.clear();
            slot.pass_count  = 0u;
            slot.has_pending = false;
        }
        slots.clear();
        gpu_supported       = false;
        timestamp_period_ns = 0.0f;
    }

    aru::base::Result<FrameProfilerHandle> createFrameProfiler(
        aru::graphics::Device&   device,
        const FrameProfilerDesc& desc
    ) {
        if (desc.max_frames_in_flight == 0u || desc.max_passes_per_frame == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "FrameProfiler frame and pass counts must be non-zero.");
        }

        auto* raw = new (std::nothrow) FrameProfiler();
        if (raw == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Failed to allocate FrameProfiler.");
        }

        auto handle                 = aru::base::adoptHandle(raw);
        handle->max_passes          = std::clamp(desc.max_passes_per_frame, uint32_t{1u}, uint32_t{64u});
        handle->timestamp_period_ns = device.timestampPeriodNs();
        handle->gpu_supported       = device.isTimestampQuerySupported();
        handle->slots.resize(desc.max_frames_in_flight);

        for (auto& slot : handle->slots) {
            slot.passes.resize(handle->max_passes);
            slot.timestamp_scratch.assign(static_cast<size_t>(handle->max_passes) * 2u, uint64_t{0u});
            if (handle->gpu_supported) {
                auto pool_res = device.createTimestampQueryPool(aru::graphics::TimestampQueryPoolDesc{
                    .query_count = handle->max_passes * 2u
                });
                if (!pool_res) {
                    handle->destroy(device);
                    return std::unexpected(std::move(pool_res.error()));
                }
                slot.query_pool = *pool_res;
            }
        }
        return handle;
    }
}
