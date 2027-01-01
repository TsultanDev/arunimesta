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

        inline constexpr auto valid_buffer_usage_mask = uint32_t{0x000000FFu};

        [[nodiscard]] constexpr bool isRangeWithin(uint64_t total_size, uint64_t offset, uint64_t length) noexcept {
            return (offset <= total_size) && (length <= (total_size - offset));
        }

        [[nodiscard]] aru::base::ErrorCode mapAllocationErrorCode(VkResult result) noexcept {
            if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
                return aru::base::ErrorCode::OutOfMemory;
            }
            return aru::base::ErrorCode::GraphicsFailure;
        }

        [[nodiscard]] bool mapMemoryUsage(MemoryUsage usage, VmaAllocationCreateInfo& out_info, bool& out_host_visible) noexcept {
            out_info = VmaAllocationCreateInfo{};
            switch (usage) {
                case MemoryUsage::GpuOnly:
                    out_info.usage   = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
                    out_info.flags   = 0u;
                    out_host_visible = false;
                    return true;
                case MemoryUsage::CpuToGpu:
                    out_info.usage   = VMA_MEMORY_USAGE_AUTO;
                    out_info.flags   = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
                    out_host_visible = true;
                    return true;
                case MemoryUsage::GpuToCpu:
                    out_info.usage   = VMA_MEMORY_USAGE_AUTO;
                    out_info.flags   = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
                    out_host_visible = true;
                    return true;
                default:
                    out_host_visible = false;
                    return false;
            }
        }

        struct StagingUploadGuard {
            VmaAllocator                  allocator{};
            VkDevice                      device{VK_NULL_HANDLE};
            const detail::DeviceDispatch* dispatch{};
            VkBuffer                      staging_buffer{VK_NULL_HANDLE};
            VmaAllocation                 staging_allocation{};
            VkCommandPool                 command_pool{VK_NULL_HANDLE};
            VkSemaphore                   timeline_semaphore{VK_NULL_HANDLE};
            bool                          needs_device_idle_on_abort{false};

            StagingUploadGuard(VmaAllocator alloc, VkDevice dev, const detail::DeviceDispatch* disp) noexcept
                : allocator{alloc},
                  device{dev},
                  dispatch{disp} {}

            ~StagingUploadGuard() noexcept {
                if (needs_device_idle_on_abort && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->deviceWaitIdle != nullptr) {
                    static_cast<void>(dispatch->deviceWaitIdle(device));
                }
                if (timeline_semaphore != VK_NULL_HANDLE && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->destroySemaphore != nullptr) {
                    dispatch->destroySemaphore(device, timeline_semaphore, nullptr);
                    timeline_semaphore = VK_NULL_HANDLE;
                }
                if (command_pool != VK_NULL_HANDLE && device != VK_NULL_HANDLE && dispatch != nullptr && dispatch->destroyCommandPool != nullptr) {
                    dispatch->destroyCommandPool(device, command_pool, nullptr);
                    command_pool = VK_NULL_HANDLE;
                }
                if (staging_buffer != VK_NULL_HANDLE && allocator != nullptr) {
                    vmaDestroyBuffer(allocator, staging_buffer, staging_allocation);
                    staging_buffer     = VK_NULL_HANDLE;
                    staging_allocation = nullptr;
                }
            }

            StagingUploadGuard(const StagingUploadGuard&)            = delete("RAII guard is pinned");
            StagingUploadGuard& operator=(const StagingUploadGuard&) = delete("RAII guard is pinned");
            StagingUploadGuard(StagingUploadGuard&&)                 = delete("RAII guard is pinned");
            StagingUploadGuard& operator=(StagingUploadGuard&&)      = delete("RAII guard is pinned");
        };
    }

    aru::base::Result<BufferHandle> Device::createBuffer(const BufferDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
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
        if ((desc.usage.bits() & ~valid_buffer_usage_mask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer usage contains unsupported flag bits");
        }
        if (desc.memory_usage == MemoryUsage::GpuOnly && desc.persistently_mapped) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "GpuOnly buffers cannot be persistently mapped");
        }

        const auto request_device_address = desc.usage.has(BufferUsageFlag::DeviceAddress);
        if (request_device_address && state->dispatch.getBufferDeviceAddress == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkGetBufferDeviceAddress is not resolved on device dispatch table");
        }

        auto alloc_create_info = VmaAllocationCreateInfo{};
        auto host_visible      = bool{false};
        if (!mapMemoryUsage(desc.memory_usage, alloc_create_info, host_visible)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported buffer memory usage");
        }

        auto buffer_create_info        = VkBufferCreateInfo{};
        buffer_create_info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_create_info.size        = static_cast<VkDeviceSize>(desc.size);
        buffer_create_info.usage       = detail::toVkBufferUsageFlags(desc.usage.bits());
        buffer_create_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        auto vk_buffer       = VkBuffer{VK_NULL_HANDLE};
        auto allocation      = VmaAllocation{nullptr};
        auto allocation_info = VmaAllocationInfo{};

        const auto create_result = vmaCreateBuffer(allocator, &buffer_create_info, &alloc_create_info, &vk_buffer, &allocation, &allocation_info);
        if (create_result != VK_SUCCESS || vk_buffer == VK_NULL_HANDLE || allocation == nullptr) {
            return aru::base::makeUnexpected(
                mapAllocationErrorCode(create_result),
                std::string{"vmaCreateBuffer failed: "} + std::string{detail::vkResultName(create_result)},
                static_cast<int64_t>(create_result)
            );
        }

        if (host_visible && allocation_info.pMappedData == nullptr) {
            vmaDestroyBuffer(allocator, vk_buffer, allocation);
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "VMA failed to return a mapped pointer for host-visible buffer");
        }

        auto device_address = uint64_t{0u};
        if (request_device_address) {
            auto address_info   = VkBufferDeviceAddressInfo{};
            address_info.sType  = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
            address_info.buffer = vk_buffer;
            device_address      = static_cast<uint64_t>(state->dispatch.getBufferDeviceAddress(state->device, &address_info));
            if (device_address == 0u) {
                vmaDestroyBuffer(allocator, vk_buffer, allocation);
                return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "vkGetBufferDeviceAddress returned 0 for DeviceAddress buffer");
            }
        }

        const auto record = BufferRecord{
            .native_buffer     = detail::handleToUint64(vk_buffer),
            .native_allocation = static_cast<void*>(allocation),
            .mapped_pointer    = host_visible ? allocation_info.pMappedData : nullptr,
            .info              = BufferInfo{
                .size           = desc.size,
                .usage          = desc.usage,
                .memory_usage   = desc.memory_usage,
                .device_address = device_address,
                .host_visible   = host_visible
            }
        };

        return buffer_pool.emplace(record);
    }

    bool Device::isBufferAlive(BufferHandle buffer) const noexcept {
        return buffer_pool.isAlive(buffer);
    }

    aru::base::Result<BufferInfo> Device::bufferInfo(BufferHandle buffer) const {
        const auto* record = buffer_pool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        return record->info;
    }

    aru::base::Result<void> Device::writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto* record = buffer_pool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!record->info.host_visible || record->mapped_pointer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Buffer is not host-visible and cannot be written directly");
        }
        if (!isRangeWithin(record->info.size, offset, static_cast<uint64_t>(data.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "writeBuffer range exceeds buffer bounds");
        }
        if (data.empty()) {
            return {};
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        std::memcpy(static_cast<std::byte*>(record->mapped_pointer) + offset, data.data(), data.size());

        const auto flush_result = vmaFlushAllocation(
            allocator,
            static_cast<VmaAllocation>(record->native_allocation),
            static_cast<VkDeviceSize>(offset),
            static_cast<VkDeviceSize>(data.size())
        );
        if (flush_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation failed: "} + std::string{detail::vkResultName(flush_result)},
                static_cast<int64_t>(flush_result)
            );
        }

        return {};
    }

    aru::base::Result<void> Device::readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> out_data) const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto* record = buffer_pool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!record->info.host_visible || record->mapped_pointer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Buffer is not host-visible and cannot be read directly");
        }
        if (!isRangeWithin(record->info.size, offset, static_cast<uint64_t>(out_data.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "readBuffer range exceeds buffer bounds");
        }
        if (out_data.empty()) {
            return {};
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const auto invalidate_result = vmaInvalidateAllocation(
            allocator,
            static_cast<VmaAllocation>(record->native_allocation),
            static_cast<VkDeviceSize>(offset),
            static_cast<VkDeviceSize>(out_data.size())
        );
        if (invalidate_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaInvalidateAllocation failed: "} + std::string{detail::vkResultName(invalidate_result)},
                static_cast<int64_t>(invalidate_result)
            );
        }

        std::memcpy(out_data.data(), static_cast<const std::byte*>(record->mapped_pointer) + offset, out_data.size());
        return {};
    }

    bool Device::destroyBuffer(BufferHandle buffer) noexcept {
        auto* record = buffer_pool.get(buffer);
        if (record == nullptr) {
            return false;
        }

        if (native_state != nullptr) {
            auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
            if (allocator != nullptr && record->native_buffer != 0u) {
                vmaDestroyBuffer(
                    allocator,
                    detail::uint64ToHandle<VkBuffer>(record->native_buffer),
                    static_cast<VmaAllocation>(record->native_allocation)
                );
                record->native_buffer     = 0u;
                record->native_allocation = nullptr;
                record->mapped_pointer    = nullptr;
            }
        }

        return buffer_pool.destroy(buffer);
    }

    aru::base::Result<void> Device::deferDestroyBuffer(BufferHandle buffer, const TimelineSemaphore& timeline, uint64_t retire_value) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto* record = buffer_pool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.owner_device_state != native_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        deferred_buffer_destructions.push_back(PendingBufferDestroy{
            .native_buffer     = record->native_buffer,
            .native_allocation = record->native_allocation,
            .timeline_id       = timeline.id(),
            .retire_value      = retire_value
        });

        static_cast<void>(buffer_pool.destroy(buffer));
        return {};
    }

    aru::base::Result<void> Device::uploadBufferData(BufferHandle dst_buffer, uint64_t dst_offset, std::span<const std::byte> data) const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const auto* dst_record = buffer_pool.get(dst_buffer);
        if (dst_record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination buffer handle is invalid or expired");
        }
        if (!dst_record->info.usage.has(BufferUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination buffer must be created with BufferUsageFlag::TransferDst");
        }
        if (!isRangeWithin(dst_record->info.size, dst_offset, static_cast<uint64_t>(data.size()))) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "uploadBufferData range exceeds destination buffer bounds");
        }
        if (data.empty()) {
            return {};
        }

        const auto& dispatch = state->dispatch;
        if (dispatch.createCommandPool == nullptr || dispatch.destroyCommandPool == nullptr || dispatch.allocateCommandBuffers == nullptr || dispatch.beginCommandBuffer == nullptr || dispatch.endCommandBuffer == nullptr || dispatch.cmdCopyBuffer == nullptr || dispatch.createSemaphore == nullptr || dispatch.destroySemaphore == nullptr || dispatch.waitSemaphores == nullptr || dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required device dispatch functions for staging upload are missing");
        }

        if (graphics_queue_index == aru::base::invalid_index || graphics_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        const auto& gfx_queue = *queues[graphics_queue_index];
        if (gfx_queue.native_handle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics queue handle is null");
        }

        auto guard = StagingUploadGuard{allocator, state->device, &dispatch};

        auto staging_buffer_info        = VkBufferCreateInfo{};
        staging_buffer_info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        staging_buffer_info.size        = static_cast<VkDeviceSize>(data.size());
        staging_buffer_info.usage       = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        staging_buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        auto staging_alloc_info  = VmaAllocationCreateInfo{};
        staging_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
        staging_alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

        auto       mapped_info    = VmaAllocationInfo{};
        const auto staging_result = vmaCreateBuffer(allocator, &staging_buffer_info, &staging_alloc_info, &guard.staging_buffer, &guard.staging_allocation, &mapped_info);
        if (staging_result != VK_SUCCESS || guard.staging_buffer == VK_NULL_HANDLE || guard.staging_allocation == nullptr || mapped_info.pMappedData == nullptr) {
            return aru::base::makeUnexpected(
                mapAllocationErrorCode(staging_result),
                std::string{"Failed to allocate staging buffer: "} + std::string{detail::vkResultName(staging_result)},
                static_cast<int64_t>(staging_result)
            );
        }

        std::memcpy(mapped_info.pMappedData, data.data(), data.size());

        const auto flush_result = vmaFlushAllocation(allocator, guard.staging_allocation, 0u, static_cast<VkDeviceSize>(data.size()));
        if (flush_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation (staging) failed: "} + std::string{detail::vkResultName(flush_result)},
                static_cast<int64_t>(flush_result)
            );
        }

        auto pool_create_info             = VkCommandPoolCreateInfo{};
        pool_create_info.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_create_info.flags            = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool_create_info.queueFamilyIndex = gfx_queue.family_index;

        const auto pool_result = dispatch.createCommandPool(state->device, &pool_create_info, nullptr, &guard.command_pool);
        if (pool_result != VK_SUCCESS || guard.command_pool == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateCommandPool (staging) failed: "} + std::string{detail::vkResultName(pool_result)},
                static_cast<int64_t>(pool_result)
            );
        }

        auto cmd_alloc_info               = VkCommandBufferAllocateInfo{};
        cmd_alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cmd_alloc_info.commandPool        = guard.command_pool;
        cmd_alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmd_alloc_info.commandBufferCount = 1u;

        auto       cmd_buffer   = VkCommandBuffer{VK_NULL_HANDLE};
        const auto alloc_result = dispatch.allocateCommandBuffers(state->device, &cmd_alloc_info, &cmd_buffer);
        if (alloc_result != VK_SUCCESS || cmd_buffer == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateCommandBuffers (staging) failed: "} + std::string{detail::vkResultName(alloc_result)},
                static_cast<int64_t>(alloc_result)
            );
        }

        auto begin_info  = VkCommandBufferBeginInfo{};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        const auto begin_result = dispatch.beginCommandBuffer(cmd_buffer, &begin_info);
        if (begin_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkBeginCommandBuffer (staging) failed: "} + std::string{detail::vkResultName(begin_result)},
                static_cast<int64_t>(begin_result)
            );
        }

        const auto copy_region = VkBufferCopy{
            .srcOffset = 0u,
            .dstOffset = static_cast<VkDeviceSize>(dst_offset),
            .size      = static_cast<VkDeviceSize>(data.size())
        };
        dispatch.cmdCopyBuffer(cmd_buffer, guard.staging_buffer, detail::uint64ToHandle<VkBuffer>(dst_record->native_buffer), 1u, &copy_region);

        const auto end_result = dispatch.endCommandBuffer(cmd_buffer);
        if (end_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer (staging) failed: "} + std::string{detail::vkResultName(end_result)},
                static_cast<int64_t>(end_result)
            );
        }

        auto sem_type_info          = VkSemaphoreTypeCreateInfo{};
        sem_type_info.sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        sem_type_info.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        sem_type_info.initialValue  = 0u;

        auto sem_create_info  = VkSemaphoreCreateInfo{};
        sem_create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        sem_create_info.pNext = &sem_type_info;

        const auto sem_result = dispatch.createSemaphore(state->device, &sem_create_info, nullptr, &guard.timeline_semaphore);
        if (sem_result != VK_SUCCESS || guard.timeline_semaphore == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSemaphore (staging timeline) failed: "} + std::string{detail::vkResultName(sem_result)},
                static_cast<int64_t>(sem_result)
            );
        }

        auto cmd_submit_info          = VkCommandBufferSubmitInfo{};
        cmd_submit_info.sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmd_submit_info.commandBuffer = cmd_buffer;

        auto signal_info      = VkSemaphoreSubmitInfo{};
        signal_info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signal_info.semaphore = guard.timeline_semaphore;
        signal_info.value     = 1u;
        signal_info.stageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;

        auto submit_info                     = VkSubmitInfo2{};
        submit_info.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit_info.commandBufferInfoCount   = 1u;
        submit_info.pCommandBufferInfos      = &cmd_submit_info;
        submit_info.signalSemaphoreInfoCount = 1u;
        submit_info.pSignalSemaphoreInfos    = &signal_info;

        const auto submit_result = dispatch.queueSubmit2(static_cast<VkQueue>(gfx_queue.native_handle), 1u, &submit_info, VK_NULL_HANDLE);
        if (submit_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueSubmit2 (staging) failed: "} + std::string{detail::vkResultName(submit_result)},
                static_cast<int64_t>(submit_result)
            );
        }

        guard.needs_device_idle_on_abort = true;

        const auto wait_value      = uint64_t{1u};
        auto       wait_info       = VkSemaphoreWaitInfo{};
        wait_info.sType            = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        wait_info.semaphoreCount   = 1u;
        wait_info.pSemaphores      = &guard.timeline_semaphore;
        wait_info.pValues          = &wait_value;

        const auto wait_result = dispatch.waitSemaphores(state->device, &wait_info, infinite_timeout);
        if (wait_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkWaitSemaphores (staging) failed: "} + std::string{detail::vkResultName(wait_result)},
                static_cast<int64_t>(wait_result)
            );
        }

        guard.needs_device_idle_on_abort = false;
        return {};
    }

    size_t Device::bufferCount() const noexcept {
        return buffer_pool.size();
    }

    MemoryStats Device::memoryStats() const noexcept {
        auto stats = MemoryStats{};
        if (native_state == nullptr) {
            return stats;
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (allocator == nullptr) {
            return stats;
        }

        auto total_stats = VmaTotalStatistics{};
        vmaCalculateStatistics(allocator, &total_stats);

        stats.allocation_count = static_cast<uint64_t>(total_stats.total.statistics.allocationCount);
        stats.allocated_bytes  = static_cast<uint64_t>(total_stats.total.statistics.allocationBytes);
        stats.block_count      = static_cast<uint64_t>(total_stats.total.statistics.blockCount);
        stats.block_bytes      = static_cast<uint64_t>(total_stats.total.statistics.blockBytes);
        return stats;
    }
}
