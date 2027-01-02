module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

module aru.renderer;

import :graph.RenderGraph;

namespace aru::renderer {
    void RenderGraph::clear() noexcept {
        pass_list.clear();
        next_pass_id = 1u;
    }

    RenderPassId RenderGraph::addPass(RenderPassDesc desc) {
        if (next_pass_id == invalid_render_pass_id) {
            return invalid_render_pass_id;
        }

        const auto assigned_id = next_pass_id;
        ++next_pass_id;

        pass_list.push_back(RenderPassInfo{
            .id          = assigned_id,
            .name        = std::move(desc.name),
            .kind        = desc.kind,
            .enabled     = desc.enabled,
            .vulkan_only = desc.vulkan_only,
            .clear_color = desc.clear_color,
            .draw_calls  = 0u,
            .primitives  = 0u
        });
        return assigned_id;
    }

    size_t RenderGraph::passCount() const noexcept {
        return pass_list.size();
    }

    std::span<const RenderPassInfo> RenderGraph::passes() const noexcept {
        return pass_list;
    }

    const RenderPassInfo* RenderGraph::findPass(RenderPassId id) const noexcept {
        if (id == invalid_render_pass_id) {
            return nullptr;
        }
        for (const auto& pass : pass_list) {
            if (pass.id == id) {
                return &pass;
            }
        }
        return nullptr;
    }

    const RenderPassInfo* RenderGraph::findPassByName(std::string_view name) const noexcept {
        for (const auto& pass : pass_list) {
            if (pass.name == name) {
                return &pass;
            }
        }
        return nullptr;
    }

    bool RenderGraph::setPassEnabled(RenderPassId id, bool enabled) noexcept {
        if (id == invalid_render_pass_id) {
            return false;
        }
        for (auto& pass : pass_list) {
            if (pass.id == id) {
                pass.enabled = enabled;
                return true;
            }
        }
        return false;
    }

    bool RenderGraph::setPassClearColor(RenderPassId id, const aru::graphics::ClearColor& clear_color) noexcept {
        if (id == invalid_render_pass_id) {
            return false;
        }
        for (auto& pass : pass_list) {
            if (pass.id == id) {
                pass.clear_color = clear_color;
                return true;
            }
        }
        return false;
    }

    void RenderGraph::beginFrameStats() noexcept {
        for (auto& pass : pass_list) {
            pass.draw_calls  = 0u;
            pass.primitives  = 0u;
            pass.cpu_time_ms = 0.0;
            pass.gpu_time_ms = 0.0;
        }
    }

    bool RenderGraph::recordPassStats(RenderPassId id, uint32_t draw_calls, uint32_t primitives) noexcept {
        if (id == invalid_render_pass_id) {
            return false;
        }
        for (auto& pass : pass_list) {
            if (pass.id == id) {
                pass.draw_calls = draw_calls;
                pass.primitives = primitives;
                return true;
            }
        }
        return false;
    }

    bool RenderGraph::recordPassTimings(RenderPassId id, double cpu_time_ms, double gpu_time_ms) noexcept {
        if (id == invalid_render_pass_id) {
            return false;
        }
        for (auto& pass : pass_list) {
            if (pass.id == id) {
                pass.cpu_time_ms = (cpu_time_ms >= 0.0) ? cpu_time_ms : 0.0;
                pass.gpu_time_ms = (gpu_time_ms >= 0.0) ? gpu_time_ms : 0.0;
                return true;
            }
        }
        return false;
    }

    uint32_t RenderGraph::totalDrawCalls() const noexcept {
        auto total = uint32_t{0u};
        for (const auto& pass : pass_list) {
            if (pass.enabled) {
                total += pass.draw_calls;
            }
        }
        return total;
    }

    uint32_t RenderGraph::totalPrimitives() const noexcept {
        auto total = uint32_t{0u};
        for (const auto& pass : pass_list) {
            if (pass.enabled) {
                total += pass.primitives;
            }
        }
        return total;
    }

    double RenderGraph::totalCpuTimeMs() const noexcept {
        auto total = 0.0;
        for (const auto& pass : pass_list) {
            if (pass.enabled) {
                total += pass.cpu_time_ms;
            }
        }
        return total;
    }

    double RenderGraph::totalGpuTimeMs() const noexcept {
        auto total = 0.0;
        for (const auto& pass : pass_list) {
            if (pass.enabled) {
                total += pass.gpu_time_ms;
            }
        }
        return total;
    }

    size_t RenderGraph::enabledPassCount() const noexcept {
        auto count = size_t{0u};
        for (const auto& pass : pass_list) {
            if (pass.enabled) {
                ++count;
            }
        }
        return count;
    }
}
