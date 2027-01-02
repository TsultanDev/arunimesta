module;
#include "vma_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Flags;
import :base.Pool;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Image;
import :graphics.Queue;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkFilter(static_cast<uint32_t>(FilterMode::Nearest)) == VK_FILTER_NEAREST);
        static_assert(detail::toVkFilter(static_cast<uint32_t>(FilterMode::Linear)) == VK_FILTER_LINEAR);

        static_assert(detail::toVkSamplerAddressMode(static_cast<uint32_t>(AddressMode::ClampToEdge)) == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
        static_assert(detail::toVkSamplerAddressMode(static_cast<uint32_t>(AddressMode::Repeat)) == VK_SAMPLER_ADDRESS_MODE_REPEAT);

        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::R8G8B8A8Unorm)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::R8G8B8A8Srgb)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::B8G8R8A8Unorm)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::B8G8R8A8Srgb)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::D32Sfloat)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::D24UnormS8Uint)) == 4u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::R16G16B16A16Sfloat)) == 8u);
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::Unknown)) == 0u);

        inline constexpr auto valid_image_usage_mask = uint32_t{0x0000003Fu};

        [[nodiscard]] constexpr bool isValidColorImageFormat(Format format) noexcept {
            switch (format) {
                case Format::R8G8B8A8Unorm:
                case Format::R8G8B8A8Srgb:
                case Format::B8G8R8A8Unorm:
                case Format::B8G8R8A8Srgb:
                case Format::R16G16B16A16Sfloat:
                    return true;
                case Format::Unknown:
                case Format::D32Sfloat:
                case Format::D24UnormS8Uint:
                default:
                    return false;
            }
        }

        [[nodiscard]] constexpr bool isValidFilterMode(FilterMode mode) noexcept {
            return (mode == FilterMode::Nearest) || (mode == FilterMode::Linear);
        }

        [[nodiscard]] constexpr bool isValidAddressMode(AddressMode mode) noexcept {
            return (mode == AddressMode::ClampToEdge) || (mode == AddressMode::Repeat);
        }

        [[nodiscard]] constexpr bool isValidTargetLayout(ImageLayout layout) noexcept {
            switch (layout) {
                case ImageLayout::General:
                case ImageLayout::ColorAttachment:
                case ImageLayout::DepthStencilAttachment:
                case ImageLayout::ShaderReadOnly:
                case ImageLayout::TransferSrc:
                case ImageLayout::TransferDst:
                case ImageLayout::PresentSrc:
                    return true;
                case ImageLayout::Undefined:
                default:
                    return false;
            }
        }

        [[nodiscard]] aru::base::ErrorCode mapImageAllocationErrorCode(VkResult result) noexcept {
            if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
                return aru::base::ErrorCode::OutOfMemory;
            }
            return aru::base::ErrorCode::GraphicsFailure;
        }

        [[nodiscard]] bool computeImageByteSize(Extent2D extent, uint32_t bytes_per_pixel, size_t& out_size) noexcept {
            if (bytes_per_pixel == 0u || extent.width == 0u || extent.height == 0u) {
                out_size = 0u;
                return false;
            }
            const auto pixel_count = static_cast<uint64_t>(extent.width) * static_cast<uint64_t>(extent.height);
            if (pixel_count > (std::numeric_limits<size_t>::max() / static_cast<size_t>(bytes_per_pixel))) {
                out_size = 0u;
                return false;
            }
            out_size = static_cast<size_t>(pixel_count) * static_cast<size_t>(bytes_per_pixel);
            return true;
        }

        struct StagingImageUploadGuard {
            VmaAllocator                  allocator{};
            VkDevice                      device{VK_NULL_HANDLE};
            const detail::DeviceDispatch* dispatch{};
            VkBuffer                      staging_buffer{VK_NULL_HANDLE};
            VmaAllocation                 staging_allocation{};
            VkCommandPool                 command_pool{VK_NULL_HANDLE};
            VkSemaphore                   timeline_semaphore{VK_NULL_HANDLE};
            bool                          needs_device_idle_on_abort{false};

            StagingImageUploadGuard(VmaAllocator alloc, VkDevice dev, const detail::DeviceDispatch* disp) noexcept
                : allocator{alloc},
                  device{dev},
                  dispatch{disp} {}

            ~StagingImageUploadGuard() noexcept {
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

            StagingImageUploadGuard(const StagingImageUploadGuard&)            = delete("RAII guard is pinned");
            StagingImageUploadGuard& operator=(const StagingImageUploadGuard&) = delete("RAII guard is pinned");
            StagingImageUploadGuard(StagingImageUploadGuard&&)                 = delete("RAII guard is pinned");
            StagingImageUploadGuard& operator=(StagingImageUploadGuard&&)      = delete("RAII guard is pinned");
        };
    }

    aru::base::Result<ImageHandle> Device::createImage(const ImageDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }
        if (state->dispatch.createImageView == nullptr || state->dispatch.destroyImageView == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required image view dispatch functions are not resolved");
        }

        if (desc.extent.width == 0u || desc.extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image extent width and height must be greater than zero");
        }
        const auto is_color = isValidColorImageFormat(desc.format);
        const auto is_depth = isDepthFormat(desc.format);
        if (!is_color && !is_depth) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image format must be a supported RGBA8/BGRA8 color or D32/D24S8 depth format");
        }
        if (desc.usage.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image usage flags must not be empty");
        }
        if ((desc.usage.bits() & ~valid_image_usage_mask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image usage contains unsupported flag bits");
        }
        if (is_depth) {
            if (!desc.usage.has(ImageUsageFlag::DepthStencilAttachment)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth format images must include ImageUsageFlag::DepthStencilAttachment");
            }
            if (desc.usage.has(ImageUsageFlag::ColorAttachment)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth format images cannot include ImageUsageFlag::ColorAttachment");
            }
        }
        else if (desc.usage.has(ImageUsageFlag::DepthStencilAttachment)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Color format images cannot include ImageUsageFlag::DepthStencilAttachment");
        }

        const auto vk_format = detail::toVkFormat(static_cast<uint32_t>(desc.format));

        auto image_create_info          = VkImageCreateInfo{};
        image_create_info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image_create_info.imageType     = VK_IMAGE_TYPE_2D;
        image_create_info.format        = vk_format;
        image_create_info.extent        = VkExtent3D{desc.extent.width, desc.extent.height, 1u};
        image_create_info.mipLevels     = 1u;
        image_create_info.arrayLayers   = 1u;
        image_create_info.samples       = VK_SAMPLE_COUNT_1_BIT;
        image_create_info.tiling        = VK_IMAGE_TILING_OPTIMAL;
        image_create_info.usage         = detail::toVkImageUsageFlags(desc.usage.bits());
        image_create_info.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
        image_create_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        auto alloc_create_info  = VmaAllocationCreateInfo{};
        alloc_create_info.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

        auto vk_image   = VkImage{VK_NULL_HANDLE};
        auto allocation = VmaAllocation{nullptr};

        const auto image_result = vmaCreateImage(allocator, &image_create_info, &alloc_create_info, &vk_image, &allocation, nullptr);
        if (image_result != VK_SUCCESS || vk_image == VK_NULL_HANDLE || allocation == nullptr) {
            return aru::base::makeUnexpected(
                mapImageAllocationErrorCode(image_result),
                std::string{"vmaCreateImage failed: "} + std::string{detail::vkResultName(image_result)},
                static_cast<int64_t>(image_result)
            );
        }

        const auto needs_image_view = desc.usage.has(ImageUsageFlag::Sampled) ||
                                      desc.usage.has(ImageUsageFlag::Storage) ||
                                      desc.usage.has(ImageUsageFlag::ColorAttachment) ||
                                      desc.usage.has(ImageUsageFlag::DepthStencilAttachment);

        auto vk_image_view = VkImageView{VK_NULL_HANDLE};
        if (needs_image_view) {
            auto view_create_info       = VkImageViewCreateInfo{};
            view_create_info.sType      = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view_create_info.image      = vk_image;
            view_create_info.viewType   = VK_IMAGE_VIEW_TYPE_2D;
            view_create_info.format     = vk_format;
            view_create_info.components = VkComponentMapping{
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY
            };
            const auto include_stencil                   = !desc.usage.has(ImageUsageFlag::Sampled);
            view_create_info.subresourceRange.aspectMask = is_depth
                ? detail::depthStencilAspectMask(static_cast<uint32_t>(desc.format), include_stencil)
                : static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_COLOR_BIT);
            view_create_info.subresourceRange.baseMipLevel   = 0u;
            view_create_info.subresourceRange.levelCount     = 1u;
            view_create_info.subresourceRange.baseArrayLayer = 0u;
            view_create_info.subresourceRange.layerCount     = 1u;

            const auto view_result = state->dispatch.createImageView(state->device, &view_create_info, nullptr, &vk_image_view);
            if (view_result != VK_SUCCESS || vk_image_view == VK_NULL_HANDLE) {
                vmaDestroyImage(allocator, vk_image, allocation);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkCreateImageView failed: "} + std::string{detail::vkResultName(view_result)},
                    static_cast<int64_t>(view_result)
                );
            }
        }

        const auto record = ImageRecord{
            .native_image      = detail::handleToUint64(vk_image),
            .native_view       = (vk_image_view != VK_NULL_HANDLE) ? detail::handleToUint64(vk_image_view) : 0u,
            .native_allocation = static_cast<void*>(allocation),
            .info              = ImageInfo{
                .extent          = desc.extent,
                .format          = desc.format,
                .usage           = desc.usage,
                .bytes_per_pixel = detail::imageFormatBytesPerPixel(static_cast<uint32_t>(desc.format))
            }
        };

        return image_pool.emplace(record);
    }

    bool Device::isImageAlive(ImageHandle image) const noexcept {
        return image_pool.isAlive(image);
    }

    aru::base::Result<ImageInfo> Device::imageInfo(ImageHandle image) const {
        const auto* record = image_pool.get(image);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        return record->info;
    }

    bool Device::destroyImage(ImageHandle image) noexcept {
        auto* record = image_pool.get(image);
        if (record == nullptr) {
            return false;
        }

        if (native_state != nullptr) {
            auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyImageView != nullptr && record->native_view != 0u) {
                state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(record->native_view), nullptr);
            }
            if (allocator != nullptr && record->native_image != 0u) {
                vmaDestroyImage(
                    allocator,
                    detail::uint64ToHandle<VkImage>(record->native_image),
                    static_cast<VmaAllocation>(record->native_allocation)
                );
            }
            record->native_image      = 0u;
            record->native_view       = 0u;
            record->native_allocation = nullptr;
        }

        return image_pool.destroy(image);
    }

    aru::base::Result<void> Device::deferDestroyImage(ImageHandle image, const TimelineSemaphore& timeline, uint64_t retire_value) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const auto* record = image_pool.get(image);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.owner_device_state != native_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        deferred_image_destructions.push_back(PendingImageDestroy{
            .native_image      = record->native_image,
            .native_view       = record->native_view,
            .native_allocation = record->native_allocation,
            .timeline_id       = timeline.id(),
            .retire_value      = retire_value
        });

        static_cast<void>(image_pool.destroy(image));
        return {};
    }

    aru::base::Result<void> Device::uploadImageData(ImageHandle dst_image, std::span<const std::byte> pixel_data, ImageLayout final_layout) const {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(native_state);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const auto* dst_record = image_pool.get(dst_image);
        if (dst_record == nullptr || dst_record->native_image == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination image handle is invalid or expired");
        }
        if (isDepthFormat(dst_record->info.format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "uploadImageData does not support depth/stencil image formats");
        }
        if (!dst_record->info.usage.has(ImageUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination image must be created with ImageUsageFlag::TransferDst");
        }
        if (!isValidTargetLayout(final_layout)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Target final image layout is invalid");
        }

        auto expected_bytes = size_t{0u};
        if (!computeImageByteSize(dst_record->info.extent, dst_record->info.bytes_per_pixel, expected_bytes)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination image byte size is invalid or overflows");
        }
        if (pixel_data.size() != expected_bytes) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "pixel_data byte size must match width * height * bytes_per_pixel");
        }

        const auto& dispatch = state->dispatch;
        if (dispatch.createCommandPool == nullptr || dispatch.destroyCommandPool == nullptr || dispatch.allocateCommandBuffers == nullptr || dispatch.beginCommandBuffer == nullptr || dispatch.endCommandBuffer == nullptr || dispatch.cmdPipelineBarrier2 == nullptr || dispatch.cmdCopyBufferToImage == nullptr || dispatch.createSemaphore == nullptr || dispatch.destroySemaphore == nullptr || dispatch.waitSemaphores == nullptr || dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required device dispatch functions for image upload are missing");
        }

        if (graphics_queue_index == aru::base::invalid_index || graphics_queue_index >= queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        const auto& gfx_queue = *queues[graphics_queue_index];
        if (gfx_queue.native_handle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics queue handle is null");
        }

        auto guard = StagingImageUploadGuard{allocator, state->device, &dispatch};

        auto staging_buffer_info        = VkBufferCreateInfo{};
        staging_buffer_info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        staging_buffer_info.size        = static_cast<VkDeviceSize>(pixel_data.size());
        staging_buffer_info.usage       = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        staging_buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        auto staging_alloc_info  = VmaAllocationCreateInfo{};
        staging_alloc_info.usage = VMA_MEMORY_USAGE_AUTO;
        staging_alloc_info.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

        auto       mapped_info    = VmaAllocationInfo{};
        const auto staging_result = vmaCreateBuffer(allocator, &staging_buffer_info, &staging_alloc_info, &guard.staging_buffer, &guard.staging_allocation, &mapped_info);
        if (staging_result != VK_SUCCESS || guard.staging_buffer == VK_NULL_HANDLE || guard.staging_allocation == nullptr || mapped_info.pMappedData == nullptr) {
            return aru::base::makeUnexpected(
                mapImageAllocationErrorCode(staging_result),
                std::string{"Failed to allocate image staging buffer: "} + std::string{detail::vkResultName(staging_result)},
                static_cast<int64_t>(staging_result)
            );
        }

        std::memcpy(mapped_info.pMappedData, pixel_data.data(), pixel_data.size());

        const auto flush_result = vmaFlushAllocation(allocator, guard.staging_allocation, 0u, static_cast<VkDeviceSize>(pixel_data.size()));
        if (flush_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation (image staging) failed: "} + std::string{detail::vkResultName(flush_result)},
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
                std::string{"vkCreateCommandPool (image staging) failed: "} + std::string{detail::vkResultName(pool_result)},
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
                std::string{"vkAllocateCommandBuffers (image staging) failed: "} + std::string{detail::vkResultName(alloc_result)},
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
                std::string{"vkBeginCommandBuffer (image staging) failed: "} + std::string{detail::vkResultName(begin_result)},
                static_cast<int64_t>(begin_result)
            );
        }

        const auto vk_dst_image = detail::uint64ToHandle<VkImage>(dst_record->native_image);

        auto to_transfer_barrier                            = VkImageMemoryBarrier2{};
        to_transfer_barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        to_transfer_barrier.srcStageMask                    = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        to_transfer_barrier.srcAccessMask                   = VK_ACCESS_2_NONE;
        to_transfer_barrier.dstStageMask                    = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        to_transfer_barrier.dstAccessMask                   = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        to_transfer_barrier.oldLayout                       = VK_IMAGE_LAYOUT_UNDEFINED;
        to_transfer_barrier.newLayout                       = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        to_transfer_barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        to_transfer_barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        to_transfer_barrier.image                           = vk_dst_image;
        to_transfer_barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        to_transfer_barrier.subresourceRange.baseMipLevel   = 0u;
        to_transfer_barrier.subresourceRange.levelCount     = 1u;
        to_transfer_barrier.subresourceRange.baseArrayLayer = 0u;
        to_transfer_barrier.subresourceRange.layerCount     = 1u;

        auto pre_copy_dep                    = VkDependencyInfo{};
        pre_copy_dep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        pre_copy_dep.imageMemoryBarrierCount = 1u;
        pre_copy_dep.pImageMemoryBarriers    = &to_transfer_barrier;

        dispatch.cmdPipelineBarrier2(cmd_buffer, &pre_copy_dep);

        auto copy_region                            = VkBufferImageCopy{};
        copy_region.bufferOffset                    = 0u;
        copy_region.bufferRowLength                 = 0u;
        copy_region.bufferImageHeight               = 0u;
        copy_region.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        copy_region.imageSubresource.mipLevel       = 0u;
        copy_region.imageSubresource.baseArrayLayer = 0u;
        copy_region.imageSubresource.layerCount     = 1u;
        copy_region.imageOffset                     = VkOffset3D{0, 0, 0};
        copy_region.imageExtent                     = VkExtent3D{dst_record->info.extent.width, dst_record->info.extent.height, 1u};

        dispatch.cmdCopyBufferToImage(
            cmd_buffer,
            guard.staging_buffer,
            vk_dst_image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1u,
            &copy_region
        );

        auto dst_stage  = VkPipelineStageFlags2{VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        auto dst_access = VkAccessFlags2{VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
        if (final_layout == ImageLayout::ShaderReadOnly) {
            dst_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (final_layout == ImageLayout::ColorAttachment) {
            dst_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (final_layout == ImageLayout::TransferSrc) {
            dst_stage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dst_access = VK_ACCESS_2_TRANSFER_READ_BIT;
        }
        else if (final_layout == ImageLayout::TransferDst) {
            dst_stage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        }
        else if (final_layout == ImageLayout::PresentSrc) {
            dst_stage  = VK_PIPELINE_STAGE_2_NONE;
            dst_access = VK_ACCESS_2_NONE;
        }

        auto to_final_barrier                            = VkImageMemoryBarrier2{};
        to_final_barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        to_final_barrier.srcStageMask                    = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        to_final_barrier.srcAccessMask                   = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        to_final_barrier.dstStageMask                    = dst_stage;
        to_final_barrier.dstAccessMask                   = dst_access;
        to_final_barrier.oldLayout                       = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        to_final_barrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(final_layout));
        to_final_barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        to_final_barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        to_final_barrier.image                           = vk_dst_image;
        to_final_barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        to_final_barrier.subresourceRange.baseMipLevel   = 0u;
        to_final_barrier.subresourceRange.levelCount     = 1u;
        to_final_barrier.subresourceRange.baseArrayLayer = 0u;
        to_final_barrier.subresourceRange.layerCount     = 1u;

        auto post_copy_dep                    = VkDependencyInfo{};
        post_copy_dep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        post_copy_dep.imageMemoryBarrierCount = 1u;
        post_copy_dep.pImageMemoryBarriers    = &to_final_barrier;

        dispatch.cmdPipelineBarrier2(cmd_buffer, &post_copy_dep);

        const auto end_result = dispatch.endCommandBuffer(cmd_buffer);
        if (end_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer (image staging) failed: "} + std::string{detail::vkResultName(end_result)},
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
                std::string{"vkCreateSemaphore (image staging timeline) failed: "} + std::string{detail::vkResultName(sem_result)},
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
                std::string{"vkQueueSubmit2 (image staging) failed: "} + std::string{detail::vkResultName(submit_result)},
                static_cast<int64_t>(submit_result)
            );
        }

        guard.needs_device_idle_on_abort = true;

        const auto wait_value    = uint64_t{1u};
        auto       wait_info     = VkSemaphoreWaitInfo{};
        wait_info.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
        wait_info.semaphoreCount = 1u;
        wait_info.pSemaphores    = &guard.timeline_semaphore;
        wait_info.pValues        = &wait_value;

        const auto wait_result = dispatch.waitSemaphores(state->device, &wait_info, infinite_timeout);
        if (wait_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkWaitSemaphores (image staging) failed: "} + std::string{detail::vkResultName(wait_result)},
                static_cast<int64_t>(wait_result)
            );
        }

        guard.needs_device_idle_on_abort = false;
        return {};
    }

    size_t Device::imageCount() const noexcept {
        return image_pool.size();
    }

    aru::base::Result<SamplerHandle> Device::createSampler(const SamplerDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSampler == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateSampler is not resolved");
        }

        if (!isValidFilterMode(desc.min_filter) || !isValidFilterMode(desc.mag_filter)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported sampler filter mode");
        }
        if (!isValidAddressMode(desc.address_u) || !isValidAddressMode(desc.address_v)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported sampler address mode");
        }

        const auto vk_address_u = detail::toVkSamplerAddressMode(static_cast<uint32_t>(desc.address_u));
        const auto vk_address_v = detail::toVkSamplerAddressMode(static_cast<uint32_t>(desc.address_v));

        auto sampler_info                    = VkSamplerCreateInfo{};
        sampler_info.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sampler_info.magFilter               = detail::toVkFilter(static_cast<uint32_t>(desc.mag_filter));
        sampler_info.minFilter               = detail::toVkFilter(static_cast<uint32_t>(desc.min_filter));
        sampler_info.mipmapMode              = (desc.min_filter == FilterMode::Nearest) ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
        sampler_info.addressModeU            = vk_address_u;
        sampler_info.addressModeV            = vk_address_v;
        sampler_info.addressModeW            = vk_address_u;
        sampler_info.anisotropyEnable        = VK_FALSE;
        sampler_info.maxAnisotropy           = 1.0f;
        sampler_info.compareEnable           = VK_FALSE;
        sampler_info.compareOp               = VK_COMPARE_OP_ALWAYS;
        sampler_info.minLod                  = 0.0f;
        sampler_info.maxLod                  = 0.0f;
        sampler_info.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
        sampler_info.unnormalizedCoordinates = VK_FALSE;

        auto       vk_sampler = VkSampler{VK_NULL_HANDLE};
        const auto result     = state->dispatch.createSampler(state->device, &sampler_info, nullptr, &vk_sampler);
        if (result != VK_SUCCESS || vk_sampler == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSampler failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const auto record = SamplerRecord{
            .native_sampler = detail::handleToUint64(vk_sampler)
        };
        return sampler_pool.emplace(record);
    }

    bool Device::isSamplerAlive(SamplerHandle sampler) const noexcept {
        return sampler_pool.isAlive(sampler);
    }

    bool Device::destroySampler(SamplerHandle sampler) noexcept {
        auto* record = sampler_pool.get(sampler);
        if (record == nullptr) {
            return false;
        }

        if (native_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(native_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySampler != nullptr && record->native_sampler != 0u) {
                state->dispatch.destroySampler(state->device, detail::uint64ToHandle<VkSampler>(record->native_sampler), nullptr);
            }
            record->native_sampler = 0u;
        }

        return sampler_pool.destroy(sampler);
    }

    size_t Device::samplerCount() const noexcept {
        return sampler_pool.size();
    }

    aru::base::Result<uint32_t> Device::registerBindlessTexture(ImageHandle image, SamplerHandle sampler) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->bindlessSet == VK_NULL_HANDLE || state->dispatch.updateDescriptorSets == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set is not initialized");
        }

        const auto* image_record = image_pool.get(image);
        if (image_record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (!image_record->info.usage.has(ImageUsageFlag::Sampled)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image must be created with ImageUsageFlag::Sampled to be registered as a bindless texture");
        }
        if (image_record->native_view == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Image does not have a valid image view");
        }

        const auto* sampler_record = sampler_pool.get(sampler);
        if (sampler_record == nullptr || sampler_record->native_sampler == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Sampler handle is invalid or expired");
        }

        if (free_bindless_slots.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Global bindless texture table is full");
        }

        const auto slot = free_bindless_slots.back();
        free_bindless_slots.pop_back();
        active_bindless_slots[slot] = true;

        auto image_info        = VkDescriptorImageInfo{};
        image_info.sampler     = detail::uint64ToHandle<VkSampler>(sampler_record->native_sampler);
        image_info.imageView   = detail::uint64ToHandle<VkImageView>(image_record->native_view);
        image_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        auto write            = VkWriteDescriptorSet{};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = state->bindlessSet;
        write.dstBinding      = 0u;
        write.dstArrayElement = slot;
        write.descriptorCount = 1u;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo      = &image_info;

        state->dispatch.updateDescriptorSets(state->device, 1u, &write, 0u, nullptr);
        return slot;
    }

    bool Device::unregisterBindlessTexture(uint32_t bindless_index) noexcept {
        if (bindless_index == invalid_bindless_index || bindless_index >= active_bindless_slots.size()) {
            return false;
        }
        if (!active_bindless_slots[bindless_index]) {
            return false;
        }
        active_bindless_slots[bindless_index] = false;
        free_bindless_slots.push_back(bindless_index);
        return true;
    }

    size_t Device::bindlessTextureCount() const noexcept {
        if (active_bindless_slots.size() <= 1u) {
            return 0u;
        }
        const auto total_usable = active_bindless_slots.size() - 1u;
        return (total_usable >= free_bindless_slots.size()) ? (total_usable - free_bindless_slots.size()) : 0u;
    }
}
