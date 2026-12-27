module;
#include "vma_internal.hpp"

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
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Shader;
import :graphics.Pipeline;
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
            auto* state     = static_cast<detail::DeviceNativeState*>(nativeState);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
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
            if (state->device != VK_NULL_HANDLE) {
                for (const PendingPipelineDestroy& pending : deferredPipelineDestructions) {
                    if (state->dispatch.destroyPipeline != nullptr && pending.nativePipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(pending.nativePipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && pending.nativeLayout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(pending.nativeLayout), nullptr);
                    }
                }
                deferredPipelineDestructions.clear();

                pipelinePool.forEachAlive([state](PipelineHandle, PipelineRecord& record) noexcept {
                    if (state->dispatch.destroyPipeline != nullptr && record.nativePipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(record.nativePipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && record.nativeLayout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(record.nativeLayout), nullptr);
                    }
                    record.nativePipeline = 0u;
                    record.nativeLayout   = 0u;
                });
                pipelinePool.clear();

                shaderPool.forEachAlive([state](ShaderHandle, ShaderRecord& record) noexcept {
                    if (state->dispatch.destroyShaderModule != nullptr && record.nativeModule != 0u) {
                        state->dispatch.destroyShaderModule(state->device, detail::uint64ToHandle<VkShaderModule>(record.nativeModule), nullptr);
                    }
                    record.nativeModule  = 0u;
                    record.codeSizeBytes = 0u;
                });
                shaderPool.clear();
            }
            else {
                deferredPipelineDestructions.clear();
                pipelinePool.clear();
                shaderPool.clear();
            }
            if (state->device != VK_NULL_HANDLE) {
                for (const PendingImageDestroy& pending : deferredImageDestructions) {
                    if (state->dispatch.destroyImageView != nullptr && pending.nativeView != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(pending.nativeView), nullptr);
                    }
                    if (allocator != nullptr && pending.nativeImage != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(pending.nativeImage),
                            static_cast<VmaAllocation>(pending.nativeAllocation)
                        );
                    }
                }
                deferredImageDestructions.clear();

                imagePool.forEachAlive([state, allocator](ImageHandle, ImageRecord& record) noexcept {
                    if (state->dispatch.destroyImageView != nullptr && record.nativeView != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(record.nativeView), nullptr);
                    }
                    if (allocator != nullptr && record.nativeImage != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(record.nativeImage),
                            static_cast<VmaAllocation>(record.nativeAllocation)
                        );
                    }
                    record.nativeImage      = 0u;
                    record.nativeView       = 0u;
                    record.nativeAllocation = nullptr;
                });
                imagePool.clear();

                samplerPool.forEachAlive([state](SamplerHandle, SamplerRecord& record) noexcept {
                    if (state->dispatch.destroySampler != nullptr && record.nativeSampler != 0u) {
                        state->dispatch.destroySampler(state->device, detail::uint64ToHandle<VkSampler>(record.nativeSampler), nullptr);
                    }
                    record.nativeSampler = 0u;
                });
                samplerPool.clear();

                if (state->dispatch.destroyDescriptorPool != nullptr && state->bindlessPool != VK_NULL_HANDLE) {
                    state->dispatch.destroyDescriptorPool(state->device, state->bindlessPool, nullptr);
                    state->bindlessPool = VK_NULL_HANDLE;
                    state->bindlessSet  = VK_NULL_HANDLE;
                }
                if (state->dispatch.destroyDescriptorSetLayout != nullptr && state->bindlessSetLayout != VK_NULL_HANDLE) {
                    state->dispatch.destroyDescriptorSetLayout(state->device, state->bindlessSetLayout, nullptr);
                    state->bindlessSetLayout = VK_NULL_HANDLE;
                }
            }
            else {
                deferredImageDestructions.clear();
                imagePool.clear();
                samplerPool.clear();
            }
            activeBindlessSlots.clear();
            freeBindlessSlots.clear();
            if (allocator != nullptr) {
                for (const PendingBufferDestroy& pending : deferredBufferDestructions) {
                    if (pending.nativeBuffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(pending.nativeBuffer),
                            static_cast<VmaAllocation>(pending.nativeAllocation)
                        );
                    }
                }
                deferredBufferDestructions.clear();

                bufferPool.forEachAlive([allocator](BufferHandle, BufferRecord& record) noexcept {
                    if (record.nativeBuffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(record.nativeBuffer),
                            static_cast<VmaAllocation>(record.nativeAllocation)
                        );
                        record.nativeBuffer     = 0u;
                        record.nativeAllocation = nullptr;
                        record.mappedPointer    = nullptr;
                    }
                });
                bufferPool.clear();

                vmaDestroyAllocator(allocator);
                state->allocatorHandle = nullptr;
            }
            else {
                deferredBufferDestructions.clear();
                bufferPool.clear();
            }
            while (!queues.empty()) {
                queues.pop_back();
            }
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyDevice != nullptr) {
                state->dispatch.destroyDevice(state->device, nullptr);
                state->device = VK_NULL_HANDLE;
            }
            state->ownerDevicePtr = nullptr;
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
            deferredPipelineDestructions.clear();
            pipelinePool.clear();
            shaderPool.clear();
            deferredImageDestructions.clear();
            imagePool.clear();
            samplerPool.clear();
            activeBindlessSlots.clear();
            freeBindlessSlots.clear();
            deferredBufferDestructions.clear();
            bufferPool.clear();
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

    size_t handle::Device::collectDeferredDestructions() noexcept {
        if (baseDevice.nativeState == nullptr) {
            return 0u;
        }
        if (baseDevice.deferredBufferDestructions.empty() && baseDevice.deferredImageDestructions.empty() && baseDevice.deferredPipelineDestructions.empty()) {
            return 0u;
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE) {
            return 0u;
        }

        const auto isRetired = [&](uint32_t timelineId, uint64_t retireValue) noexcept -> bool {
            VkSemaphore semaphore = VK_NULL_HANDLE;
            for (const TimelineSemaphoreOwner& owner : baseDevice.timelineSemaphores) {
                if (owner->id == timelineId) {
                    semaphore = detail::uint64ToHandle<VkSemaphore>(owner->nativeHandle);
                    break;
                }
            }
            if (semaphore == VK_NULL_HANDLE) {
                return true;
            }
            if (state->dispatch.getSemaphoreCounterValue != nullptr) {
                uint64_t       currentValue = 0u;
                const VkResult queryResult  = state->dispatch.getSemaphoreCounterValue(state->device, semaphore, &currentValue);
                return (queryResult == VK_SUCCESS) && (currentValue >= retireValue);
            }
            return false;
        };

        size_t destroyedCount = 0u;

        if (!baseDevice.deferredPipelineDestructions.empty()) {
            size_t writeIndex = 0u;
            for (size_t readIndex = 0u; readIndex < baseDevice.deferredPipelineDestructions.size(); ++readIndex) {
                const PendingPipelineDestroy& pending = baseDevice.deferredPipelineDestructions[readIndex];
                if (isRetired(pending.timelineId, pending.retireValue)) {
                    if (state->dispatch.destroyPipeline != nullptr && pending.nativePipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(pending.nativePipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && pending.nativeLayout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(pending.nativeLayout), nullptr);
                    }
                    ++destroyedCount;
                }
                else {
                    if (writeIndex != readIndex) {
                        baseDevice.deferredPipelineDestructions[writeIndex] = pending;
                    }
                    ++writeIndex;
                }
            }
            baseDevice.deferredPipelineDestructions.resize(writeIndex);
        }

        if (!baseDevice.deferredImageDestructions.empty()) {
            size_t writeIndex = 0u;
            for (size_t readIndex = 0u; readIndex < baseDevice.deferredImageDestructions.size(); ++readIndex) {
                const PendingImageDestroy& pending = baseDevice.deferredImageDestructions[readIndex];
                if (isRetired(pending.timelineId, pending.retireValue)) {
                    if (state->dispatch.destroyImageView != nullptr && pending.nativeView != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(pending.nativeView), nullptr);
                    }
                    if (allocator != nullptr && pending.nativeImage != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(pending.nativeImage),
                            static_cast<VmaAllocation>(pending.nativeAllocation)
                        );
                    }
                    ++destroyedCount;
                }
                else {
                    if (writeIndex != readIndex) {
                        baseDevice.deferredImageDestructions[writeIndex] = pending;
                    }
                    ++writeIndex;
                }
            }
            baseDevice.deferredImageDestructions.resize(writeIndex);
        }

        if (allocator != nullptr && !baseDevice.deferredBufferDestructions.empty()) {
            size_t writeIndex = 0u;
            for (size_t readIndex = 0u; readIndex < baseDevice.deferredBufferDestructions.size(); ++readIndex) {
                const PendingBufferDestroy& pending = baseDevice.deferredBufferDestructions[readIndex];
                if (isRetired(pending.timelineId, pending.retireValue)) {
                    if (pending.nativeBuffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(pending.nativeBuffer),
                            static_cast<VmaAllocation>(pending.nativeAllocation)
                        );
                    }
                    ++destroyedCount;
                }
                else {
                    if (writeIndex != readIndex) {
                        baseDevice.deferredBufferDestructions[writeIndex] = pending;
                    }
                    ++writeIndex;
                }
            }
            baseDevice.deferredBufferDestructions.resize(writeIndex);
        }

        return destroyedCount;
    }

    size_t handle::Device::pendingDestructionCount() const noexcept {
        return baseDevice.deferredBufferDestructions.size() + baseDevice.deferredImageDestructions.size() + baseDevice.deferredPipelineDestructions.size();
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
        if (instanceState->dispatch.createDevice == nullptr || instanceState->dispatch.getDeviceProcAddr == nullptr || instanceState->dispatch.getPhysicalDeviceProperties == nullptr || instanceState->dispatch.getPhysicalDeviceFeatures2 == nullptr || instanceState->dispatch.getPhysicalDeviceProperties2 == nullptr || instanceState->dispatch.getPhysicalDeviceMemoryProperties2 == nullptr) {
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

        VkPhysicalDeviceVulkan11Features supported11{};
        supported11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        supported11.pNext = &supported12;

        VkPhysicalDeviceFeatures2 supported2{};
        supported2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supported2.pNext = &supported11;

        instanceState->dispatch.getPhysicalDeviceFeatures2(physicalDevice, &supported2);

        if (supported13.dynamicRendering != VK_TRUE || supported13.synchronization2 != VK_TRUE || supported12.timelineSemaphore != VK_TRUE || supported12.bufferDeviceAddress != VK_TRUE || supported12.descriptorIndexing != VK_TRUE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter is missing required Vulkan 1.2/1.3 features");
        }

        VkPhysicalDeviceVulkan13Features enabled13{};
        enabled13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        enabled13.dynamicRendering = VK_TRUE;
        enabled13.synchronization2 = VK_TRUE;
        if (supported13.shaderDemoteToHelperInvocation == VK_TRUE) {
            enabled13.shaderDemoteToHelperInvocation = VK_TRUE;
        }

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

        VkPhysicalDeviceVulkan11Features enabled11{};
        enabled11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        enabled11.pNext = &enabled12;
        if (supported11.shaderDrawParameters == VK_TRUE) {
            enabled11.shaderDrawParameters = VK_TRUE;
        }

        VkPhysicalDeviceProperties physicalProperties{};
        instanceState->dispatch.getPhysicalDeviceProperties(physicalDevice, &physicalProperties);

        VkPhysicalDeviceFeatures2 enabled2{};
        enabled2.sType                     = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        enabled2.pNext                     = &enabled11;
        enabled2.features.fillModeNonSolid = supported2.features.fillModeNonSolid;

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
        dispatch.cmdBeginRendering               = detail::loadDeviceProc<PFN_vkCmdBeginRendering>(getDeviceProc, vkDevice, "vkCmdBeginRendering");
        dispatch.cmdEndRendering                 = detail::loadDeviceProc<PFN_vkCmdEndRendering>(getDeviceProc, vkDevice, "vkCmdEndRendering");
        dispatch.queueSubmit2                    = detail::loadDeviceProc<PFN_vkQueueSubmit2>(getDeviceProc, vkDevice, "vkQueueSubmit2");
        dispatch.allocateMemory                  = detail::loadDeviceProc<PFN_vkAllocateMemory>(getDeviceProc, vkDevice, "vkAllocateMemory");
        dispatch.freeMemory                      = detail::loadDeviceProc<PFN_vkFreeMemory>(getDeviceProc, vkDevice, "vkFreeMemory");
        dispatch.mapMemory                       = detail::loadDeviceProc<PFN_vkMapMemory>(getDeviceProc, vkDevice, "vkMapMemory");
        dispatch.unmapMemory                     = detail::loadDeviceProc<PFN_vkUnmapMemory>(getDeviceProc, vkDevice, "vkUnmapMemory");
        dispatch.flushMappedMemoryRanges         = detail::loadDeviceProc<PFN_vkFlushMappedMemoryRanges>(getDeviceProc, vkDevice, "vkFlushMappedMemoryRanges");
        dispatch.invalidateMappedMemoryRanges    = detail::loadDeviceProc<PFN_vkInvalidateMappedMemoryRanges>(getDeviceProc, vkDevice, "vkInvalidateMappedMemoryRanges");
        dispatch.bindBufferMemory                = detail::loadDeviceProc<PFN_vkBindBufferMemory>(getDeviceProc, vkDevice, "vkBindBufferMemory");
        dispatch.bindImageMemory                 = detail::loadDeviceProc<PFN_vkBindImageMemory>(getDeviceProc, vkDevice, "vkBindImageMemory");
        dispatch.bindBufferMemory2               = detail::loadDeviceProc<PFN_vkBindBufferMemory2>(getDeviceProc, vkDevice, "vkBindBufferMemory2");
        dispatch.bindImageMemory2                = detail::loadDeviceProc<PFN_vkBindImageMemory2>(getDeviceProc, vkDevice, "vkBindImageMemory2");
        dispatch.getBufferMemoryRequirements     = detail::loadDeviceProc<PFN_vkGetBufferMemoryRequirements>(getDeviceProc, vkDevice, "vkGetBufferMemoryRequirements");
        dispatch.getImageMemoryRequirements      = detail::loadDeviceProc<PFN_vkGetImageMemoryRequirements>(getDeviceProc, vkDevice, "vkGetImageMemoryRequirements");
        dispatch.getBufferMemoryRequirements2    = detail::loadDeviceProc<PFN_vkGetBufferMemoryRequirements2>(getDeviceProc, vkDevice, "vkGetBufferMemoryRequirements2");
        dispatch.getImageMemoryRequirements2     = detail::loadDeviceProc<PFN_vkGetImageMemoryRequirements2>(getDeviceProc, vkDevice, "vkGetImageMemoryRequirements2");
        dispatch.getDeviceBufferMemoryRequirements = detail::loadDeviceProc<PFN_vkGetDeviceBufferMemoryRequirements>(getDeviceProc, vkDevice, "vkGetDeviceBufferMemoryRequirements");
        dispatch.getDeviceImageMemoryRequirements  = detail::loadDeviceProc<PFN_vkGetDeviceImageMemoryRequirements>(getDeviceProc, vkDevice, "vkGetDeviceImageMemoryRequirements");
        dispatch.createBuffer                    = detail::loadDeviceProc<PFN_vkCreateBuffer>(getDeviceProc, vkDevice, "vkCreateBuffer");
        dispatch.destroyBuffer                   = detail::loadDeviceProc<PFN_vkDestroyBuffer>(getDeviceProc, vkDevice, "vkDestroyBuffer");
        dispatch.createImage                     = detail::loadDeviceProc<PFN_vkCreateImage>(getDeviceProc, vkDevice, "vkCreateImage");
        dispatch.destroyImage                    = detail::loadDeviceProc<PFN_vkDestroyImage>(getDeviceProc, vkDevice, "vkDestroyImage");
        dispatch.createSampler                   = detail::loadDeviceProc<PFN_vkCreateSampler>(getDeviceProc, vkDevice, "vkCreateSampler");
        dispatch.destroySampler                  = detail::loadDeviceProc<PFN_vkDestroySampler>(getDeviceProc, vkDevice, "vkDestroySampler");
        dispatch.cmdCopyBuffer                   = detail::loadDeviceProc<PFN_vkCmdCopyBuffer>(getDeviceProc, vkDevice, "vkCmdCopyBuffer");
        dispatch.cmdCopyBufferToImage            = detail::loadDeviceProc<PFN_vkCmdCopyBufferToImage>(getDeviceProc, vkDevice, "vkCmdCopyBufferToImage");
        dispatch.getBufferDeviceAddress          = detail::loadDeviceProc<PFN_vkGetBufferDeviceAddress>(getDeviceProc, vkDevice, "vkGetBufferDeviceAddress");
        dispatch.createDescriptorSetLayout       = detail::loadDeviceProc<PFN_vkCreateDescriptorSetLayout>(getDeviceProc, vkDevice, "vkCreateDescriptorSetLayout");
        dispatch.destroyDescriptorSetLayout      = detail::loadDeviceProc<PFN_vkDestroyDescriptorSetLayout>(getDeviceProc, vkDevice, "vkDestroyDescriptorSetLayout");
        dispatch.createDescriptorPool            = detail::loadDeviceProc<PFN_vkCreateDescriptorPool>(getDeviceProc, vkDevice, "vkCreateDescriptorPool");
        dispatch.destroyDescriptorPool           = detail::loadDeviceProc<PFN_vkDestroyDescriptorPool>(getDeviceProc, vkDevice, "vkDestroyDescriptorPool");
        dispatch.allocateDescriptorSets          = detail::loadDeviceProc<PFN_vkAllocateDescriptorSets>(getDeviceProc, vkDevice, "vkAllocateDescriptorSets");
        dispatch.updateDescriptorSets            = detail::loadDeviceProc<PFN_vkUpdateDescriptorSets>(getDeviceProc, vkDevice, "vkUpdateDescriptorSets");
        dispatch.cmdBindDescriptorSets           = detail::loadDeviceProc<PFN_vkCmdBindDescriptorSets>(getDeviceProc, vkDevice, "vkCmdBindDescriptorSets");
        dispatch.createShaderModule              = detail::loadDeviceProc<PFN_vkCreateShaderModule>(getDeviceProc, vkDevice, "vkCreateShaderModule");
        dispatch.destroyShaderModule             = detail::loadDeviceProc<PFN_vkDestroyShaderModule>(getDeviceProc, vkDevice, "vkDestroyShaderModule");
        dispatch.createPipelineLayout            = detail::loadDeviceProc<PFN_vkCreatePipelineLayout>(getDeviceProc, vkDevice, "vkCreatePipelineLayout");
        dispatch.destroyPipelineLayout           = detail::loadDeviceProc<PFN_vkDestroyPipelineLayout>(getDeviceProc, vkDevice, "vkDestroyPipelineLayout");
        dispatch.createGraphicsPipelines         = detail::loadDeviceProc<PFN_vkCreateGraphicsPipelines>(getDeviceProc, vkDevice, "vkCreateGraphicsPipelines");
        dispatch.destroyPipeline                 = detail::loadDeviceProc<PFN_vkDestroyPipeline>(getDeviceProc, vkDevice, "vkDestroyPipeline");
        dispatch.cmdSetViewport                  = detail::loadDeviceProc<PFN_vkCmdSetViewport>(getDeviceProc, vkDevice, "vkCmdSetViewport");
        dispatch.cmdSetScissor                   = detail::loadDeviceProc<PFN_vkCmdSetScissor>(getDeviceProc, vkDevice, "vkCmdSetScissor");
        dispatch.cmdBindPipeline                 = detail::loadDeviceProc<PFN_vkCmdBindPipeline>(getDeviceProc, vkDevice, "vkCmdBindPipeline");
        dispatch.cmdPushConstants                = detail::loadDeviceProc<PFN_vkCmdPushConstants>(getDeviceProc, vkDevice, "vkCmdPushConstants");
        dispatch.cmdBindIndexBuffer              = detail::loadDeviceProc<PFN_vkCmdBindIndexBuffer>(getDeviceProc, vkDevice, "vkCmdBindIndexBuffer");
        dispatch.cmdDraw                         = detail::loadDeviceProc<PFN_vkCmdDraw>(getDeviceProc, vkDevice, "vkCmdDraw");
        dispatch.cmdDrawIndexed                  = detail::loadDeviceProc<PFN_vkCmdDrawIndexed>(getDeviceProc, vkDevice, "vkCmdDrawIndexed");

        const bool dispatchComplete = (dispatch.destroyDevice != nullptr) && (dispatch.getDeviceQueue != nullptr) && (dispatch.deviceWaitIdle != nullptr) && (dispatch.queueWaitIdle != nullptr) && (dispatch.createSwapchainKhr != nullptr) && (dispatch.destroySwapchainKhr != nullptr) && (dispatch.getSwapchainImagesKhr != nullptr) && (dispatch.acquireNextImageKhr != nullptr) && (dispatch.queuePresentKhr != nullptr) && (dispatch.createImageView != nullptr) && (dispatch.destroyImageView != nullptr) && (dispatch.createSemaphore != nullptr) && (dispatch.destroySemaphore != nullptr) && (dispatch.waitSemaphores != nullptr) && (dispatch.signalSemaphore != nullptr) && (dispatch.getSemaphoreCounterValue != nullptr) && (dispatch.createCommandPool != nullptr) && (dispatch.destroyCommandPool != nullptr) && (dispatch.resetCommandPool != nullptr) && (dispatch.allocateCommandBuffers != nullptr) && (dispatch.resetCommandBuffer != nullptr) && (dispatch.beginCommandBuffer != nullptr) && (dispatch.endCommandBuffer != nullptr) && (dispatch.cmdPipelineBarrier2 != nullptr) && (dispatch.cmdBeginRendering != nullptr) && (dispatch.cmdEndRendering != nullptr) && (dispatch.queueSubmit2 != nullptr) && (dispatch.allocateMemory != nullptr) && (dispatch.freeMemory != nullptr) && (dispatch.mapMemory != nullptr) && (dispatch.unmapMemory != nullptr) && (dispatch.flushMappedMemoryRanges != nullptr) && (dispatch.invalidateMappedMemoryRanges != nullptr) && (dispatch.bindBufferMemory != nullptr) && (dispatch.bindImageMemory != nullptr) && (dispatch.bindBufferMemory2 != nullptr) && (dispatch.bindImageMemory2 != nullptr) && (dispatch.getBufferMemoryRequirements != nullptr) && (dispatch.getImageMemoryRequirements != nullptr) && (dispatch.getBufferMemoryRequirements2 != nullptr) && (dispatch.getImageMemoryRequirements2 != nullptr) && (dispatch.getDeviceBufferMemoryRequirements != nullptr) && (dispatch.getDeviceImageMemoryRequirements != nullptr) && (dispatch.createBuffer != nullptr) && (dispatch.destroyBuffer != nullptr) && (dispatch.createImage != nullptr) && (dispatch.destroyImage != nullptr) && (dispatch.createSampler != nullptr) && (dispatch.destroySampler != nullptr) && (dispatch.cmdCopyBuffer != nullptr) && (dispatch.cmdCopyBufferToImage != nullptr) && (dispatch.getBufferDeviceAddress != nullptr) && (dispatch.createDescriptorSetLayout != nullptr) && (dispatch.destroyDescriptorSetLayout != nullptr) && (dispatch.createDescriptorPool != nullptr) && (dispatch.destroyDescriptorPool != nullptr) && (dispatch.allocateDescriptorSets != nullptr) && (dispatch.updateDescriptorSets != nullptr) && (dispatch.cmdBindDescriptorSets != nullptr) && (dispatch.createShaderModule != nullptr) && (dispatch.destroyShaderModule != nullptr) && (dispatch.createPipelineLayout != nullptr) && (dispatch.destroyPipelineLayout != nullptr) && (dispatch.createGraphicsPipelines != nullptr) && (dispatch.destroyPipeline != nullptr) && (dispatch.cmdSetViewport != nullptr) && (dispatch.cmdSetScissor != nullptr) && (dispatch.cmdBindPipeline != nullptr) && (dispatch.cmdPushConstants != nullptr) && (dispatch.cmdBindIndexBuffer != nullptr) && (dispatch.cmdDraw != nullptr) && (dispatch.cmdDrawIndexed != nullptr);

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

        const uint32_t activeVulkanApiVersion = useApi14 ? detail::vulkanApiVersion14 : detail::vulkanApiVersion13;

        VmaVulkanFunctions vmaFunctions{};
        vmaFunctions.vkGetInstanceProcAddr                   = instanceState->dispatch.getInstanceProcAddr;
        vmaFunctions.vkGetDeviceProcAddr                     = instanceState->dispatch.getDeviceProcAddr;
        vmaFunctions.vkGetPhysicalDeviceProperties           = instanceState->dispatch.getPhysicalDeviceProperties;
        vmaFunctions.vkGetPhysicalDeviceMemoryProperties     = instanceState->dispatch.getPhysicalDeviceMemoryProperties;
        vmaFunctions.vkAllocateMemory                        = dispatch.allocateMemory;
        vmaFunctions.vkFreeMemory                            = dispatch.freeMemory;
        vmaFunctions.vkMapMemory                             = dispatch.mapMemory;
        vmaFunctions.vkUnmapMemory                           = dispatch.unmapMemory;
        vmaFunctions.vkFlushMappedMemoryRanges               = dispatch.flushMappedMemoryRanges;
        vmaFunctions.vkInvalidateMappedMemoryRanges          = dispatch.invalidateMappedMemoryRanges;
        vmaFunctions.vkBindBufferMemory                      = dispatch.bindBufferMemory;
        vmaFunctions.vkBindImageMemory                       = dispatch.bindImageMemory;
        vmaFunctions.vkGetBufferMemoryRequirements           = dispatch.getBufferMemoryRequirements;
        vmaFunctions.vkGetImageMemoryRequirements            = dispatch.getImageMemoryRequirements;
        vmaFunctions.vkCreateBuffer                          = dispatch.createBuffer;
        vmaFunctions.vkDestroyBuffer                         = dispatch.destroyBuffer;
        vmaFunctions.vkCreateImage                           = dispatch.createImage;
        vmaFunctions.vkDestroyImage                          = dispatch.destroyImage;
        vmaFunctions.vkCmdCopyBuffer                         = dispatch.cmdCopyBuffer;
        vmaFunctions.vkGetBufferMemoryRequirements2KHR       = dispatch.getBufferMemoryRequirements2;
        vmaFunctions.vkGetImageMemoryRequirements2KHR        = dispatch.getImageMemoryRequirements2;
        vmaFunctions.vkBindBufferMemory2KHR                  = dispatch.bindBufferMemory2;
        vmaFunctions.vkBindImageMemory2KHR                   = dispatch.bindImageMemory2;
        vmaFunctions.vkGetPhysicalDeviceMemoryProperties2KHR = instanceState->dispatch.getPhysicalDeviceMemoryProperties2;
        vmaFunctions.vkGetPhysicalDeviceProperties2KHR       = instanceState->dispatch.getPhysicalDeviceProperties2;
        vmaFunctions.vkGetDeviceBufferMemoryRequirements     = dispatch.getDeviceBufferMemoryRequirements;
        vmaFunctions.vkGetDeviceImageMemoryRequirements      = dispatch.getDeviceImageMemoryRequirements;

        VmaAllocatorCreateInfo allocatorCreateInfo{};
        allocatorCreateInfo.flags            = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
        allocatorCreateInfo.physicalDevice   = physicalDevice;
        allocatorCreateInfo.device           = vkDevice;
        allocatorCreateInfo.pVulkanFunctions = &vmaFunctions;
        allocatorCreateInfo.instance         = instanceState->instance;
        allocatorCreateInfo.vulkanApiVersion = activeVulkanApiVersion;

        VmaAllocator   vmaAllocator  = nullptr;
        const VkResult vmaResult     = vmaCreateAllocator(&allocatorCreateInfo, &vmaAllocator);
        if (vmaResult != VK_SUCCESS || vmaAllocator == nullptr) {
            dispatch.destroyDevice(vkDevice, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaCreateAllocator failed: "} + std::string{detail::vkResultName(vmaResult)},
                static_cast<int64_t>(vmaResult)
            );
        }

        const bool bindlessUpdateAfterBind = (supported12.descriptorBindingPartiallyBound == VK_TRUE) && (supported12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE);

        VkDescriptorSetLayoutBinding bindlessBinding{};
        bindlessBinding.binding         = 0u;
        bindlessBinding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindlessBinding.descriptorCount = maxBindlessTextures;
        bindlessBinding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

        const VkDescriptorBindingFlags bindlessBindingFlags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

        VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsInfo{};
        bindingFlagsInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
        bindingFlagsInfo.bindingCount  = 1u;
        bindingFlagsInfo.pBindingFlags = &bindlessBindingFlags;

        VkDescriptorSetLayoutCreateInfo setLayoutInfo{};
        setLayoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        setLayoutInfo.bindingCount = 1u;
        setLayoutInfo.pBindings    = &bindlessBinding;
        if (bindlessUpdateAfterBind) {
            setLayoutInfo.pNext = &bindingFlagsInfo;
            setLayoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        }

        VkDescriptorSetLayout bindlessSetLayout = VK_NULL_HANDLE;
        const VkResult        setLayoutResult   = dispatch.createDescriptorSetLayout(vkDevice, &setLayoutInfo, nullptr, &bindlessSetLayout);
        if (setLayoutResult != VK_SUCCESS || bindlessSetLayout == VK_NULL_HANDLE) {
            vmaDestroyAllocator(vmaAllocator);
            dispatch.destroyDevice(vkDevice, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDescriptorSetLayout (bindless) failed: "} + std::string{detail::vkResultName(setLayoutResult)},
                static_cast<int64_t>(setLayoutResult)
            );
        }

        VkDescriptorPoolSize bindlessPoolSize{};
        bindlessPoolSize.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindlessPoolSize.descriptorCount = maxBindlessTextures;

        VkDescriptorPoolCreateInfo bindlessPoolInfo{};
        bindlessPoolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        bindlessPoolInfo.flags         = bindlessUpdateAfterBind ? static_cast<VkDescriptorPoolCreateFlags>(VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT) : VkDescriptorPoolCreateFlags{0u};
        bindlessPoolInfo.maxSets       = 1u;
        bindlessPoolInfo.poolSizeCount = 1u;
        bindlessPoolInfo.pPoolSizes    = &bindlessPoolSize;

        VkDescriptorPool bindlessPool       = VK_NULL_HANDLE;
        const VkResult   bindlessPoolResult = dispatch.createDescriptorPool(vkDevice, &bindlessPoolInfo, nullptr, &bindlessPool);
        if (bindlessPoolResult != VK_SUCCESS || bindlessPool == VK_NULL_HANDLE) {
            dispatch.destroyDescriptorSetLayout(vkDevice, bindlessSetLayout, nullptr);
            vmaDestroyAllocator(vmaAllocator);
            dispatch.destroyDevice(vkDevice, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDescriptorPool (bindless) failed: "} + std::string{detail::vkResultName(bindlessPoolResult)},
                static_cast<int64_t>(bindlessPoolResult)
            );
        }

        VkDescriptorSetAllocateInfo bindlessAllocInfo{};
        bindlessAllocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        bindlessAllocInfo.descriptorPool     = bindlessPool;
        bindlessAllocInfo.descriptorSetCount = 1u;
        bindlessAllocInfo.pSetLayouts        = &bindlessSetLayout;

        VkDescriptorSet bindlessSet       = VK_NULL_HANDLE;
        const VkResult  bindlessSetResult = dispatch.allocateDescriptorSets(vkDevice, &bindlessAllocInfo, &bindlessSet);
        if (bindlessSetResult != VK_SUCCESS || bindlessSet == VK_NULL_HANDLE) {
            dispatch.destroyDescriptorPool(vkDevice, bindlessPool, nullptr);
            dispatch.destroyDescriptorSetLayout(vkDevice, bindlessSetLayout, nullptr);
            vmaDestroyAllocator(vmaAllocator);
            dispatch.destroyDevice(vkDevice, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateDescriptorSets (bindless) failed: "} + std::string{detail::vkResultName(bindlessSetResult)},
                static_cast<int64_t>(bindlessSetResult)
            );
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

        auto* deviceState                    = new detail::DeviceNativeState{};
        deviceState->device                  = vkDevice;
        deviceState->physicalDevice          = physicalDevice;
        deviceState->ownerInstanceState      = instanceState;
        deviceState->allocatorHandle         = static_cast<void*>(vmaAllocator);
        deviceState->activeVulkanApiVersion  = activeVulkanApiVersion;
        deviceState->maxPushConstantsSize    = physicalProperties.limits.maxPushConstantsSize;
        deviceState->fillModeNonSolid        = (enabled2.features.fillModeNonSolid == VK_TRUE);
        deviceState->bindlessSetLayout       = bindlessSetLayout;
        deviceState->bindlessPool            = bindlessPool;
        deviceState->bindlessSet             = bindlessSet;
        deviceState->bindlessUpdateAfterBind = bindlessUpdateAfterBind;
        deviceState->dispatch                = dispatch;

        const uint32_t deviceId    = baseInstance.nextDeviceId;
        DeviceOwner    deviceOwner = aru::base::adoptOwner(new aru::graphics::Device(
            deviceId,
            static_cast<void*>(deviceState),
            selectedAdapter->info,
            activeVersion,
            enabledFeatures
        ));
        deviceState->ownerDevicePtr = static_cast<void*>(deviceOwner.get());

        deviceOwner->activeBindlessSlots.assign(maxBindlessTextures, false);
        deviceOwner->freeBindlessSlots.reserve(maxBindlessTextures - 1u);
        for (uint32_t slot = maxBindlessTextures - 1u; slot >= 1u; --slot) {
            deviceOwner->freeBindlessSlots.push_back(slot);
        }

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
