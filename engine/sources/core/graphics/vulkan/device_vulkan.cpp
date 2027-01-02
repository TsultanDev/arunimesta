module;
#include "vma_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Handle;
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
import :graphics.Query;
import :graphics.Command;
import :graphics.Queue;
import :graphics.Device;
import :graphics.Instance;

namespace aru::graphics {
    namespace {
        void addUniqueFamily(std::vector<uint32_t>& families, uint32_t family_index) {
            if (family_index == aru::base::invalid_index) {
                return;
            }
            for (const auto existing : families) {
                if (existing == family_index) {
                    return;
                }
            }
            families.push_back(family_index);
        }

        [[nodiscard]] aru::base::Flags<QueueFlag> findFamilyFlags(const std::vector<QueueFamilyInfo>& families, uint32_t family_index) noexcept {
            for (const auto& info : families) {
                if (info.family_index == family_index) {
                    return info.flags;
                }
            }
            return {};
        }
    }

    void DeviceInternal::detachSwapchain(Device& device, Swapchain* swapchain) noexcept {
        std::erase(device.swapchains, swapchain);
    }

    void DeviceInternal::detachCommandPool(Device& device, CommandPool* pool) noexcept {
        std::erase(device.command_pools, pool);
    }

    void DeviceInternal::detachBinarySemaphore(Device& device, BinarySemaphore* semaphore) noexcept {
        std::erase(device.binary_semaphores, semaphore);
    }

    void DeviceInternal::detachTimelineSemaphore(Device& device, TimelineSemaphore* semaphore) noexcept {
        std::erase(device.timeline_semaphores, semaphore);
    }

    Device::Device(uint32_t id_value, void* state, Instance* instance_ptr, AdapterInfo info_value, ApiVersion api_version, aru::base::Flags<FeatureFlag> features) noexcept
        : device_id{id_value},
          native_state{state},
          owner_instance{instance_ptr},
          adapter_info{std::move(info_value)},
          active_api_version{api_version},
          enabled_features{features} {}

