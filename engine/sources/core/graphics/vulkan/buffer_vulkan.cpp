module;
#include "vma_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Flags;
import :base.Pool;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Buffer;
import :graphics.Queue;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::None)) == 0u);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::TransferSrc)) == VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::TransferDst)) == VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::Uniform)) == VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::Storage)) == VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::Index)) == VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::Vertex)) == VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::Indirect)) == VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
        static_assert(detail::toVkBufferUsageFlags(static_cast<uint32_t>(BufferUsageFlag::DeviceAddress)) == VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::Host)) == VK_PIPELINE_STAGE_2_HOST_BIT);

        inline constexpr uint32_t validBufferUsageMask = 0x000000FFu;

        [[nodiscard]] constexpr bool isRangeWithin(uint64_t totalSize, uint64_t offset, uint64_t length) noexcept {
            return (offset <= totalSize) && (length <= (totalSize - offset));
        }

        [[nodiscard]] aru::base::ErrorCode mapAllocationErrorCode(VkResult result) noexcept {
            if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
                return aru::base::ErrorCode::OutOfMemory;
            }
            return aru::base::ErrorCode::GraphicsFailure;
        }

        [[nodiscard]] bool mapMemoryUsage(MemoryUsage usage, VmaAllocationCreateInfo& outInfo, bool& outHostVisible) noexcept {
            outInfo = VmaAllocationCreateInfo{};
            switch (usage) {
                case MemoryUsage::GpuOnly:
                    outInfo.usage  = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
                    outInfo.flags  = 0u;
                    outHostVisible = false;
                    return true;
                case MemoryUsage::CpuToGpu:
                    outInfo.usage  = VMA_MEMORY_USAGE_AUTO;
                    outInfo.flags  = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
                    outHostVisible = true;
                    return true;
                case MemoryUsage::GpuToCpu:
                    outInfo.usage  = VMA_MEMORY_USAGE_AUTO;
                    outInfo.flags  = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
                    outHostVisible = true;
                    return true;
                default:
                    outHostVisible = false;
                    return false;
            }
        }

        struct StagingUploadGuard {
            VmaAllocator                  allocator{};
            VkDevice                      device{VK_NULL_HANDLE};
            const detail::DeviceDispatch* dispatch{};
            VkBuffer                      stagingBuffer{VK_NULL_HANDLE};
            VmaAllocation                 stagingAllocation{};
            VkCommandPool                 commandPool{VK_NULL_HANDLE};
            VkSemaphore                   timelineSemaphore{VK_NULL_HANDLE};
            bool                          needsDeviceIdleOnAbort{false};

            StagingUploadGuard(VmaAllocator alloc, VkDevice dev, const detail::DeviceDispatch* disp) noexcept
                : allocator{alloc},
                  device{dev},
                  dispatch{disp} {}

            ~StagingUploadGuard() noexcept {
                if (needsDeviceIdleOnAbort && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->deviceWaitIdle != nullptr) {
                    static_cast<void>(dispatch->deviceWaitIdle(device));
                }
                if (timelineSemaphore != VK_NULL_HANDLE && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->destroySemaphore != nullptr) {
                    dispatch->destroySemaphore(device, timelineSemaphore, nullptr);
                    timelineSemaphore = VK_NULL_HANDLE;
                }
                if (commandPool != VK_NULL_HANDLE && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->destroyCommandPool != nullptr) {
                    dispatch->destroyCommandPool(device, commandPool, nullptr);
                    commandPool = VK_NULL_HANDLE;
                }
                if (stagingBuffer != VK_NULL_HANDLE && allocator != nullptr) {
                    vmaDestroyBuffer(allocator, stagingBuffer, stagingAllocation);
                    stagingBuffer     = VK_NULL_HANDLE;
                    stagingAllocation = nullptr;
                }
            }

            StagingUploadGuard(const StagingUploadGuard&)            = delete;
            StagingUploadGuard& operator=(const StagingUploadGuard&) = delete;
            StagingUploadGuard(StagingUploadGuard&&)                 = delete;
            StagingUploadGuard& operator=(StagingUploadGuard&&)      = delete;
        };
    }

    aru::base::Result<BufferHandle> handle::Device::createBuffer(const BufferDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        if (desc.size == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer size must be greater than zero");
        }
        if (desc.usage.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer usage flags must not be empty");
        }
        if ((desc.usage.bits() & ~validBufferUsageMask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer usage contains unsupported flag bits");
        }
        if (desc.memoryUsage == MemoryUsage::GpuOnly && desc.persistentlyMapped) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GpuOnly buffers cannot be persistently mapped");
        }

        const bool requestDeviceAddress = desc.usage.has(BufferUsageFlag::DeviceAddress);
        if (requestDeviceAddress && state->dispatch.getBufferDeviceAddress == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkGetBufferDeviceAddress is not resolved on device dispatch table");
        }

        VmaAllocationCreateInfo allocCreateInfo{};
        bool                    hostVisible = false;
        if (!mapMemoryUsage(desc.memoryUsage, allocCreateInfo, hostVisible)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported buffer memory usage");
        }

        VkBufferCreateInfo bufferCreateInfo{};
        bufferCreateInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferCreateInfo.size        = static_cast<VkDeviceSize>(desc.size);
        bufferCreateInfo.usage       = detail::toVkBufferUsageFlags(desc.usage.bits());
        bufferCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VkBuffer          vkBuffer       = VK_NULL_HANDLE;
        VmaAllocation     allocation     = nullptr;
        VmaAllocationInfo allocationInfo{};

        const VkResult createResult = vmaCreateBuffer(allocator, &bufferCreateInfo, &allocCreateInfo, &vkBuffer, &allocation, &allocationInfo);
        if (createResult != VK_SUCCESS || vkBuffer == VK_NULL_HANDLE || allocation == nullptr) {
            return aru::base::makeUnexpected(
                mapAllocationErrorCode(createResult),
                std::string{"vmaCreateBuffer failed: "} + std::string{detail::vkResultName(createResult)},
                static_cast<int64_t>(createResult)
            );
        }

        if (hostVisible && allocationInfo.pMappedData == nullptr) {
            vmaDestroyBuffer(allocator, vkBuffer, allocation);
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "VMA failed to return a mapped pointer for host-visible buffer");
        }

        uint64_t deviceAddress = 0u;
        if (requestDeviceAddress) {
            VkBufferDeviceAddressInfo addressInfo{};
            addressInfo.sType  = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
            addressInfo.buffer = vkBuffer;
            deviceAddress      = static_cast<uint64_t>(state->dispatch.getBufferDeviceAddress(state->device, &addressInfo));
            if (deviceAddress == 0u) {
                vmaDestroyBuffer(allocator, vkBuffer, allocation);
                return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "vkGetBufferDeviceAddress returned 0 for DeviceAddress buffer");
            }
        }

        const BufferRecord record{
            .nativeBuffer     = detail::handleToUint64(vkBuffer),
            .nativeAllocation = static_cast<void*>(allocation),
            .mappedPointer    = hostVisible ? allocationInfo.pMappedData : nullptr,
            .info             = BufferInfo{
                .size          = desc.size,
                .usage         = desc.usage,
                .memoryUsage   = desc.memoryUsage,
                .deviceAddress = deviceAddress,
                .hostVisible   = hostVisible
            }
        };

        return baseDevice.bufferPool.emplace(record);
    }

    bool handle::Device::isBufferAlive(BufferHandle buffer) const noexcept {
        return baseDevice.bufferPool.isAlive(buffer);
    }

    aru::base::Result<BufferInfo> handle::Device::bufferInfo(BufferHandle buffer) const {
        const BufferRecord* record = baseDevice.bufferPool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        return record->info;
    }

    aru::base::Result<void> handle::Device::writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const BufferRecord* record = baseDevice.bufferPool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!record->info.hostVisible || record->mappedPointer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Buffer is not host-visible and cannot be written directly");
        }
        if (!isRangeWithin(record->info.size, offset, static_cast<uint64_t>(data.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "writeBuffer range exceeds buffer bounds");
        }
        if (data.empty()) {
            return {};
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        std::memcpy(static_cast<std::byte*>(record->mappedPointer) + offset, data.data(), data.size());

        const VkResult flushResult = vmaFlushAllocation(
            allocator,
            static_cast<VmaAllocation>(record->nativeAllocation),
            static_cast<VkDeviceSize>(offset),
            static_cast<VkDeviceSize>(data.size())
        );
        if (flushResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation failed: "} + std::string{detail::vkResultName(flushResult)},
                static_cast<int64_t>(flushResult)
            );
        }

        return {};
    }

    aru::base::Result<void> handle::Device::readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> outData) const {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const BufferRecord* record = baseDevice.bufferPool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!record->info.hostVisible || record->mappedPointer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Buffer is not host-visible and cannot be read directly");
        }
        if (!isRangeWithin(record->info.size, offset, static_cast<uint64_t>(outData.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "readBuffer range exceeds buffer bounds");
        }
        if (outData.empty()) {
            return {};
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const VkResult invalidateResult = vmaInvalidateAllocation(
            allocator,
            static_cast<VmaAllocation>(record->nativeAllocation),
            static_cast<VkDeviceSize>(offset),
            static_cast<VkDeviceSize>(outData.size())
        );
        if (invalidateResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaInvalidateAllocation failed: "} + std::string{detail::vkResultName(invalidateResult)},
                static_cast<int64_t>(invalidateResult)
            );
        }

        std::memcpy(outData.data(), static_cast<const std::byte*>(record->mappedPointer) + offset, outData.size());
        return {};
    }

    bool handle::Device::destroyBuffer(BufferHandle buffer) noexcept {
        BufferRecord* record = baseDevice.bufferPool.get(buffer);
        if (record == nullptr) {
            return false;
        }

        if (baseDevice.nativeState != nullptr) {
            auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
            if (allocator != nullptr && record->nativeBuffer != 0u) {
                vmaDestroyBuffer(
                    allocator,
                    detail::uint64ToHandle<VkBuffer>(record->nativeBuffer),
                    static_cast<VmaAllocation>(record->nativeAllocation)
                );
                record->nativeBuffer     = 0u;
                record->nativeAllocation = nullptr;
                record->mappedPointer    = nullptr;
            }
        }

        return baseDevice.bufferPool.destroy(buffer);
    }

    aru::base::Result<void> handle::Device::deferDestroyBuffer(BufferHandle buffer, const handle::TimelineSemaphore& timeline, uint64_t retireValue) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const BufferRecord* record = baseDevice.bufferPool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.baseSemaphore.ownerDeviceState != baseDevice.nativeState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        baseDevice.deferredBufferDestructions.push_back(PendingBufferDestroy{
            .nativeBuffer     = record->nativeBuffer,
            .nativeAllocation = record->nativeAllocation,
            .timelineId       = timeline.id(),
            .retireValue      = retireValue
        });

        static_cast<void>(baseDevice.bufferPool.destroy(buffer));
        return {};
    }

    size_t handle::Device::collectDeferredDestructions() noexcept {
        if (baseDevice.nativeState == nullptr || baseDevice.deferredBufferDestructions.empty()) {
            return 0u;
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return 0u;
        }

        size_t destroyedCount = 0u;
        size_t writeIndex     = 0u;
        for (size_t readIndex = 0u; readIndex < baseDevice.deferredBufferDestructions.size(); ++readIndex) {
            const PendingBufferDestroy& pending   = baseDevice.deferredBufferDestructions[readIndex];
            VkSemaphore                 semaphore = VK_NULL_HANDLE;
            for (const TimelineSemaphoreOwner& owner : baseDevice.timelineSemaphores) {
                if (owner->id == pending.timelineId) {
                    semaphore = detail::uint64ToHandle<VkSemaphore>(owner->nativeHandle);
                    break;
                }
            }

            bool retired = false;
            if (semaphore == VK_NULL_HANDLE) {
                retired = true;
            }
            else if (state->dispatch.getSemaphoreCounterValue != nullptr) {
                uint64_t       currentValue = 0u;
                const VkResult queryResult  = state->dispatch.getSemaphoreCounterValue(state->device, semaphore, &currentValue);
                if (queryResult == VK_SUCCESS && currentValue >= pending.retireValue) {
                    retired = true;
                }
            }

            if (retired) {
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
        return destroyedCount;
    }

    aru::base::Result<void> handle::Device::uploadBufferData(BufferHandle dstBuffer, uint64_t dstOffset, std::span<const std::byte> data) const {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const BufferRecord* dstRecord = baseDevice.bufferPool.get(dstBuffer);
        if (dstRecord == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination buffer handle is invalid or expired");
        }
        if (!dstRecord->info.usage.has(BufferUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination buffer must be created with BufferUsageFlag::TransferDst");
        }
        if (!isRangeWithin(dstRecord->info.size, dstOffset, static_cast<uint64_t>(data.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "uploadBufferData range exceeds destination buffer bounds");
        }
        if (data.empty()) {
            return {};
        }

        const detail::DeviceDispatch& dispatch = state->dispatch;
        if (dispatch.createCommandPool == nullptr || dispatch.destroyCommandPool == nullptr || dispatch.allocateCommandBuffers == nullptr || dispatch.beginCommandBuffer == nullptr || dispatch.endCommandBuffer == nullptr || dispatch.cmdCopyBuffer == nullptr || dispatch.createSemaphore == nullptr || dispatch.destroySemaphore == nullptr || dispatch.waitSemaphores == nullptr || dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required device dispatch functions for staging upload are missing");
        }

        if (baseDevice.graphicsQueueIndex == aru::base::invalidIndex || baseDevice.graphicsQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        const aru::graphics::Queue& gfxQueue = *baseDevice.queues[baseDevice.graphicsQueueIndex];
        if (gfxQueue.nativeHandle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics queue handle is null");
        }

        StagingUploadGuard guard{allocator, state->device, &dispatch};

        VkBufferCreateInfo stagingBufferInfo{};
        stagingBufferInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        stagingBufferInfo.size        = static_cast<VkDeviceSize>(data.size());
        stagingBufferInfo.usage       = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VmaAllocationCreateInfo stagingAllocInfo{};
        stagingAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
        stagingAllocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo mappedInfo{};
        const VkResult    stagingResult = vmaCreateBuffer(allocator, &stagingBufferInfo, &stagingAllocInfo, &guard.stagingBuffer, &guard.stagingAllocation, &mappedInfo);
        if (stagingResult != VK_SUCCESS || guard.stagingBuffer == VK_NULL_HANDLE || guard.stagingAllocation == nullptr || mappedInfo.pMappedData == nullptr) {
            return aru::base::makeUnexpected(
                mapAllocationErrorCode(stagingResult),
                std::string{"Failed to allocate staging buffer: "} + std::string{detail::vkResultName(stagingResult)},
                static_cast<int64_t>(stagingResult)
            );
        }

        std::memcpy(mappedInfo.pMappedData, data.data(), data.size());

        const VkResult flushResult = vmaFlushAllocation(allocator, guard.stagingAllocation, 0u, static_cast<VkDeviceSize>(data.size()));
        if (flushResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation (staging) failed: "} + std::string{detail::vkResultName(flushResult)},
                static_cast<int64_t>(flushResult)
            );
        }

        VkCommandPoolCreateInfo poolCreateInfo{};
        poolCreateInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolCreateInfo.flags            = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        poolCreateInfo.queueFamilyIndex = gfxQueue.familyIndex;

        const VkResult poolResult = dispatch.createCommandPool(state->device, &poolCreateInfo, nullptr, &guard.commandPool);
        if (poolResult != VK_SUCCESS || guard.commandPool == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateCommandPool (staging) failed: "} + std::string{detail::vkResultName(poolResult)},
                static_cast<int64_t>(poolResult)
            );
        }

        VkCommandBufferAllocateInfo cmdAllocInfo{};
        cmdAllocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cmdAllocInfo.commandPool        = guard.commandPool;
        cmdAllocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmdAllocInfo.commandBufferCount = 1u;

        VkCommandBuffer cmdBuffer   = VK_NULL_HANDLE;
        const VkResult  allocResult = dispatch.allocateCommandBuffers(state->device, &cmdAllocInfo, &cmdBuffer);
        if (allocResult != VK_SUCCESS || cmdBuffer == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateCommandBuffers (staging) failed: "} + std::string{detail::vkResultName(allocResult)},
                static_cast<int64_t>(allocResult)
            );
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        const VkResult beginResult = dispatch.beginCommandBuffer(cmdBuffer, &beginInfo);
        if (beginResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkBeginCommandBuffer (staging) failed: "} + std::string{detail::vkResultName(beginResult)},
                static_cast<int64_t>(beginResult)
            );
        }

        const VkBufferCopy copyRegion{
            .srcOffset = 0u,
            .dstOffset = static_cast<VkDeviceSize>(dstOffset),
            .size      = static_cast<VkDeviceSize>(data.size())
        };
        dispatch.cmdCopyBuffer(cmdBuffer, guard.stagingBuffer, detail::uint64ToHandle<VkBuffer>(dstRecord->nativeBuffer), 1u, &copyRegion);

        const VkResult endResult = dispatch.endCommandBuffer(cmdBuffer);
        if (endResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer (staging) failed: "} + std::string{detail::vkResultName(endResult)},
                static_cast<int64_t>(endResult)
            );
        }

        VkSemaphoreTypeCreateInfo semTypeInfo{};
        semTypeInfo.sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        semTypeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        semTypeInfo.initialValue  = 0u;

        VkSemaphoreCreateInfo semCreateInfo{};
        semCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        semCreateInfo.pNext = &semTypeInfo;

        const VkResult semResult = dispatch.createSemaphore(state->device, &semCreateInfo, nullptr, &guard.timelineSemaphore);
        if (semResult != VK_SUCCESS || guard.timelineSemaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (staging timeline) failed: "} + std::string{detail::vkResultName(semResult)},
                static_cast<int64_t>(semResult)
            );
        }

        VkCommandBufferSubmitInfo cmdSubmitInfo{};
        cmdSubmitInfo.sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmdSubmitInfo.commandBuffer = cmdBuffer;

        VkSemaphoreSubmitInfo signalInfo{};
        signalInfo.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signalInfo.semaphore = guard.timelineSemaphore;
        signalInfo.value     = 1u;
        signalInfo.stageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.commandBufferInfoCount   = 1u;
        submitInfo.pCommandBufferInfos      = &cmdSubmitInfo;
        submitInfo.signalSemaphoreInfoCount = 1u;
        submitInfo.pSignalSemaphoreInfos    = &signalInfo;

        const VkResult submitResult = dispatch.queueSubmit2(static_cast<VkQueue>(gfxQueue.nativeHandle), 1u, &submitInfo, VK_NULL_HANDLE);
        if (submitResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueSubmit2 (staging) failed: "} + std::string{detail::vkResultName(submitResult)},
                static_cast<int64_t>(submitResult)
            );
        }

        guard.needsDeviceIdleOnAbort = true;

        const uint64_t      waitValue = 1u;
        VkSemaphoreWaitInfo waitInfo{};
        waitInfo.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        waitInfo.semaphoreCount = 1u;
        waitInfo.pSemaphores    = &guard.timelineSemaphore;
        waitInfo.pValues        = &waitValue;

        const VkResult waitResult = dispatch.waitSemaphores(state->device, &waitInfo, infiniteTimeout);
        if (waitResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkWaitSemaphores (staging) failed: "} + std::string{detail::vkResultName(waitResult)},
                static_cast<int64_t>(waitResult)
            );
        }

        guard.needsDeviceIdleOnAbort = false;
        return {};
    }

    size_t handle::Device::bufferCount() const noexcept {
        return baseDevice.bufferPool.size();
    }

    size_t handle::Device::pendingDestructionCount() const noexcept {
        return baseDevice.deferredBufferDestructions.size();
    }

    MemoryStats handle::Device::memoryStats() const noexcept {
        MemoryStats stats{};
        if (baseDevice.nativeState == nullptr) {
            return stats;
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return stats;
        }

        VmaTotalStatistics totalStats{};
        vmaCalculateStatistics(allocator, &totalStats);

        stats.allocationCount = static_cast<uint64_t>(totalStats.total.statistics.allocationCount);
        stats.allocatedBytes  = static_cast<uint64_t>(totalStats.total.statistics.allocationBytes);
        stats.blockCount      = static_cast<uint64_t>(totalStats.total.statistics.blockCount);
        stats.blockBytes      = static_cast<uint64_t>(totalStats.total.statistics.blockBytes);
        return stats;
    }
}
