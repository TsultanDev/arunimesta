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
        passList.clear();
        nextPassId = 1u;
    }

    RenderPassId RenderGraph::addPass(RenderPassDesc desc) {
        if (nextPassId == invalidRenderPassId) {
            return invalidRenderPassId;
        }

        const RenderPassId assignedId = nextPassId;
        ++nextPassId;

        passList.push_back(RenderPassInfo{
            .id         = assignedId,
            .name       = std::move(desc.name),
            .kind       = desc.kind,
            .enabled    = desc.enabled,
            .vulkanOnly = desc.vulkanOnly,
            .clearColor = desc.clearColor,
            .drawCalls  = 0u,
            .primitives = 0u
        });
        return assignedId;
    }

    size_t RenderGraph::passCount() const noexcept {
        return passList.size();
    }

    std::span<const RenderPassInfo> RenderGraph::passes() const noexcept {
        return passList;
    }

    const RenderPassInfo* RenderGraph::findPass(RenderPassId id) const noexcept {
        if (id == invalidRenderPassId) {
            return nullptr;
        }
        for (const RenderPassInfo& pass : passList) {
            if (pass.id == id) {
                return &pass;
            }
        }
        return nullptr;
    }

    const RenderPassInfo* RenderGraph::findPassByName(std::string_view name) const noexcept {
        for (const RenderPassInfo& pass : passList) {
            if (pass.name == name) {
                return &pass;
            }
        }
        return nullptr;
    }

    bool RenderGraph::setPassEnabled(RenderPassId id, bool enabled) noexcept {
        if (id == invalidRenderPassId) {
            return false;
        }
        for (RenderPassInfo& pass : passList) {
            if (pass.id == id) {
                pass.enabled = enabled;
                return true;
            }
        }
        return false;
    }

    bool RenderGraph::setPassClearColor(RenderPassId id, const aru::graphics::ClearColor& clearColor) noexcept {
        if (id == invalidRenderPassId) {
            return false;
        }
        for (RenderPassInfo& pass : passList) {
            if (pass.id == id) {
                pass.clearColor = clearColor;
                return true;
            }
        }
        return false;
    }

    void RenderGraph::beginFrameStats() noexcept {
        for (RenderPassInfo& pass : passList) {
            pass.drawCalls  = 0u;
            pass.primitives = 0u;
        }
    }

    bool RenderGraph::recordPassStats(RenderPassId id, uint32_t drawCalls, uint32_t primitives) noexcept {
        if (id == invalidRenderPassId) {
            return false;
        }
        for (RenderPassInfo& pass : passList) {
            if (pass.id == id) {
                pass.drawCalls  = drawCalls;
                pass.primitives = primitives;
                return true;
            }
        }
        return false;
    }

    uint32_t RenderGraph::totalDrawCalls() const noexcept {
        uint32_t total = 0u;
        for (const RenderPassInfo& pass : passList) {
            if (pass.enabled) {
                total += pass.drawCalls;
            }
        }
        return total;
    }

    uint32_t RenderGraph::totalPrimitives() const noexcept {
        uint32_t total = 0u;
        for (const RenderPassInfo& pass : passList) {
            if (pass.enabled) {
                total += pass.primitives;
            }
        }
        return total;
    }

    size_t RenderGraph::enabledPassCount() const noexcept {
        size_t count = 0u;
        for (const RenderPassInfo& pass : passList) {
            if (pass.enabled) {
                ++count;
            }
        }
        return count;
    }
}
