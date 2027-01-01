module;
#include "vulkan_internal.hpp"

#include <cstdint>
#include <string>

module aru.core;

import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Device;

namespace aru::graphics {
    BinarySemaphore::BinarySemaphore(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state) noexcept
        : semaphore_id{id_value},
          native_handle{raw_handle},
          owner_device{owner},
          owner_device_state{device_state} {}

    void BinarySemaphore::teardownResources() noexcept {
        if (native_handle != 0u && owner_device_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySemaphore != nullptr) {
                state->dispatch.destroySemaphore(state->device, detail::uint64ToHandle<VkSemaphore>(native_handle), nullptr);
            }
            native_handle = 0u;
        }
        owner_device_state = nullptr;
    }

    BinarySemaphore::~BinarySemaphore() noexcept {
        teardownResources();
        if (owner_device != nullptr) {
            DeviceInternal::detachBinarySemaphore(*owner_device, this);
            owner_device = nullptr;
        }
    }

    aru::base::Result<BinarySemaphoreHandle> BinarySemaphore::create(uint32_t id_value, Device* owner, void* device_state) {
        if (device_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device state is null");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan device or vkCreateSemaphore is not initialized");
        }

        auto create_info  = VkSemaphoreCreateInfo{};
        create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        auto       vk_semaphore = VkSemaphore{VK_NULL_HANDLE};
        const auto result       = state->dispatch.createSemaphore(state->device, &create_info, nullptr, &vk_semaphore);
        if (result != VK_SUCCESS || vk_semaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (binary) failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return aru::base::adoptHandle(new BinarySemaphore(id_value, detail::handleToUint64(vk_semaphore), owner, device_state));
    }

    uint32_t BinarySemaphore::id() const noexcept {
        return semaphore_id;
    }

    bool BinarySemaphore::isValid() const noexcept {
        return (native_handle != 0u) && (owner_device_state != nullptr);
    }

    TimelineSemaphore::TimelineSemaphore(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state) noexcept
        : semaphore_id{id_value},
          native_handle{raw_handle},
          owner_device{owner},
          owner_device_state{device_state} {}

    void TimelineSemaphore::teardownResources() noexcept {
        if (native_handle != 0u && owner_device_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySemaphore != nullptr) {
                state->dispatch.destroySemaphore(state->device, detail::uint64ToHandle<VkSemaphore>(native_handle), nullptr);
            }
            native_handle = 0u;
        }
        owner_device_state = nullptr;
    }

    TimelineSemaphore::~TimelineSemaphore() noexcept {
        teardownResources();
        if (owner_device != nullptr) {
            DeviceInternal::detachTimelineSemaphore(*owner_device, this);
            owner_device = nullptr;
        }
    }

    aru::base::Result<TimelineSemaphoreHandle> TimelineSemaphore::create(uint32_t id_value, Device* owner, void* device_state, uint64_t initial_value) {
        if (device_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device state is null");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan device or vkCreateSemaphore is not initialized");
        }

        auto type_info          = VkSemaphoreTypeCreateInfo{};
        type_info.sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        type_info.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        type_info.initialValue  = initial_value;

        auto create_info  = VkSemaphoreCreateInfo{};
        create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        create_info.pNext = &type_info;

        auto       vk_semaphore = VkSemaphore{VK_NULL_HANDLE};
        const auto result       = state->dispatch.createSemaphore(state->device, &create_info, nullptr, &vk_semaphore);
        if (result != VK_SUCCESS || vk_semaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (timeline) failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return aru::base::adoptHandle(new TimelineSemaphore(id_value, detail::handleToUint64(vk_semaphore), owner, device_state));
    }

    uint32_t TimelineSemaphore::id() const noexcept {
        return semaphore_id;
    }

    bool TimelineSemaphore::isValid() const noexcept {
        return (native_handle != 0u) && (owner_device_state != nullptr);
    }

    aru::base::Result<uint64_t> TimelineSemaphore::value() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.getSemaphoreCounterValue == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkGetSemaphoreCounterValue is not resolved");
        }

        auto       current_value = uint64_t{0u};
        const auto result        = state->dispatch.getSemaphoreCounterValue(
            state->device,
            detail::uint64ToHandle<VkSemaphore>(native_handle),
            &current_value
        );
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkGetSemaphoreCounterValue failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return current_value;
    }

    aru::base::Result<bool> TimelineSemaphore::wait(uint64_t target_value, uint64_t timeout_nanoseconds) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.waitSemaphores == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkWaitSemaphores is not resolved");
        }

        const auto vk_semaphore = detail::uint64ToHandle<VkSemaphore>(native_handle);

        auto wait_info           = VkSemaphoreWaitInfo{};
        wait_info.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        wait_info.semaphoreCount = 1u;
        wait_info.pSemaphores    = &vk_semaphore;
        wait_info.pValues        = &target_value;

        const auto result = state->dispatch.waitSemaphores(state->device, &wait_info, timeout_nanoseconds);
        if (result == VK_SUCCESS) {
            return true;
        }
        if (result == VK_TIMEOUT) {
            return false;
        }

        return aru::base::makeUnexpected(
            aru::base::ErrorCode::GraphicsFailure,
            std::string{"vkWaitSemaphores failed: "} + std::string{detail::vkResultName(result)},
            static_cast<int64_t>(result)
        );
    }

    aru::base::Result<void> TimelineSemaphore::signal(uint64_t next_value) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.signalSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkSignalSemaphore is not resolved");
        }

        auto signal_info      = VkSemaphoreSignalInfo{};
        signal_info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO;
        signal_info.semaphore = detail::uint64ToHandle<VkSemaphore>(native_handle);
        signal_info.value     = next_value;

        const auto result = state->dispatch.signalSemaphore(state->device, &signal_info);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkSignalSemaphore failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }
}
