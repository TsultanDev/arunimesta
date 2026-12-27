module;
#include "vulkan_internal.hpp"

#include <cstdint>
#include <string>

module aru.core;

import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Sync;

namespace aru::graphics {
    BinarySemaphore::BinarySemaphore(uint32_t semaphoreId, uint64_t rawHandle, void* deviceState) noexcept
        : id{semaphoreId},
          nativeHandle{rawHandle},
          ownerDeviceState{deviceState} {}

    BinarySemaphore::~BinarySemaphore() noexcept {
        if (nativeHandle != 0u && ownerDeviceState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(ownerDeviceState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySemaphore != nullptr) {
                state->dispatch.destroySemaphore(state->device, detail::uint64ToHandle<VkSemaphore>(nativeHandle), nullptr);
            }
            nativeHandle = 0u;
        }
        ownerDeviceState = nullptr;
    }

    aru::base::Result<BinarySemaphoreOwner> BinarySemaphore::create(uint32_t semaphoreId, void* deviceState) {
        if (deviceState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device state is null");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(deviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan device or vkCreateSemaphore is not initialized");
        }

        VkSemaphoreCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkSemaphore    vkSemaphore = VK_NULL_HANDLE;
        const VkResult result      = state->dispatch.createSemaphore(state->device, &createInfo, nullptr, &vkSemaphore);
        if (result != VK_SUCCESS || vkSemaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (binary) failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return aru::base::adoptOwner(new BinarySemaphore(semaphoreId, detail::handleToUint64(vkSemaphore), deviceState));
    }

    TimelineSemaphore::TimelineSemaphore(uint32_t semaphoreId, uint64_t rawHandle, void* deviceState) noexcept
        : id{semaphoreId},
          nativeHandle{rawHandle},
          ownerDeviceState{deviceState} {}

    TimelineSemaphore::~TimelineSemaphore() noexcept {
        if (nativeHandle != 0u && ownerDeviceState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(ownerDeviceState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySemaphore != nullptr) {
                state->dispatch.destroySemaphore(state->device, detail::uint64ToHandle<VkSemaphore>(nativeHandle), nullptr);
            }
            nativeHandle = 0u;
        }
        ownerDeviceState = nullptr;
    }

    aru::base::Result<TimelineSemaphoreOwner> TimelineSemaphore::create(uint32_t semaphoreId, void* deviceState, uint64_t initialValue) {
        if (deviceState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device state is null");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(deviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan device or vkCreateSemaphore is not initialized");
        }

        VkSemaphoreTypeCreateInfo typeInfo{};
        typeInfo.sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        typeInfo.initialValue  = initialValue;

        VkSemaphoreCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        createInfo.pNext = &typeInfo;

        VkSemaphore    vkSemaphore = VK_NULL_HANDLE;
        const VkResult result      = state->dispatch.createSemaphore(state->device, &createInfo, nullptr, &vkSemaphore);
        if (result != VK_SUCCESS || vkSemaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (timeline) failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return aru::base::adoptOwner(new TimelineSemaphore(semaphoreId, detail::handleToUint64(vkSemaphore), deviceState));
    }

    handle::BinarySemaphore::BinarySemaphore(aru::graphics::BinarySemaphore& target) noexcept
        : baseSemaphore{target} {}

    uint32_t handle::BinarySemaphore::id() const noexcept {
        return baseSemaphore.id;
    }

    bool handle::BinarySemaphore::isValid() const noexcept {
        return (baseSemaphore.nativeHandle != 0u) && (baseSemaphore.ownerDeviceState != nullptr);
    }

    handle::TimelineSemaphore::TimelineSemaphore(aru::graphics::TimelineSemaphore& target) noexcept
        : baseSemaphore{target} {}

    uint32_t handle::TimelineSemaphore::id() const noexcept {
        return baseSemaphore.id;
    }

    bool handle::TimelineSemaphore::isValid() const noexcept {
        return (baseSemaphore.nativeHandle != 0u) && (baseSemaphore.ownerDeviceState != nullptr);
    }

    aru::base::Result<uint64_t> handle::TimelineSemaphore::value() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseSemaphore.ownerDeviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.getSemaphoreCounterValue == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkGetSemaphoreCounterValue is not resolved");
        }

        uint64_t       currentValue = 0u;
        const VkResult result       = state->dispatch.getSemaphoreCounterValue(
            state->device,
            detail::uint64ToHandle<VkSemaphore>(baseSemaphore.nativeHandle),
            &currentValue
        );
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkGetSemaphoreCounterValue failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return currentValue;
    }

    aru::base::Result<bool> handle::TimelineSemaphore::wait(uint64_t targetValue, uint64_t timeoutNanoseconds) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseSemaphore.ownerDeviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.waitSemaphores == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkWaitSemaphores is not resolved");
        }

        const VkSemaphore vkSemaphore = detail::uint64ToHandle<VkSemaphore>(baseSemaphore.nativeHandle);

        VkSemaphoreWaitInfo waitInfo{};
        waitInfo.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        waitInfo.semaphoreCount = 1u;
        waitInfo.pSemaphores    = &vkSemaphore;
        waitInfo.pValues        = &targetValue;

        const VkResult result = state->dispatch.waitSemaphores(state->device, &waitInfo, timeoutNanoseconds);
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

    aru::base::Result<void> handle::TimelineSemaphore::signal(uint64_t nextValue) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "TimelineSemaphore handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseSemaphore.ownerDeviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.signalSemaphore == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkSignalSemaphore is not resolved");
        }

        VkSemaphoreSignalInfo signalInfo{};
        signalInfo.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO;
        signalInfo.semaphore = detail::uint64ToHandle<VkSemaphore>(baseSemaphore.nativeHandle);
        signalInfo.value     = nextValue;

        const VkResult result = state->dispatch.signalSemaphore(state->device, &signalInfo);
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
