module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Sync;
import :graphics.Swapchain;
import :graphics.Command;
import :graphics.Queue;
import :graphics.Device;
import :graphics.Instance;

namespace aru::graphics {
    namespace {
        void addUniqueFamily(std::vector<uint32_t>& families, uint32_t familyIndex) {
            if (familyIndex == aru::base::invalidIndex) {
                return;
            }
            for (const uint32_t existing : families) {
                if (existing == familyIndex) {
                    return;
                }
            }
            families.push_back(familyIndex);
        }

        [[nodiscard]] aru::base::Flags<QueueFlag> findFamilyFlags(const std::vector<QueueFamilyInfo>& families, uint32_t familyIndex) noexcept {
            for (const QueueFamilyInfo& info : families) {
                if (info.familyIndex == familyIndex) {
                    return info.flags;
                }
            }
            return {};
        }
    }

    Device::Device(uint32_t deviceId, void* state, AdapterInfo info, ApiVersion apiVersion, aru::base::Flags<FeatureFlag> features) noexcept
        : id{deviceId},
          nativeState{state},
          adapterInfo{std::move(info)},
          activeApiVersion{apiVersion},
          enabledFeatures{features} {}

    Device::~Device() noexcept {
        if (nativeState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(nativeState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.deviceWaitIdle != nullptr) {
                static_cast<void>(state->dispatch.deviceWaitIdle(state->device));
            }
            while (!commandPools.empty()) {
                commandPools.pop_back();
            }
            while (!swapchains.empty()) {
                swapchains.pop_back();
            }
            while (!timelineSemaphores.empty()) {
                timelineSemaphores.pop_back();
            }
            while (!binarySemaphores.empty()) {
                binarySemaphores.pop_back();
            }
            while (!queues.empty()) {
                queues.pop_back();
            }
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyDevice != nullptr) {
                state->dispatch.destroyDevice(state->device, nullptr);
                state->device = VK_NULL_HANDLE;
            }
            delete state;
            nativeState = nullptr;
        }
        else {
            while (!commandPools.empty()) {
                commandPools.pop_back();
            }
            while (!swapchains.empty()) {
                swapchains.pop_back();
            }
            while (!timelineSemaphores.empty()) {
                timelineSemaphores.pop_back();
            }
            while (!binarySemaphores.empty()) {
                binarySemaphores.pop_back();
            }
            while (!queues.empty()) {
                queues.pop_back();
            }
        }
    }

    QueueOwner Device::createQueue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags) {
        return aru::base::adoptOwner(new Queue(rawHandle, deviceState, queueFamilyIndex, indexInFamily, queueFlags));
    }

    handle::Device::Device(aru::graphics::Device& target) noexcept
        : baseDevice{target} {}

    uint32_t handle::Device::id() const noexcept {
        return baseDevice.id;
    }

    const AdapterInfo& handle::Device::adapterInfo() const noexcept {
        return baseDevice.adapterInfo;
    }

    ApiVersion handle::Device::activeApiVersion() const noexcept {
        return baseDevice.activeApiVersion;
    }

    aru::base::Flags<FeatureFlag> handle::Device::enabledFeatures() const noexcept {
        return baseDevice.enabledFeatures;
    }

    aru::base::Result<handle::Queue> handle::Device::graphicsQueue() const {
        if (baseDevice.graphicsQueueIndex == aru::base::invalidIndex || baseDevice.graphicsQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        return handle::Queue{*baseDevice.queues[baseDevice.graphicsQueueIndex]};
    }

    aru::base::Result<handle::Queue> handle::Device::presentQueue() const {
        if (baseDevice.presentQueueIndex == aru::base::invalidIndex || baseDevice.presentQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Present queue is not available on this device");
        }
        return handle::Queue{*baseDevice.queues[baseDevice.presentQueueIndex]};
    }

    aru::base::Result<handle::Queue> handle::Device::computeQueue() const {
        if (baseDevice.computeQueueIndex == aru::base::invalidIndex || baseDevice.computeQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Compute queue is not available on this device");
        }
        return handle::Queue{*baseDevice.queues[baseDevice.computeQueueIndex]};
    }

    aru::base::Result<handle::Queue> handle::Device::transferQueue() const {
        if (baseDevice.transferQueueIndex == aru::base::invalidIndex || baseDevice.transferQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Transfer queue is not available on this device");
        }
        return handle::Queue{*baseDevice.queues[baseDevice.transferQueueIndex]};
    }

    aru::base::Result<handle::BinarySemaphore> handle::Device::createBinarySemaphore() {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const uint32_t semaphoreId = baseDevice.nextSemaphoreId;
        auto           result      = aru::graphics::BinarySemaphore::create(semaphoreId, baseDevice.nativeState);
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        ++baseDevice.nextSemaphoreId;
        baseDevice.binarySemaphores.push_back(std::move(result.value()));
        return handle::BinarySemaphore{*baseDevice.binarySemaphores.back()};
    }

    bool handle::Device::destroyBinarySemaphore(uint32_t semaphoreId) noexcept {
        for (size_t i = 0u; i < baseDevice.binarySemaphores.size(); ++i) {
            if (baseDevice.binarySemaphores[i]->id == semaphoreId) {
                baseDevice.binarySemaphores.erase(baseDevice.binarySemaphores.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    aru::base::Result<handle::TimelineSemaphore> handle::Device::createTimelineSemaphore(uint64_t initialValue) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const uint32_t semaphoreId = baseDevice.nextSemaphoreId;
        auto           result      = aru::graphics::TimelineSemaphore::create(semaphoreId, baseDevice.nativeState, initialValue);
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        ++baseDevice.nextSemaphoreId;
        baseDevice.timelineSemaphores.push_back(std::move(result.value()));
        return handle::TimelineSemaphore{*baseDevice.timelineSemaphores.back()};
    }

    bool handle::Device::destroyTimelineSemaphore(uint32_t semaphoreId) noexcept {
        for (size_t i = 0u; i < baseDevice.timelineSemaphores.size(); ++i) {
            if (baseDevice.timelineSemaphores[i]->id == semaphoreId) {
                baseDevice.timelineSemaphores.erase(baseDevice.timelineSemaphores.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    aru::base::Result<void> handle::Device::waitIdle() const {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.deviceWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device dispatch table is not initialized");
        }

        const VkResult result = state->dispatch.deviceWaitIdle(state->device);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkDeviceWaitIdle failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<handle::Device> handle::Instance::createDevice(const DeviceDesc& desc, const Surface* presentSurface) {
        if (baseInstance.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics instance is not initialized");
        }

        auto* instanceState = static_cast<detail::InstanceNativeState*>(baseInstance.nativeState);
        if (instanceState->dispatch.createDevice == nullptr || instanceState->dispatch.getDeviceProcAddr == nullptr || instanceState->dispatch.getPhysicalDeviceFeatures2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Instance dispatch table is missing required device functions");
        }

        aru::graphics::Adapter* selectedAdapter = nullptr;
        for (AdapterOwner& candidate : baseInstance.adapters) {
            if (candidate->info.adapterIndex == desc.adapterIndex) {
                selectedAdapter = candidate.get();
                break;
            }
        }
        if (selectedAdapter == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Requested adapter index was not found");
        }
        if (!selectedAdapter->info.meetsMinimumRequirements()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter does not meet minimum Vulkan 1.3 requirements");
        }

        if (presentSurface != nullptr) {
            if (presentSurface->baseSurface.nativeHandle == 0u || presentSurface->baseSurface.ownerInstanceState != baseInstance.nativeState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Provided present surface does not belong to this instance or is invalid");
            }
        }

        auto physicalDevice = static_cast<VkPhysicalDevice>(selectedAdapter->nativeHandle);
        if (physicalDevice == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Adapter physical device handle is null");
        }

        const auto familySupportsPresent = [&](uint32_t familyIndex) noexcept -> bool {
            if (presentSurface == nullptr || familyIndex == aru::base::invalidIndex || instanceState->dispatch.getPhysicalDeviceSurfaceSupportKhr == nullptr) {
                return false;
            }
            VkBool32       supported = VK_FALSE;
            const VkResult res       = instanceState->dispatch.getPhysicalDeviceSurfaceSupportKhr(
                physicalDevice,
                familyIndex,
                detail::uint64ToSurface(presentSurface->baseSurface.nativeHandle),
                &supported
            );
            return (res == VK_SUCCESS) && (supported == VK_TRUE);
        };

        uint32_t graphicsFamily = selectedAdapter->info.graphicsQueueFamily;
        if (presentSurface != nullptr && !familySupportsPresent(graphicsFamily)) {
            for (const QueueFamilyInfo& family : selectedAdapter->queueFamilies) {
                if (family.queueCount > 0u && family.flags.has(QueueFlag::Graphics) && familySupportsPresent(family.familyIndex)) {
                    graphicsFamily = family.familyIndex;
                    break;
                }
            }
        }

        uint32_t presentFamily = aru::base::invalidIndex;
        if (presentSurface != nullptr) {
            if (familySupportsPresent(graphicsFamily)) {
                presentFamily = graphicsFamily;
            }
            else {
                for (const QueueFamilyInfo& family : selectedAdapter->queueFamilies) {
                    if (family.queueCount > 0u && familySupportsPresent(family.familyIndex)) {
                        presentFamily = family.familyIndex;
                        break;
                    }
                }
            }
            if (presentFamily == aru::base::invalidIndex) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter does not support presentation to the provided surface");
            }
        }

        uint32_t computeFamily = aru::base::invalidIndex;
        if (desc.requestDedicatedComputeQueue) {
            for (const QueueFamilyInfo& family : selectedAdapter->queueFamilies) {
                if (family.queueCount > 0u && family.flags.has(QueueFlag::Compute) && !family.flags.has(QueueFlag::Graphics)) {
                    computeFamily = family.familyIndex;
                    break;
                }
            }
        }
        if (computeFamily == aru::base::invalidIndex) {
            computeFamily = (selectedAdapter->info.computeQueueFamily != aru::base::invalidIndex) ? selectedAdapter->info.computeQueueFamily : graphicsFamily;
        }

        uint32_t transferFamily = aru::base::invalidIndex;
        if (desc.requestDedicatedTransferQueue) {
            for (const QueueFamilyInfo& family : selectedAdapter->queueFamilies) {
                if (family.queueCount > 0u && family.flags.has(QueueFlag::Transfer) && !family.flags.has(QueueFlag::Graphics) && !family.flags.has(QueueFlag::Compute)) {
                    transferFamily = family.familyIndex;
                    break;
                }
            }
            if (transferFamily == aru::base::invalidIndex) {
                for (const QueueFamilyInfo& family : selectedAdapter->queueFamilies) {
                    if (family.queueCount > 0u && family.flags.has(QueueFlag::Transfer) && !family.flags.has(QueueFlag::Graphics)) {
                        transferFamily = family.familyIndex;
                        break;
                    }
                }
            }
        }
        if (transferFamily == aru::base::invalidIndex) {
            transferFamily = (selectedAdapter->info.transferQueueFamily != aru::base::invalidIndex) ? selectedAdapter->info.transferQueueFamily : computeFamily;
        }

        std::vector<uint32_t> uniqueFamilies{};
        addUniqueFamily(uniqueFamilies, graphicsFamily);
        addUniqueFamily(uniqueFamilies, presentFamily);
        addUniqueFamily(uniqueFamilies, computeFamily);
        addUniqueFamily(uniqueFamilies, transferFamily);

        const float                          queuePriority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueCreateInfos{};
        queueCreateInfos.reserve(uniqueFamilies.size());
        for (const uint32_t familyIndex : uniqueFamilies) {
            VkDeviceQueueCreateInfo queueInfo{};
            queueInfo.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queueInfo.queueFamilyIndex = familyIndex;
            queueInfo.queueCount       = 1u;
            queueInfo.pQueuePriorities = &queuePriority;
            queueCreateInfos.push_back(queueInfo);
        }

        VkPhysicalDeviceVulkan13Features supported13{};
        supported13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

        VkPhysicalDeviceVulkan12Features supported12{};
        supported12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        supported12.pNext = &supported13;

        VkPhysicalDeviceFeatures2 supported2{};
        supported2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supported2.pNext = &supported12;

        instanceState->dispatch.getPhysicalDeviceFeatures2(physicalDevice, &supported2);

        if (supported13.dynamicRendering != VK_TRUE || supported13.synchronization2 != VK_TRUE || supported12.timelineSemaphore != VK_TRUE || supported12.bufferDeviceAddress != VK_TRUE || supported12.descriptorIndexing != VK_TRUE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter is missing required Vulkan 1.2/1.3 features");
        }

        VkPhysicalDeviceVulkan13Features enabled13{};
        enabled13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        enabled13.dynamicRendering = VK_TRUE;
        enabled13.synchronization2 = VK_TRUE;

        VkPhysicalDeviceVulkan12Features enabled12{};
        enabled12.sType               = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        enabled12.pNext               = &enabled13;
        enabled12.timelineSemaphore   = VK_TRUE;
        enabled12.bufferDeviceAddress = VK_TRUE;
        enabled12.descriptorIndexing  = VK_TRUE;

        if (supported12.runtimeDescriptorArray == VK_TRUE) {
            enabled12.runtimeDescriptorArray = VK_TRUE;
        }
        if (supported12.descriptorBindingPartiallyBound == VK_TRUE) {
            enabled12.descriptorBindingPartiallyBound = VK_TRUE;
        }
        if (supported12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE) {
            enabled12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
        }
        if (supported12.shaderSampledImageArrayNonUniformIndexing == VK_TRUE) {
            enabled12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        }
        if (supported12.descriptorBindingVariableDescriptorCount == VK_TRUE) {
            enabled12.descriptorBindingVariableDescriptorCount = VK_TRUE;
        }

        VkPhysicalDeviceFeatures2 enabled2{};
        enabled2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        enabled2.pNext = &enabled12;

        const char* const enabledExtensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        VkDeviceCreateInfo createInfo{};
        createInfo.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.pNext                   = &enabled2;
        createInfo.queueCreateInfoCount    = static_cast<uint32_t>(queueCreateInfos.size());
        createInfo.pQueueCreateInfos       = queueCreateInfos.data();
        createInfo.enabledExtensionCount   = 1u;
        createInfo.ppEnabledExtensionNames = enabledExtensions;
        createInfo.pEnabledFeatures        = nullptr;

        VkDevice       vkDevice     = VK_NULL_HANDLE;
        const VkResult createResult = instanceState->dispatch.createDevice(physicalDevice, &createInfo, nullptr, &vkDevice);
        if (createResult != VK_SUCCESS || vkDevice == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDevice failed: "} + std::string{detail::vkResultName(createResult)},
                static_cast<int64_t>(createResult)
            );
        }

        const auto             getDeviceProc = instanceState->dispatch.getDeviceProcAddr;
        detail::DeviceDispatch dispatch{};
        dispatch.destroyDevice            = detail::loadDeviceProc<PFN_vkDestroyDevice>(getDeviceProc, vkDevice, "vkDestroyDevice");
        dispatch.getDeviceQueue           = detail::loadDeviceProc<PFN_vkGetDeviceQueue>(getDeviceProc, vkDevice, "vkGetDeviceQueue");
        dispatch.deviceWaitIdle           = detail::loadDeviceProc<PFN_vkDeviceWaitIdle>(getDeviceProc, vkDevice, "vkDeviceWaitIdle");
        dispatch.queueWaitIdle            = detail::loadDeviceProc<PFN_vkQueueWaitIdle>(getDeviceProc, vkDevice, "vkQueueWaitIdle");
        dispatch.createSwapchainKhr       = detail::loadDeviceProc<PFN_vkCreateSwapchainKHR>(getDeviceProc, vkDevice, "vkCreateSwapchainKHR");
        dispatch.destroySwapchainKhr      = detail::loadDeviceProc<PFN_vkDestroySwapchainKHR>(getDeviceProc, vkDevice, "vkDestroySwapchainKHR");
        dispatch.getSwapchainImagesKhr    = detail::loadDeviceProc<PFN_vkGetSwapchainImagesKHR>(getDeviceProc, vkDevice, "vkGetSwapchainImagesKHR");
        dispatch.acquireNextImageKhr      = detail::loadDeviceProc<PFN_vkAcquireNextImageKHR>(getDeviceProc, vkDevice, "vkAcquireNextImageKHR");
        dispatch.queuePresentKhr          = detail::loadDeviceProc<PFN_vkQueuePresentKHR>(getDeviceProc, vkDevice, "vkQueuePresentKHR");
        dispatch.createImageView          = detail::loadDeviceProc<PFN_vkCreateImageView>(getDeviceProc, vkDevice, "vkCreateImageView");
        dispatch.destroyImageView         = detail::loadDeviceProc<PFN_vkDestroyImageView>(getDeviceProc, vkDevice, "vkDestroyImageView");
        dispatch.createSemaphore          = detail::loadDeviceProc<PFN_vkCreateSemaphore>(getDeviceProc, vkDevice, "vkCreateSemaphore");
        dispatch.destroySemaphore         = detail::loadDeviceProc<PFN_vkDestroySemaphore>(getDeviceProc, vkDevice, "vkDestroySemaphore");
        dispatch.waitSemaphores           = detail::loadDeviceProc<PFN_vkWaitSemaphores>(getDeviceProc, vkDevice, "vkWaitSemaphores");
        dispatch.signalSemaphore          = detail::loadDeviceProc<PFN_vkSignalSemaphore>(getDeviceProc, vkDevice, "vkSignalSemaphore");
        dispatch.getSemaphoreCounterValue = detail::loadDeviceProc<PFN_vkGetSemaphoreCounterValue>(getDeviceProc, vkDevice, "vkGetSemaphoreCounterValue");
        dispatch.createCommandPool        = detail::loadDeviceProc<PFN_vkCreateCommandPool>(getDeviceProc, vkDevice, "vkCreateCommandPool");
        dispatch.destroyCommandPool       = detail::loadDeviceProc<PFN_vkDestroyCommandPool>(getDeviceProc, vkDevice, "vkDestroyCommandPool");
        dispatch.resetCommandPool         = detail::loadDeviceProc<PFN_vkResetCommandPool>(getDeviceProc, vkDevice, "vkResetCommandPool");
        dispatch.allocateCommandBuffers   = detail::loadDeviceProc<PFN_vkAllocateCommandBuffers>(getDeviceProc, vkDevice, "vkAllocateCommandBuffers");
        dispatch.resetCommandBuffer       = detail::loadDeviceProc<PFN_vkResetCommandBuffer>(getDeviceProc, vkDevice, "vkResetCommandBuffer");
        dispatch.beginCommandBuffer       = detail::loadDeviceProc<PFN_vkBeginCommandBuffer>(getDeviceProc, vkDevice, "vkBeginCommandBuffer");
        dispatch.endCommandBuffer         = detail::loadDeviceProc<PFN_vkEndCommandBuffer>(getDeviceProc, vkDevice, "vkEndCommandBuffer");
        dispatch.cmdPipelineBarrier2      = detail::loadDeviceProc<PFN_vkCmdPipelineBarrier2>(getDeviceProc, vkDevice, "vkCmdPipelineBarrier2");
        dispatch.cmdBeginRendering        = detail::loadDeviceProc<PFN_vkCmdBeginRendering>(getDeviceProc, vkDevice, "vkCmdBeginRendering");
        dispatch.cmdEndRendering          = detail::loadDeviceProc<PFN_vkCmdEndRendering>(getDeviceProc, vkDevice, "vkCmdEndRendering");
        dispatch.queueSubmit2             = detail::loadDeviceProc<PFN_vkQueueSubmit2>(getDeviceProc, vkDevice, "vkQueueSubmit2");

        const bool dispatchComplete = (dispatch.destroyDevice != nullptr) && (dispatch.getDeviceQueue != nullptr) && (dispatch.deviceWaitIdle != nullptr) && (dispatch.queueWaitIdle != nullptr) && (dispatch.createSwapchainKhr != nullptr) && (dispatch.destroySwapchainKhr != nullptr) && (dispatch.getSwapchainImagesKhr != nullptr) && (dispatch.acquireNextImageKhr != nullptr) && (dispatch.queuePresentKhr != nullptr) && (dispatch.createImageView != nullptr) && (dispatch.destroyImageView != nullptr) && (dispatch.createSemaphore != nullptr) && (dispatch.destroySemaphore != nullptr) && (dispatch.waitSemaphores != nullptr) && (dispatch.signalSemaphore != nullptr) && (dispatch.getSemaphoreCounterValue != nullptr) && (dispatch.createCommandPool != nullptr) && (dispatch.destroyCommandPool != nullptr) && (dispatch.resetCommandPool != nullptr) && (dispatch.allocateCommandBuffers != nullptr) && (dispatch.resetCommandBuffer != nullptr) && (dispatch.beginCommandBuffer != nullptr) && (dispatch.endCommandBuffer != nullptr) && (dispatch.cmdPipelineBarrier2 != nullptr) && (dispatch.cmdBeginRendering != nullptr) && (dispatch.cmdEndRendering != nullptr) && (dispatch.queueSubmit2 != nullptr);

        if (!dispatchComplete) {
            if (dispatch.destroyDevice != nullptr) {
                dispatch.destroyDevice(vkDevice, nullptr);
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required Vulkan device dispatch functions");
        }

        const bool useApi14 = desc.enableApi14IfSupported && selectedAdapter->info.apiVersion.isAtLeast(1u, 4u) && baseInstance.negotiatedApiVersion.isAtLeast(1u, 4u);
        ApiVersion activeVersion{};
        if (useApi14) {
            activeVersion = ApiVersion{.major = 1u, .minor = 4u, .patch = selectedAdapter->info.apiVersion.patch};
        }
        else if (selectedAdapter->info.apiVersion.minor == 3u) {
            activeVersion = selectedAdapter->info.apiVersion;
        }
        else {
            activeVersion = ApiVersion{.major = 1u, .minor = 3u, .patch = 0u};
        }

        aru::base::Flags<FeatureFlag> enabledFeatures{};
        enabledFeatures.set(FeatureFlag::DynamicRendering)
            .set(FeatureFlag::Synchronization2)
            .set(FeatureFlag::TimelineSemaphore)
            .set(FeatureFlag::BufferDeviceAddress)
            .set(FeatureFlag::DescriptorIndexing)
            .set(FeatureFlag::Swapchain);
        if (useApi14) {
            enabledFeatures.set(FeatureFlag::Api14);
        }

        auto* deviceState               = new detail::DeviceNativeState{};
        deviceState->device             = vkDevice;
        deviceState->physicalDevice     = physicalDevice;
        deviceState->ownerInstanceState = instanceState;
        deviceState->dispatch           = dispatch;

        const uint32_t deviceId    = baseInstance.nextDeviceId;
        DeviceOwner    deviceOwner = aru::base::adoptOwner(new aru::graphics::Device(
            deviceId,
            static_cast<void*>(deviceState),
            selectedAdapter->info,
            activeVersion,
            enabledFeatures
        ));

        const auto registerFamilyQueue = [&](uint32_t familyIndex) -> uint32_t {
            if (familyIndex == aru::base::invalidIndex) {
                return aru::base::invalidIndex;
            }
            for (size_t i = 0u; i < deviceOwner->queues.size(); ++i) {
                if (handle::Queue{*deviceOwner->queues[i]}.familyIndex() == familyIndex) {
                    return static_cast<uint32_t>(i);
                }
            }

            VkQueue vkQueue = VK_NULL_HANDLE;
            deviceState->dispatch.getDeviceQueue(vkDevice, familyIndex, 0u, &vkQueue);
            if (vkQueue == VK_NULL_HANDLE) {
                return aru::base::invalidIndex;
            }

            aru::base::Flags<QueueFlag> flags = findFamilyFlags(selectedAdapter->queueFamilies, familyIndex);
            if (familyIndex == presentFamily) {
                flags.set(QueueFlag::Present);
            }

            deviceOwner->queues.push_back(aru::graphics::Device::createQueue(
                static_cast<void*>(vkQueue),
                static_cast<void*>(deviceState),
                familyIndex,
                0u,
                flags
            ));
            return static_cast<uint32_t>(deviceOwner->queues.size() - 1u);
        };

        deviceOwner->graphicsQueueIndex = registerFamilyQueue(graphicsFamily);
        deviceOwner->presentQueueIndex  = registerFamilyQueue(presentFamily);
        deviceOwner->computeQueueIndex  = registerFamilyQueue(computeFamily);
        deviceOwner->transferQueueIndex = registerFamilyQueue(transferFamily);

        ++baseInstance.nextDeviceId;
        baseInstance.devices.push_back(std::move(deviceOwner));

        return handle::Device{*baseInstance.devices.back()};
    }

    bool handle::Instance::destroyDevice(uint32_t deviceId) noexcept {
        for (size_t i = 0u; i < baseInstance.devices.size(); ++i) {
            if (baseInstance.devices[i]->id == deviceId) {
                baseInstance.devices.erase(baseInstance.devices.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    size_t handle::Instance::deviceCount() const noexcept {
        return baseInstance.devices.size();
    }
}