    void Device::teardownResources() noexcept {
        if (native_state != nullptr) {
            auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
            if (state->device != VK_NULL_HANDLE && state->dispatch.deviceWaitIdle != nullptr) {
                static_cast<void>(state->dispatch.deviceWaitIdle(state->device));
            }
            for (auto i = command_pools.size(); i > 0u; --i) {
                auto* pool = command_pools[i - 1u];
                if (pool != nullptr) {
                    pool->owner_device = nullptr;
                    pool->teardownResources();
                }
            }
            command_pools.clear();
            for (auto i = swapchains.size(); i > 0u; --i) {
                auto* swapchain = swapchains[i - 1u];
                if (swapchain != nullptr) {
                    swapchain->owner_device = nullptr;
                    swapchain->teardownResources();
                }
            }
            swapchains.clear();
            for (auto i = timeline_semaphores.size(); i > 0u; --i) {
                auto* sem = timeline_semaphores[i - 1u];
                if (sem != nullptr) {
                    sem->owner_device = nullptr;
                    sem->teardownResources();
                }
            }
            timeline_semaphores.clear();
            for (auto i = binary_semaphores.size(); i > 0u; --i) {
                auto* sem = binary_semaphores[i - 1u];
                if (sem != nullptr) {
                    sem->owner_device = nullptr;
                    sem->teardownResources();
                }
            }
            binary_semaphores.clear();

            if (state->device != VK_NULL_HANDLE) {
                for (const auto& pending : deferred_pipeline_destructions) {
                    if (state->dispatch.destroyPipeline != nullptr && pending.native_pipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(pending.native_pipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && pending.native_layout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(pending.native_layout), nullptr);
                    }
                }
                deferred_pipeline_destructions.clear();

                pipeline_pool.forEachAlive([state](PipelineHandle, PipelineRecord& record) noexcept {
                    if (state->dispatch.destroyPipeline != nullptr && record.native_pipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(record.native_pipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && record.native_layout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(record.native_layout), nullptr);
                    }
                    record.native_pipeline = 0u;
                    record.native_layout   = 0u;
                });
                pipeline_pool.clear();

                shader_pool.forEachAlive([state](ShaderHandle, ShaderRecord& record) noexcept {
                    if (state->dispatch.destroyShaderModule != nullptr && record.native_module != 0u) {
                        state->dispatch.destroyShaderModule(state->device, detail::uint64ToHandle<VkShaderModule>(record.native_module), nullptr);
                    }
                    record.native_module   = 0u;
                    record.code_size_bytes = 0u;
                });
                shader_pool.clear();

                query_pool_storage.forEachAlive([state](QueryPoolHandle, QueryPoolRecord& record) noexcept {
                    if (state->dispatch.destroyQueryPool != nullptr && record.native_pool != 0u) {
                        state->dispatch.destroyQueryPool(state->device, detail::uint64ToHandle<VkQueryPool>(record.native_pool), nullptr);
                    }
                    record.native_pool = 0u;
                });
                query_pool_storage.clear();

                if (state->dispatch.destroyPipelineCache != nullptr && state->pipelineCache != VK_NULL_HANDLE) {
                    state->dispatch.destroyPipelineCache(state->device, state->pipelineCache, nullptr);
                    state->pipelineCache = VK_NULL_HANDLE;
                }
            }
            else {
                deferred_pipeline_destructions.clear();
                pipeline_pool.clear();
                shader_pool.clear();
                query_pool_storage.clear();
            }

            if (state->device != VK_NULL_HANDLE) {
                for (const auto& pending : deferred_image_destructions) {
                    if (state->dispatch.destroyImageView != nullptr && pending.native_view != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(pending.native_view), nullptr);
                    }
                    if (allocator != nullptr && pending.native_image != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(pending.native_image),
                            static_cast<VmaAllocation>(pending.native_allocation)
                        );
                    }
                }
                deferred_image_destructions.clear();

                image_pool.forEachAlive([state, allocator](ImageHandle, ImageRecord& record) noexcept {
                    if (state->dispatch.destroyImageView != nullptr && record.native_view != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(record.native_view), nullptr);
                    }
                    if (allocator != nullptr && record.native_image != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(record.native_image),
                            static_cast<VmaAllocation>(record.native_allocation)
                        );
                    }
                    record.native_image      = 0u;
                    record.native_view       = 0u;
                    record.native_allocation = nullptr;
                });
                image_pool.clear();

                sampler_pool.forEachAlive([state](SamplerHandle, SamplerRecord& record) noexcept {
                    if (state->dispatch.destroySampler != nullptr && record.native_sampler != 0u) {
                        state->dispatch.destroySampler(state->device, detail::uint64ToHandle<VkSampler>(record.native_sampler), nullptr);
                    }
                    record.native_sampler = 0u;
                });
                sampler_pool.clear();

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
                deferred_image_destructions.clear();
                image_pool.clear();
                sampler_pool.clear();
            }
            active_bindless_slots.clear();
            free_bindless_slots.clear();

            if (allocator != nullptr) {
                for (const auto& pending : deferred_buffer_destructions) {
                    if (pending.native_buffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(pending.native_buffer),
                            static_cast<VmaAllocation>(pending.native_allocation)
                        );
                    }
                }
                deferred_buffer_destructions.clear();

                buffer_pool.forEachAlive([allocator](BufferHandle, BufferRecord& record) noexcept {
                    if (record.native_buffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(record.native_buffer),
                            static_cast<VmaAllocation>(record.native_allocation)
                        );
                        record.native_buffer     = 0u;
                        record.native_allocation = nullptr;
                        record.mapped_pointer    = nullptr;
                    }
                });
                buffer_pool.clear();

                vmaDestroyAllocator(allocator);
                state->allocatorHandle = nullptr;
            }
            else {
                deferred_buffer_destructions.clear();
                buffer_pool.clear();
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
            native_state = nullptr;
        }
        else {
            command_pools.clear();
            swapchains.clear();
            timeline_semaphores.clear();
            binary_semaphores.clear();
            deferred_pipeline_destructions.clear();
            pipeline_pool.clear();
            shader_pool.clear();
            query_pool_storage.clear();
            deferred_image_destructions.clear();
            image_pool.clear();
            sampler_pool.clear();
            active_bindless_slots.clear();
            free_bindless_slots.clear();
            deferred_buffer_destructions.clear();
            buffer_pool.clear();
            while (!queues.empty()) {
                queues.pop_back();
            }
        }
    }

    Device::~Device() noexcept {
        teardownResources();
        if (owner_instance != nullptr) {
            InstanceInternal::detachDevice(*owner_instance, this);
            owner_instance = nullptr;
        }
    }

    QueueHandle Device::createQueue(void* raw_handle, void* device_state, uint32_t queue_family_index, uint32_t index_in_family, aru::base::Flags<QueueFlag> flags_value) {
        return aru::base::adoptHandle(new Queue(raw_handle, device_state, queue_family_index, index_in_family, flags_value));
    }

    uint32_t Device::id() const noexcept {
        return device_id;
    }

    const AdapterInfo& Device::adapterInfo() const noexcept {
        return adapter_info;
    }

    ApiVersion Device::activeApiVersion() const noexcept {
        return active_api_version;
    }

    aru::base::Flags<FeatureFlag> Device::enabledFeatures() const noexcept {
        return enabled_features;
    }

    aru::base::Result<std::reference_wrapper<Queue>> Device::graphicsQueue() const {
        if (graphics_queue_index == aru::base::invalid_index || graphics_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        return std::ref(*queues[graphics_queue_index]);
    }

    aru::base::Result<std::reference_wrapper<Queue>> Device::presentQueue() const {
        if (present_queue_index == aru::base::invalid_index || present_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Present queue is not available on this device");
        }
        return std::ref(*queues[present_queue_index]);
    }

    aru::base::Result<std::reference_wrapper<Queue>> Device::computeQueue() const {
        if (compute_queue_index == aru::base::invalid_index || compute_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Compute queue is not available on this device");
        }
        return std::ref(*queues[compute_queue_index]);
    }

    aru::base::Result<std::reference_wrapper<Queue>> Device::transferQueue() const {
        if (transfer_queue_index == aru::base::invalid_index || transfer_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Transfer queue is not available on this device");
        }
        return std::ref(*queues[transfer_queue_index]);
    }

    aru::base::Result<BinarySemaphoreHandle> Device::createBinarySemaphore() {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto id_value = next_semaphore_id;
        auto       result   = BinarySemaphore::create(id_value, this, native_state);
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        ++next_semaphore_id;
        binary_semaphores.push_back(result.value().get());
        return result;
    }

    aru::base::Result<TimelineSemaphoreHandle> Device::createTimelineSemaphore(uint64_t initial_value) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto id_value = next_semaphore_id;
        auto       result   = TimelineSemaphore::create(id_value, this, native_state, initial_value);
        if (!result.has_value()) {
            return std::unexpected(result.error());
        }

        ++next_semaphore_id;
        timeline_semaphores.push_back(result.value().get());
        return result;
    }

    size_t Device::collectDeferredDestructions() noexcept {
        if (native_state == nullptr) {
            return 0u;
        }
        if (deferred_buffer_destructions.empty() && deferred_image_destructions.empty() && deferred_pipeline_destructions.empty()) {
            return 0u;
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE) {
            return 0u;
        }

        const auto is_retired = [&](uint32_t timeline_id, uint64_t retire_value) noexcept -> bool {
            auto semaphore = VkSemaphore{VK_NULL_HANDLE};
            for (const auto* sem : timeline_semaphores) {
                if (sem != nullptr && sem->semaphore_id == timeline_id) {
                    semaphore = detail::uint64ToHandle<VkSemaphore>(sem->native_handle);
                    break;
                }
            }
            if (semaphore == VK_NULL_HANDLE) {
                return true;
            }
            if (state->dispatch.getSemaphoreCounterValue != nullptr) {
                auto       current_value = uint64_t{0u};
                const auto query_result  = state->dispatch.getSemaphoreCounterValue(state->device, semaphore, &current_value);
                return (query_result == VK_SUCCESS) && (current_value >= retire_value);
            }
            return false;
        };

        auto destroyed_count = size_t{0u};

        if (!deferred_pipeline_destructions.empty()) {
            auto write_index = size_t{0u};
            for (auto read_index = size_t{0u}; read_index < deferred_pipeline_destructions.size(); ++read_index) {
                const auto& pending = deferred_pipeline_destructions[read_index];
                if (is_retired(pending.timeline_id, pending.retire_value)) {
                    if (state->dispatch.destroyPipeline != nullptr && pending.native_pipeline != 0u) {
                        state->dispatch.destroyPipeline(state->device, detail::uint64ToHandle<VkPipeline>(pending.native_pipeline), nullptr);
                    }
                    if (state->dispatch.destroyPipelineLayout != nullptr && pending.native_layout != 0u) {
                        state->dispatch.destroyPipelineLayout(state->device, detail::uint64ToHandle<VkPipelineLayout>(pending.native_layout), nullptr);
                    }
                    ++destroyed_count;
                }
                else {
                    if (write_index != read_index) {
                        deferred_pipeline_destructions[write_index] = pending;
                    }
                    ++write_index;
                }
            }
            deferred_pipeline_destructions.resize(write_index);
        }

        if (!deferred_image_destructions.empty()) {
            auto write_index = size_t{0u};
            for (auto read_index = size_t{0u}; read_index < deferred_image_destructions.size(); ++read_index) {
                const auto& pending = deferred_image_destructions[read_index];
                if (is_retired(pending.timeline_id, pending.retire_value)) {
                    if (state->dispatch.destroyImageView != nullptr && pending.native_view != 0u) {
                        state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(pending.native_view), nullptr);
                    }
                    if (allocator != nullptr && pending.native_image != 0u) {
                        vmaDestroyImage(
                            allocator,
                            detail::uint64ToHandle<VkImage>(pending.native_image),
                            static_cast<VmaAllocation>(pending.native_allocation)
                        );
                    }
                    ++destroyed_count;
                }
                else {
                    if (write_index != read_index) {
                        deferred_image_destructions[write_index] = pending;
                    }
                    ++write_index;
                }
            }
            deferred_image_destructions.resize(write_index);
        }

        if (allocator != nullptr && !deferred_buffer_destructions.empty()) {
            auto write_index = size_t{0u};
            for (auto read_index = size_t{0u}; read_index < deferred_buffer_destructions.size(); ++read_index) {
                const auto& pending = deferred_buffer_destructions[read_index];
                if (is_retired(pending.timeline_id, pending.retire_value)) {
                    if (pending.native_buffer != 0u) {
                        vmaDestroyBuffer(
                            allocator,
                            detail::uint64ToHandle<VkBuffer>(pending.native_buffer),
                            static_cast<VmaAllocation>(pending.native_allocation)
                        );
                    }
                    ++destroyed_count;
                }
                else {
                    if (write_index != read_index) {
                        deferred_buffer_destructions[write_index] = pending;
                    }
                    ++write_index;
                }
            }
            deferred_buffer_destructions.resize(write_index);
        }

        return destroyed_count;
    }

    size_t Device::pendingDestructionCount() const noexcept {
        return deferred_buffer_destructions.size() + deferred_image_destructions.size() + deferred_pipeline_destructions.size();
    }

    aru::base::Result<void> Device::waitIdle() const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.deviceWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device dispatch table is not initialized");
        }

        const auto result = state->dispatch.deviceWaitIdle(state->device);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkDeviceWaitIdle failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<DeviceHandle> Instance::createDevice(const DeviceDesc& desc, const Surface* present_surface) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics instance is not initialized");
        }

        auto* instance_state = static_cast<detail::InstanceNativeState*>(native_state);
        if (instance_state->dispatch.createDevice == nullptr || instance_state->dispatch.getDeviceProcAddr == nullptr || instance_state->dispatch.getPhysicalDeviceProperties == nullptr || instance_state->dispatch.getPhysicalDeviceFeatures2 == nullptr || instance_state->dispatch.getPhysicalDeviceProperties2 == nullptr || instance_state->dispatch.getPhysicalDeviceMemoryProperties2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Instance dispatch table is missing required device functions");
        }

        auto* selected_adapter = static_cast<Adapter*>(nullptr);
        for (auto& candidate : adapters) {
            if (candidate->adapter_info.adapter_index == desc.adapter_index) {
                selected_adapter = candidate.get();
                break;
            }
        }
        if (selected_adapter == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Requested adapter index was not found");
        }
        if (!selected_adapter->adapter_info.meetsMinimumRequirements()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter does not meet minimum Vulkan 1.3 requirements");
        }

        if (present_surface != nullptr) {
            if (present_surface->native_handle == 0u || present_surface->owner_instance_state != native_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Provided present surface does not belong to this instance or is invalid");
            }
        }

        auto physical_device = static_cast<VkPhysicalDevice>(selected_adapter->native_handle);
        if (physical_device == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Adapter physical device handle is null");
        }

        const auto family_supports_present = [&](uint32_t family_index) noexcept -> bool {
            if (present_surface == nullptr || family_index == aru::base::invalid_index || instance_state->dispatch.getPhysicalDeviceSurfaceSupportKhr == nullptr) {
                return false;
            }
            auto       supported = VkBool32{VK_FALSE};
            const auto res       = instance_state->dispatch.getPhysicalDeviceSurfaceSupportKhr(
                physical_device,
                family_index,
                detail::uint64ToSurface(present_surface->native_handle),
                &supported
            );
            return (res == VK_SUCCESS) && (supported == VK_TRUE);
        };

        auto graphics_family = selected_adapter->adapter_info.graphics_queue_family;
        if (present_surface != nullptr && !family_supports_present(graphics_family)) {
            for (const auto& family : selected_adapter->queue_families) {
                if (family.queue_count > 0u && family.flags.has(QueueFlag::Graphics) && family_supports_present(family.family_index)) {
                    graphics_family = family.family_index;
                    break;
                }
            }
        }

        auto present_family = uint32_t{aru::base::invalid_index};
        if (present_surface != nullptr) {
            if (family_supports_present(graphics_family)) {
                present_family = graphics_family;
            }
            else {
                for (const auto& family : selected_adapter->queue_families) {
                    if (family.queue_count > 0u && family_supports_present(family.family_index)) {
                        present_family = family.family_index;
                        break;
                    }
                }
            }
            if (present_family == aru::base::invalid_index) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter does not support presentation to the provided surface");
            }
        }

        auto compute_family = uint32_t{aru::base::invalid_index};
        if (desc.request_dedicated_compute_queue) {
            for (const auto& family : selected_adapter->queue_families) {
                if (family.queue_count > 0u && family.flags.has(QueueFlag::Compute) && !family.flags.has(QueueFlag::Graphics)) {
                    compute_family = family.family_index;
                    break;
                }
            }
        }
        if (compute_family == aru::base::invalid_index) {
            compute_family = (selected_adapter->adapter_info.compute_queue_family != aru::base::invalid_index) ? selected_adapter->adapter_info.compute_queue_family : graphics_family;
        }

        auto transfer_family = uint32_t{aru::base::invalid_index};
        if (desc.request_dedicated_transfer_queue) {
            for (const auto& family : selected_adapter->queue_families) {
                if (family.queue_count > 0u && family.flags.has(QueueFlag::Transfer) && !family.flags.has(QueueFlag::Graphics) && !family.flags.has(QueueFlag::Compute)) {
                    transfer_family = family.family_index;
                    break;
                }
            }
            if (transfer_family == aru::base::invalid_index) {
                for (const auto& family : selected_adapter->queue_families) {
                    if (family.queue_count > 0u && family.flags.has(QueueFlag::Transfer) && !family.flags.has(QueueFlag::Graphics)) {
                        transfer_family = family.family_index;
                        break;
                    }
                }
            }
        }
        if (transfer_family == aru::base::invalid_index) {
            transfer_family = (selected_adapter->adapter_info.transfer_queue_family != aru::base::invalid_index) ? selected_adapter->adapter_info.transfer_queue_family : compute_family;
        }

        auto unique_families = std::vector<uint32_t>{};
        addUniqueFamily(unique_families, graphics_family);
        addUniqueFamily(unique_families, present_family);
        addUniqueFamily(unique_families, compute_family);
        addUniqueFamily(unique_families, transfer_family);

        const auto queue_priority     = float{1.0f};
        auto       queue_create_infos = std::vector<VkDeviceQueueCreateInfo>{};
        queue_create_infos.reserve(unique_families.size());
        for (const auto family_index : unique_families) {
            auto queue_info             = VkDeviceQueueCreateInfo{};
            queue_info.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queue_info.queueFamilyIndex = family_index;
            queue_info.queueCount       = 1u;
            queue_info.pQueuePriorities = &queue_priority;
            queue_create_infos.push_back(queue_info);
        }

        auto supported13  = VkPhysicalDeviceVulkan13Features{};
        supported13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

        auto supported12  = VkPhysicalDeviceVulkan12Features{};
        supported12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        supported12.pNext = &supported13;

        auto supported11  = VkPhysicalDeviceVulkan11Features{};
        supported11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        supported11.pNext = &supported12;

        auto supported2  = VkPhysicalDeviceFeatures2{};
        supported2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supported2.pNext = &supported11;

        instance_state->dispatch.getPhysicalDeviceFeatures2(physical_device, &supported2);

        if (supported13.dynamicRendering != VK_TRUE || supported13.synchronization2 != VK_TRUE || supported12.timelineSemaphore != VK_TRUE || supported12.bufferDeviceAddress != VK_TRUE || supported12.descriptorIndexing != VK_TRUE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Selected adapter is missing required Vulkan 1.2/1.3 features");
        }

        auto enabled13             = VkPhysicalDeviceVulkan13Features{};
        enabled13.sType            = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        enabled13.dynamicRendering = VK_TRUE;
        enabled13.synchronization2 = VK_TRUE;
        if (supported13.shaderDemoteToHelperInvocation == VK_TRUE) {
            enabled13.shaderDemoteToHelperInvocation = VK_TRUE;
        }

        auto enabled12                = VkPhysicalDeviceVulkan12Features{};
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

        auto enabled11  = VkPhysicalDeviceVulkan11Features{};
        enabled11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        enabled11.pNext = &enabled12;
        if (supported11.shaderDrawParameters == VK_TRUE) {
            enabled11.shaderDrawParameters = VK_TRUE;
        }

        auto physical_properties = VkPhysicalDeviceProperties{};
        instance_state->dispatch.getPhysicalDeviceProperties(physical_device, &physical_properties);

        auto enabled2                      = VkPhysicalDeviceFeatures2{};
        enabled2.sType                     = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        enabled2.pNext                     = &enabled11;
        enabled2.features.fillModeNonSolid = supported2.features.fillModeNonSolid;

        const char* const enabled_extensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        auto create_info                    = VkDeviceCreateInfo{};
        create_info.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        create_info.pNext                   = &enabled2;
        create_info.queueCreateInfoCount    = static_cast<uint32_t>(queue_create_infos.size());
        create_info.pQueueCreateInfos       = queue_create_infos.data();
        create_info.enabledExtensionCount   = 1u;
        create_info.ppEnabledExtensionNames = enabled_extensions;
        create_info.pEnabledFeatures        = nullptr;

        auto       vk_device     = VkDevice{VK_NULL_HANDLE};
        const auto create_result = instance_state->dispatch.createDevice(physical_device, &create_info, nullptr, &vk_device);
        if (create_result != VK_SUCCESS || vk_device == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDevice failed: "} + std::string{detail::vkResultName(create_result)},
                static_cast<int64_t>(create_result)
            );
        }

        const auto get_device_proc = instance_state->dispatch.getDeviceProcAddr;
        auto       dispatch        = detail::DeviceDispatch{};
        dispatch.destroyDevice                   = detail::loadDeviceProc<PFN_vkDestroyDevice>(get_device_proc, vk_device, "vkDestroyDevice");
        dispatch.getDeviceQueue                  = detail::loadDeviceProc<PFN_vkGetDeviceQueue>(get_device_proc, vk_device, "vkGetDeviceQueue");
        dispatch.deviceWaitIdle                  = detail::loadDeviceProc<PFN_vkDeviceWaitIdle>(get_device_proc, vk_device, "vkDeviceWaitIdle");
        dispatch.queueWaitIdle                   = detail::loadDeviceProc<PFN_vkQueueWaitIdle>(get_device_proc, vk_device, "vkQueueWaitIdle");
        dispatch.createSwapchainKhr              = detail::loadDeviceProc<PFN_vkCreateSwapchainKHR>(get_device_proc, vk_device, "vkCreateSwapchainKHR");
        dispatch.destroySwapchainKhr             = detail::loadDeviceProc<PFN_vkDestroySwapchainKHR>(get_device_proc, vk_device, "vkDestroySwapchainKHR");
        dispatch.getSwapchainImagesKhr           = detail::loadDeviceProc<PFN_vkGetSwapchainImagesKHR>(get_device_proc, vk_device, "vkGetSwapchainImagesKHR");
        dispatch.acquireNextImageKhr             = detail::loadDeviceProc<PFN_vkAcquireNextImageKHR>(get_device_proc, vk_device, "vkAcquireNextImageKHR");
        dispatch.queuePresentKhr                 = detail::loadDeviceProc<PFN_vkQueuePresentKHR>(get_device_proc, vk_device, "vkQueuePresentKHR");
        dispatch.createImageView                 = detail::loadDeviceProc<PFN_vkCreateImageView>(get_device_proc, vk_device, "vkCreateImageView");
        dispatch.destroyImageView                = detail::loadDeviceProc<PFN_vkDestroyImageView>(get_device_proc, vk_device, "vkDestroyImageView");
        dispatch.createSemaphore                 = detail::loadDeviceProc<PFN_vkCreateSemaphore>(get_device_proc, vk_device, "vkCreateSemaphore");
        dispatch.destroySemaphore                = detail::loadDeviceProc<PFN_vkDestroySemaphore>(get_device_proc, vk_device, "vkDestroySemaphore");
        dispatch.waitSemaphores                  = detail::loadDeviceProc<PFN_vkWaitSemaphores>(get_device_proc, vk_device, "vkWaitSemaphores");
        dispatch.signalSemaphore                 = detail::loadDeviceProc<PFN_vkSignalSemaphore>(get_device_proc, vk_device, "vkSignalSemaphore");
        dispatch.getSemaphoreCounterValue        = detail::loadDeviceProc<PFN_vkGetSemaphoreCounterValue>(get_device_proc, vk_device, "vkGetSemaphoreCounterValue");
        dispatch.createCommandPool               = detail::loadDeviceProc<PFN_vkCreateCommandPool>(get_device_proc, vk_device, "vkCreateCommandPool");
        dispatch.destroyCommandPool              = detail::loadDeviceProc<PFN_vkDestroyCommandPool>(get_device_proc, vk_device, "vkDestroyCommandPool");
        dispatch.resetCommandPool                = detail::loadDeviceProc<PFN_vkResetCommandPool>(get_device_proc, vk_device, "vkResetCommandPool");
        dispatch.allocateCommandBuffers          = detail::loadDeviceProc<PFN_vkAllocateCommandBuffers>(get_device_proc, vk_device, "vkAllocateCommandBuffers");
        dispatch.resetCommandBuffer              = detail::loadDeviceProc<PFN_vkResetCommandBuffer>(get_device_proc, vk_device, "vkResetCommandBuffer");
        dispatch.beginCommandBuffer              = detail::loadDeviceProc<PFN_vkBeginCommandBuffer>(get_device_proc, vk_device, "vkBeginCommandBuffer");
        dispatch.endCommandBuffer                = detail::loadDeviceProc<PFN_vkEndCommandBuffer>(get_device_proc, vk_device, "vkEndCommandBuffer");
        dispatch.cmdPipelineBarrier2             = detail::loadDeviceProc<PFN_vkCmdPipelineBarrier2>(get_device_proc, vk_device, "vkCmdPipelineBarrier2");
        dispatch.cmdBeginRendering               = detail::loadDeviceProc<PFN_vkCmdBeginRendering>(get_device_proc, vk_device, "vkCmdBeginRendering");
        dispatch.cmdEndRendering                 = detail::loadDeviceProc<PFN_vkCmdEndRendering>(get_device_proc, vk_device, "vkCmdEndRendering");
        dispatch.queueSubmit2                    = detail::loadDeviceProc<PFN_vkQueueSubmit2>(get_device_proc, vk_device, "vkQueueSubmit2");
        dispatch.allocateMemory                  = detail::loadDeviceProc<PFN_vkAllocateMemory>(get_device_proc, vk_device, "vkAllocateMemory");
        dispatch.freeMemory                      = detail::loadDeviceProc<PFN_vkFreeMemory>(get_device_proc, vk_device, "vkFreeMemory");
        dispatch.mapMemory                       = detail::loadDeviceProc<PFN_vkMapMemory>(get_device_proc, vk_device, "vkMapMemory");
        dispatch.unmapMemory                     = detail::loadDeviceProc<PFN_vkUnmapMemory>(get_device_proc, vk_device, "vkUnmapMemory");
        dispatch.flushMappedMemoryRanges         = detail::loadDeviceProc<PFN_vkFlushMappedMemoryRanges>(get_device_proc, vk_device, "vkFlushMappedMemoryRanges");
        dispatch.invalidateMappedMemoryRanges    = detail::loadDeviceProc<PFN_vkInvalidateMappedMemoryRanges>(get_device_proc, vk_device, "vkInvalidateMappedMemoryRanges");
        dispatch.bindBufferMemory                = detail::loadDeviceProc<PFN_vkBindBufferMemory>(get_device_proc, vk_device, "vkBindBufferMemory");
        dispatch.bindImageMemory                 = detail::loadDeviceProc<PFN_vkBindImageMemory>(get_device_proc, vk_device, "vkBindImageMemory");
        dispatch.bindBufferMemory2               = detail::loadDeviceProc<PFN_vkBindBufferMemory2>(get_device_proc, vk_device, "vkBindBufferMemory2");
        dispatch.bindImageMemory2                = detail::loadDeviceProc<PFN_vkBindImageMemory2>(get_device_proc, vk_device, "vkBindImageMemory2");
        dispatch.getBufferMemoryRequirements     = detail::loadDeviceProc<PFN_vkGetBufferMemoryRequirements>(get_device_proc, vk_device, "vkGetBufferMemoryRequirements");
        dispatch.getImageMemoryRequirements      = detail::loadDeviceProc<PFN_vkGetImageMemoryRequirements>(get_device_proc, vk_device, "vkGetImageMemoryRequirements");
        dispatch.getBufferMemoryRequirements2    = detail::loadDeviceProc<PFN_vkGetBufferMemoryRequirements2>(get_device_proc, vk_device, "vkGetBufferMemoryRequirements2");
        dispatch.getImageMemoryRequirements2     = detail::loadDeviceProc<PFN_vkGetImageMemoryRequirements2>(get_device_proc, vk_device, "vkGetImageMemoryRequirements2");
        dispatch.getDeviceBufferMemoryRequirements = detail::loadDeviceProc<PFN_vkGetDeviceBufferMemoryRequirements>(get_device_proc, vk_device, "vkGetDeviceBufferMemoryRequirements");
        dispatch.getDeviceImageMemoryRequirements  = detail::loadDeviceProc<PFN_vkGetDeviceImageMemoryRequirements>(get_device_proc, vk_device, "vkGetDeviceImageMemoryRequirements");
        dispatch.createBuffer                    = detail::loadDeviceProc<PFN_vkCreateBuffer>(get_device_proc, vk_device, "vkCreateBuffer");
        dispatch.destroyBuffer                   = detail::loadDeviceProc<PFN_vkDestroyBuffer>(get_device_proc, vk_device, "vkDestroyBuffer");
        dispatch.createImage                     = detail::loadDeviceProc<PFN_vkCreateImage>(get_device_proc, vk_device, "vkCreateImage");
        dispatch.destroyImage                    = detail::loadDeviceProc<PFN_vkDestroyImage>(get_device_proc, vk_device, "vkDestroyImage");
        dispatch.createSampler                   = detail::loadDeviceProc<PFN_vkCreateSampler>(get_device_proc, vk_device, "vkCreateSampler");
        dispatch.destroySampler                  = detail::loadDeviceProc<PFN_vkDestroySampler>(get_device_proc, vk_device, "vkDestroySampler");
        dispatch.cmdCopyBuffer                   = detail::loadDeviceProc<PFN_vkCmdCopyBuffer>(get_device_proc, vk_device, "vkCmdCopyBuffer");
        dispatch.cmdCopyBufferToImage            = detail::loadDeviceProc<PFN_vkCmdCopyBufferToImage>(get_device_proc, vk_device, "vkCmdCopyBufferToImage");
        dispatch.getBufferDeviceAddress          = detail::loadDeviceProc<PFN_vkGetBufferDeviceAddress>(get_device_proc, vk_device, "vkGetBufferDeviceAddress");
        dispatch.createDescriptorSetLayout       = detail::loadDeviceProc<PFN_vkCreateDescriptorSetLayout>(get_device_proc, vk_device, "vkCreateDescriptorSetLayout");
        dispatch.destroyDescriptorSetLayout      = detail::loadDeviceProc<PFN_vkDestroyDescriptorSetLayout>(get_device_proc, vk_device, "vkDestroyDescriptorSetLayout");
        dispatch.createDescriptorPool            = detail::loadDeviceProc<PFN_vkCreateDescriptorPool>(get_device_proc, vk_device, "vkCreateDescriptorPool");
        dispatch.destroyDescriptorPool           = detail::loadDeviceProc<PFN_vkDestroyDescriptorPool>(get_device_proc, vk_device, "vkDestroyDescriptorPool");
        dispatch.allocateDescriptorSets          = detail::loadDeviceProc<PFN_vkAllocateDescriptorSets>(get_device_proc, vk_device, "vkAllocateDescriptorSets");
        dispatch.updateDescriptorSets            = detail::loadDeviceProc<PFN_vkUpdateDescriptorSets>(get_device_proc, vk_device, "vkUpdateDescriptorSets");
        dispatch.cmdBindDescriptorSets           = detail::loadDeviceProc<PFN_vkCmdBindDescriptorSets>(get_device_proc, vk_device, "vkCmdBindDescriptorSets");
        dispatch.createShaderModule              = detail::loadDeviceProc<PFN_vkCreateShaderModule>(get_device_proc, vk_device, "vkCreateShaderModule");
        dispatch.destroyShaderModule             = detail::loadDeviceProc<PFN_vkDestroyShaderModule>(get_device_proc, vk_device, "vkDestroyShaderModule");
        dispatch.createPipelineLayout            = detail::loadDeviceProc<PFN_vkCreatePipelineLayout>(get_device_proc, vk_device, "vkCreatePipelineLayout");
        dispatch.destroyPipelineLayout           = detail::loadDeviceProc<PFN_vkDestroyPipelineLayout>(get_device_proc, vk_device, "vkDestroyPipelineLayout");
        dispatch.createGraphicsPipelines         = detail::loadDeviceProc<PFN_vkCreateGraphicsPipelines>(get_device_proc, vk_device, "vkCreateGraphicsPipelines");
        dispatch.destroyPipeline                 = detail::loadDeviceProc<PFN_vkDestroyPipeline>(get_device_proc, vk_device, "vkDestroyPipeline");
        dispatch.cmdSetViewport                  = detail::loadDeviceProc<PFN_vkCmdSetViewport>(get_device_proc, vk_device, "vkCmdSetViewport");
        dispatch.cmdSetScissor                   = detail::loadDeviceProc<PFN_vkCmdSetScissor>(get_device_proc, vk_device, "vkCmdSetScissor");
        dispatch.cmdBindPipeline                 = detail::loadDeviceProc<PFN_vkCmdBindPipeline>(get_device_proc, vk_device, "vkCmdBindPipeline");
        dispatch.cmdPushConstants                = detail::loadDeviceProc<PFN_vkCmdPushConstants>(get_device_proc, vk_device, "vkCmdPushConstants");
        dispatch.cmdBindIndexBuffer              = detail::loadDeviceProc<PFN_vkCmdBindIndexBuffer>(get_device_proc, vk_device, "vkCmdBindIndexBuffer");
        dispatch.cmdDraw                         = detail::loadDeviceProc<PFN_vkCmdDraw>(get_device_proc, vk_device, "vkCmdDraw");
        dispatch.cmdDrawIndexed                  = detail::loadDeviceProc<PFN_vkCmdDrawIndexed>(get_device_proc, vk_device, "vkCmdDrawIndexed");
        dispatch.createPipelineCache             = detail::loadDeviceProc<PFN_vkCreatePipelineCache>(get_device_proc, vk_device, "vkCreatePipelineCache");
        dispatch.destroyPipelineCache            = detail::loadDeviceProc<PFN_vkDestroyPipelineCache>(get_device_proc, vk_device, "vkDestroyPipelineCache");
        dispatch.getPipelineCacheData            = detail::loadDeviceProc<PFN_vkGetPipelineCacheData>(get_device_proc, vk_device, "vkGetPipelineCacheData");
        dispatch.createQueryPool                 = detail::loadDeviceProc<PFN_vkCreateQueryPool>(get_device_proc, vk_device, "vkCreateQueryPool");
        dispatch.destroyQueryPool                = detail::loadDeviceProc<PFN_vkDestroyQueryPool>(get_device_proc, vk_device, "vkDestroyQueryPool");
        dispatch.getQueryPoolResults             = detail::loadDeviceProc<PFN_vkGetQueryPoolResults>(get_device_proc, vk_device, "vkGetQueryPoolResults");
        dispatch.cmdResetQueryPool               = detail::loadDeviceProc<PFN_vkCmdResetQueryPool>(get_device_proc, vk_device, "vkCmdResetQueryPool");
        dispatch.cmdWriteTimestamp2              = detail::loadDeviceProc<PFN_vkCmdWriteTimestamp2>(get_device_proc, vk_device, "vkCmdWriteTimestamp2");

        const auto dispatch_complete = (dispatch.destroyDevice != nullptr) && (dispatch.getDeviceQueue != nullptr) && (dispatch.deviceWaitIdle != nullptr) && (dispatch.queueWaitIdle != nullptr) && (dispatch.createSwapchainKhr != nullptr) && (dispatch.destroySwapchainKhr != nullptr) && (dispatch.getSwapchainImagesKhr != nullptr) && (dispatch.acquireNextImageKhr != nullptr) && (dispatch.queuePresentKhr != nullptr) && (dispatch.createImageView != nullptr) && (dispatch.destroyImageView != nullptr) && (dispatch.createSemaphore != nullptr) && (dispatch.destroySemaphore != nullptr) && (dispatch.waitSemaphores != nullptr) && (dispatch.signalSemaphore != nullptr) && (dispatch.getSemaphoreCounterValue != nullptr) && (dispatch.createCommandPool != nullptr) && (dispatch.destroyCommandPool != nullptr) && (dispatch.resetCommandPool != nullptr) && (dispatch.allocateCommandBuffers != nullptr) && (dispatch.resetCommandBuffer != nullptr) && (dispatch.beginCommandBuffer != nullptr) && (dispatch.endCommandBuffer != nullptr) && (dispatch.cmdPipelineBarrier2 != nullptr) && (dispatch.cmdBeginRendering != nullptr) && (dispatch.cmdEndRendering != nullptr) && (dispatch.queueSubmit2 != nullptr) && (dispatch.allocateMemory != nullptr) && (dispatch.freeMemory != nullptr) && (dispatch.mapMemory != nullptr) && (dispatch.unmapMemory != nullptr) && (dispatch.flushMappedMemoryRanges != nullptr) && (dispatch.invalidateMappedMemoryRanges != nullptr) && (dispatch.bindBufferMemory != nullptr) && (dispatch.bindImageMemory != nullptr) && (dispatch.bindBufferMemory2 != nullptr) && (dispatch.bindImageMemory2 != nullptr) && (dispatch.getBufferMemoryRequirements != nullptr) && (dispatch.getImageMemoryRequirements != nullptr) && (dispatch.getBufferMemoryRequirements2 != nullptr) && (dispatch.getImageMemoryRequirements2 != nullptr) && (dispatch.getDeviceBufferMemoryRequirements != nullptr) && (dispatch.getDeviceImageMemoryRequirements != nullptr) && (dispatch.createBuffer != nullptr) && (dispatch.destroyBuffer != nullptr) && (dispatch.createImage != nullptr) && (dispatch.destroyImage != nullptr) && (dispatch.createSampler != nullptr) && (dispatch.destroySampler != nullptr) && (dispatch.cmdCopyBuffer != nullptr) && (dispatch.cmdCopyBufferToImage != nullptr) && (dispatch.getBufferDeviceAddress != nullptr) && (dispatch.createDescriptorSetLayout != nullptr) && (dispatch.destroyDescriptorSetLayout != nullptr) && (dispatch.createDescriptorPool != nullptr) && (dispatch.destroyDescriptorPool != nullptr) && (dispatch.allocateDescriptorSets != nullptr) && (dispatch.updateDescriptorSets != nullptr) && (dispatch.cmdBindDescriptorSets != nullptr) && (dispatch.createShaderModule != nullptr) && (dispatch.destroyShaderModule != nullptr) && (dispatch.createPipelineLayout != nullptr) && (dispatch.destroyPipelineLayout != nullptr) && (dispatch.createGraphicsPipelines != nullptr) && (dispatch.destroyPipeline != nullptr) && (dispatch.cmdSetViewport != nullptr) && (dispatch.cmdSetScissor != nullptr) && (dispatch.cmdBindPipeline != nullptr) && (dispatch.cmdPushConstants != nullptr) && (dispatch.cmdBindIndexBuffer != nullptr) && (dispatch.cmdDraw != nullptr) && (dispatch.cmdDrawIndexed != nullptr) && (dispatch.createPipelineCache != nullptr) && (dispatch.destroyPipelineCache != nullptr) && (dispatch.getPipelineCacheData != nullptr) && (dispatch.createQueryPool != nullptr) && (dispatch.destroyQueryPool != nullptr) && (dispatch.getQueryPoolResults != nullptr) && (dispatch.cmdResetQueryPool != nullptr) && (dispatch.cmdWriteTimestamp2 != nullptr);

        if (!dispatch_complete) {
            if (dispatch.destroyDevice != nullptr) {
                dispatch.destroyDevice(vk_device, nullptr);
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required Vulkan device dispatch functions");
        }

        const auto use_api_14     = desc.enable_api_14_if_supported && selected_adapter->adapter_info.api_version.isAtLeast(1u, 4u) && negotiated_api_version.isAtLeast(1u, 4u);
        auto       active_version = ApiVersion{};
        if (use_api_14) {
            active_version = ApiVersion{.major = 1u, .minor = 4u, .patch = selected_adapter->adapter_info.api_version.patch};
        }
        else if (selected_adapter->adapter_info.api_version.minor == 3u) {
            active_version = selected_adapter->adapter_info.api_version;
        }
        else {
            active_version = ApiVersion{.major = 1u, .minor = 3u, .patch = 0u};
        }

        const auto active_vulkan_api_version = use_api_14 ? detail::vulkanApiVersion14 : detail::vulkanApiVersion13;

        auto vma_functions                                   = VmaVulkanFunctions{};
        vma_functions.vkGetInstanceProcAddr                  = instance_state->dispatch.getInstanceProcAddr;
        vma_functions.vkGetDeviceProcAddr                    = instance_state->dispatch.getDeviceProcAddr;
        vma_functions.vkGetPhysicalDeviceProperties          = instance_state->dispatch.getPhysicalDeviceProperties;
        vma_functions.vkGetPhysicalDeviceMemoryProperties    = instance_state->dispatch.getPhysicalDeviceMemoryProperties;
        vma_functions.vkAllocateMemory                       = dispatch.allocateMemory;
        vma_functions.vkFreeMemory                           = dispatch.freeMemory;
        vma_functions.vkMapMemory                            = dispatch.mapMemory;
        vma_functions.vkUnmapMemory                          = dispatch.unmapMemory;
        vma_functions.vkFlushMappedMemoryRanges              = dispatch.flushMappedMemoryRanges;
        vma_functions.vkInvalidateMappedMemoryRanges         = dispatch.invalidateMappedMemoryRanges;
        vma_functions.vkBindBufferMemory                     = dispatch.bindBufferMemory;
        vma_functions.vkBindImageMemory                      = dispatch.bindImageMemory;
        vma_functions.vkGetBufferMemoryRequirements          = dispatch.getBufferMemoryRequirements;
        vma_functions.vkGetImageMemoryRequirements           = dispatch.getImageMemoryRequirements;
        vma_functions.vkCreateBuffer                         = dispatch.createBuffer;
        vma_functions.vkDestroyBuffer                        = dispatch.destroyBuffer;
        vma_functions.vkCreateImage                          = dispatch.createImage;
        vma_functions.vkDestroyImage                         = dispatch.destroyImage;
        vma_functions.vkCmdCopyBuffer                        = dispatch.cmdCopyBuffer;
        vma_functions.vkGetBufferMemoryRequirements2KHR      = dispatch.getBufferMemoryRequirements2;
        vma_functions.vkGetImageMemoryRequirements2KHR       = dispatch.getImageMemoryRequirements2;
        vma_functions.vkBindBufferMemory2KHR                 = dispatch.bindBufferMemory2;
        vma_functions.vkBindImageMemory2KHR                  = dispatch.bindImageMemory2;
        vma_functions.vkGetPhysicalDeviceMemoryProperties2KHR = instance_state->dispatch.getPhysicalDeviceMemoryProperties2;
        vma_functions.vkGetPhysicalDeviceProperties2KHR      = instance_state->dispatch.getPhysicalDeviceProperties2;
        vma_functions.vkGetDeviceBufferMemoryRequirements    = dispatch.getDeviceBufferMemoryRequirements;
        vma_functions.vkGetDeviceImageMemoryRequirements     = dispatch.getDeviceImageMemoryRequirements;

        auto allocator_create_info             = VmaAllocatorCreateInfo{};
        allocator_create_info.flags            = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
        allocator_create_info.physicalDevice   = physical_device;
        allocator_create_info.device           = vk_device;
        allocator_create_info.pVulkanFunctions = &vma_functions;
        allocator_create_info.instance         = instance_state->instance;
        allocator_create_info.vulkanApiVersion = active_vulkan_api_version;

        auto       vma_allocator = VmaAllocator{nullptr};
        const auto vma_result    = vmaCreateAllocator(&allocator_create_info, &vma_allocator);
        if (vma_result != VK_SUCCESS || vma_allocator == nullptr) {
            dispatch.destroyDevice(vk_device, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaCreateAllocator failed: "} + std::string{detail::vkResultName(vma_result)},
                static_cast<int64_t>(vma_result)
            );
        }

        const auto bindless_update_after_bind = (supported12.descriptorBindingPartiallyBound == VK_TRUE) && (supported12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE);

        auto bindless_binding            = VkDescriptorSetLayoutBinding{};
        bindless_binding.binding         = 0u;
        bindless_binding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindless_binding.descriptorCount = max_bindless_textures;
        bindless_binding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

        const auto bindless_binding_flags = VkDescriptorBindingFlags{VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT};

        auto binding_flags_info          = VkDescriptorSetLayoutBindingFlagsCreateInfo{};
        binding_flags_info.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
        binding_flags_info.bindingCount  = 1u;
        binding_flags_info.pBindingFlags = &bindless_binding_flags;

        auto set_layout_info         = VkDescriptorSetLayoutCreateInfo{};
        set_layout_info.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        set_layout_info.bindingCount = 1u;
        set_layout_info.pBindings    = &bindless_binding;
        if (bindless_update_after_bind) {
            set_layout_info.pNext = &binding_flags_info;
            set_layout_info.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        }

        auto       bindless_set_layout = VkDescriptorSetLayout{VK_NULL_HANDLE};
        const auto set_layout_result   = dispatch.createDescriptorSetLayout(vk_device, &set_layout_info, nullptr, &bindless_set_layout);
        if (set_layout_result != VK_SUCCESS || bindless_set_layout == VK_NULL_HANDLE) {
            vmaDestroyAllocator(vma_allocator);
            dispatch.destroyDevice(vk_device, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDescriptorSetLayout (bindless) failed: "} + std::string{detail::vkResultName(set_layout_result)},
                static_cast<int64_t>(set_layout_result)
            );
        }

        auto bindless_pool_size            = VkDescriptorPoolSize{};
        bindless_pool_size.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindless_pool_size.descriptorCount = max_bindless_textures;

        auto bindless_pool_info          = VkDescriptorPoolCreateInfo{};
        bindless_pool_info.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        bindless_pool_info.flags         = bindless_update_after_bind ? static_cast<VkDescriptorPoolCreateFlags>(VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT) : VkDescriptorPoolCreateFlags{0u};
        bindless_pool_info.maxSets       = 1u;
        bindless_pool_info.poolSizeCount = 1u;
        bindless_pool_info.pPoolSizes    = &bindless_pool_size;

        auto       bindless_pool        = VkDescriptorPool{VK_NULL_HANDLE};
        const auto bindless_pool_result = dispatch.createDescriptorPool(vk_device, &bindless_pool_info, nullptr, &bindless_pool);
        if (bindless_pool_result != VK_SUCCESS || bindless_pool == VK_NULL_HANDLE) {
            dispatch.destroyDescriptorSetLayout(vk_device, bindless_set_layout, nullptr);
            vmaDestroyAllocator(vma_allocator);
            dispatch.destroyDevice(vk_device, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateDescriptorPool (bindless) failed: "} + std::string{detail::vkResultName(bindless_pool_result)},
                static_cast<int64_t>(bindless_pool_result)
            );
        }

        auto bindless_alloc_info               = VkDescriptorSetAllocateInfo{};
        bindless_alloc_info.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        bindless_alloc_info.descriptorPool     = bindless_pool;
        bindless_alloc_info.descriptorSetCount = 1u;
        bindless_alloc_info.pSetLayouts        = &bindless_set_layout;

        auto       bindless_set        = VkDescriptorSet{VK_NULL_HANDLE};
        const auto bindless_set_result = dispatch.allocateDescriptorSets(vk_device, &bindless_alloc_info, &bindless_set);
        if (bindless_set_result != VK_SUCCESS || bindless_set == VK_NULL_HANDLE) {
            dispatch.destroyDescriptorPool(vk_device, bindless_pool, nullptr);
            dispatch.destroyDescriptorSetLayout(vk_device, bindless_set_layout, nullptr);
            vmaDestroyAllocator(vma_allocator);
            dispatch.destroyDevice(vk_device, nullptr);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateDescriptorSets (bindless) failed: "} + std::string{detail::vkResultName(bindless_set_result)},
                static_cast<int64_t>(bindless_set_result)
            );
        }

        auto enabled_features = aru::base::Flags<FeatureFlag>{};
        enabled_features.set(FeatureFlag::DynamicRendering)
            .set(FeatureFlag::Synchronization2)
            .set(FeatureFlag::TimelineSemaphore)
            .set(FeatureFlag::BufferDeviceAddress)
            .set(FeatureFlag::DescriptorIndexing)
            .set(FeatureFlag::Swapchain);
        if (use_api_14) {
            enabled_features.set(FeatureFlag::Api14);
        }

        auto pipeline_cache_info  = VkPipelineCacheCreateInfo{};
        pipeline_cache_info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
        auto pipeline_cache       = VkPipelineCache{VK_NULL_HANDLE};
        static_cast<void>(dispatch.createPipelineCache(vk_device, &pipeline_cache_info, nullptr, &pipeline_cache));

        auto* device_state                    = new detail::DeviceNativeState{};
        device_state->device                  = vk_device;
        device_state->physicalDevice          = physical_device;
        device_state->ownerInstanceState      = instance_state;
        device_state->allocatorHandle         = static_cast<void*>(vma_allocator);
        device_state->activeVulkanApiVersion  = active_vulkan_api_version;
        device_state->maxPushConstantsSize    = physical_properties.limits.maxPushConstantsSize;
        device_state->fillModeNonSolid        = (enabled2.features.fillModeNonSolid == VK_TRUE);
        device_state->bindlessSetLayout       = bindless_set_layout;
        device_state->bindlessPool            = bindless_pool;
        device_state->bindlessSet             = bindless_set;
        device_state->bindlessUpdateAfterBind = bindless_update_after_bind;
        device_state->pipelineCache           = pipeline_cache;
        device_state->timestampPeriodNs       = physical_properties.limits.timestampPeriod;
        device_state->timestampSupported      = (physical_properties.limits.timestampPeriod > 0.0f) && (physical_properties.limits.timestampComputeAndGraphics == VK_TRUE);
        device_state->dispatch                = dispatch;

        const auto id_value = next_device_id;
        auto       device   = aru::base::adoptHandle(new Device(
            id_value,
            static_cast<void*>(device_state),
            this,
            selected_adapter->adapter_info,
            active_version,
            enabled_features
        ));
        device_state->ownerDevicePtr = static_cast<void*>(device.get());

        device->active_bindless_slots.assign(max_bindless_textures, false);
        device->free_bindless_slots.reserve(max_bindless_textures - 1u);
        for (auto slot = max_bindless_textures - 1u; slot >= 1u; --slot) {
            device->free_bindless_slots.push_back(slot);
        }

        const auto register_family_queue = [&](uint32_t family_index) -> uint32_t {
            if (family_index == aru::base::invalid_index) {
                return aru::base::invalid_index;
            }
            for (auto i = size_t{0u}; i < device->queues.size(); ++i) {
                if (device->queues[i]->familyIndex() == family_index) {
                    return static_cast<uint32_t>(i);
                }
            }

            auto vk_queue = VkQueue{VK_NULL_HANDLE};
            device_state->dispatch.getDeviceQueue(vk_device, family_index, 0u, &vk_queue);
            if (vk_queue == VK_NULL_HANDLE) {
                return aru::base::invalid_index;
            }

            auto flags = findFamilyFlags(selected_adapter->queue_families, family_index);
            if (family_index == present_family) {
                flags.set(QueueFlag::Present);
            }

            device->queues.push_back(Device::createQueue(
                static_cast<void*>(vk_queue),
                static_cast<void*>(device_state),
                family_index,
                0u,
                flags
            ));
            return static_cast<uint32_t>(device->queues.size() - 1u);
        };

        device->graphics_queue_index = register_family_queue(graphics_family);
        device->present_queue_index  = register_family_queue(present_family);
        device->compute_queue_index  = register_family_queue(compute_family);
        device->transfer_queue_index = register_family_queue(transfer_family);

        ++next_device_id;
        devices.push_back(device.get());

        return device;
    }

    size_t Instance::deviceCount() const noexcept {
        return devices.size();
    }
}
