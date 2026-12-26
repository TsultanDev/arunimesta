module;
#include "vulkan_internal.hpp"

#include <cstdint>
#include <string>

module aru.core;

import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Queue;

namespace aru::graphics {
    Queue::Queue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags) noexcept
        : nativeHandle{rawHandle},
          ownerDeviceState{deviceState},
          familyIndex{queueFamilyIndex},
          queueIndex{indexInFamily},
          flags{queueFlags} {}

    Queue::~Queue() noexcept {
        nativeHandle     = nullptr;
        ownerDeviceState = nullptr;
    }

    handle::Queue::Queue(aru::graphics::Queue& target) noexcept
        : baseQueue{target} {}

    uint32_t handle::Queue::familyIndex() const noexcept {
        return baseQueue.familyIndex;
    }

    uint32_t handle::Queue::queueIndex() const noexcept {
        return baseQueue.queueIndex;
    }

    aru::base::Flags<QueueFlag> handle::Queue::flags() const noexcept {
        return baseQueue.flags;
    }

    bool handle::Queue::isValid() const noexcept {
        return (baseQueue.nativeHandle != nullptr) && (baseQueue.ownerDeviceState != nullptr);
    }

    aru::base::Result<void> handle::Queue::waitIdle() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseQueue.ownerDeviceState);
        if (state->dispatch.queueWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueueWaitIdle is not resolved on device dispatch table");
        }

        const VkResult result = state->dispatch.queueWaitIdle(static_cast<VkQueue>(baseQueue.nativeHandle));
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueWaitIdle failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }
}
