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
        static_assert(detail::imageFormatBytesPerPixel(static_cast<uint32_t>(Format::Unknown)) == 0u);

        inline constexpr uint32_t validImageUsageMask = 0x0000003Fu;

        [[nodiscard]] constexpr bool isValidColorImageFormat(Format format) noexcept {
            switch (format) {
                case Format::R8G8B8A8Unorm:
                case Format::R8G8B8A8Srgb:
                case Format::B8G8R8A8Unorm:
                case Format::B8G8R8A8Srgb:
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

        [[nodiscard]] bool computeImageByteSize(Extent2D extent, uint32_t bytesPerPixel, size_t& outSize) noexcept {
            if (bytesPerPixel == 0u || extent.width == 0u || extent.height == 0u) {
                outSize = 0u;
                return false;
            }
            const uint64_t pixelCount = static_cast<uint64_t>(extent.width) * static_cast<uint64_t>(extent.height);
            if (pixelCount > (std::numeric_limits<size_t>::max() / static_cast<size_t>(bytesPerPixel))) {
                outSize = 0u;
                return false;
            }
            outSize = static_cast<size_t>(pixelCount) * static_cast<size_t>(bytesPerPixel);
            return true;
        }

        struct StagingImageUploadGuard {
            VmaAllocator                  allocator{};
            VkDevice                      device{VK_NULL_HANDLE};
            const detail::DeviceDispatch* dispatch{};
            VkBuffer                      stagingBuffer{VK_NULL_HANDLE};
            VmaAllocation                 stagingAllocation{};
            VkCommandPool                 commandPool{VK_NULL_HANDLE};
            VkSemaphore                   timelineSemaphore{VK_NULL_HANDLE};
            bool                          needsDeviceIdleOnAbort{false};

            StagingImageUploadGuard(VmaAllocator alloc, VkDevice dev, const detail::DeviceDispatch* disp) noexcept
                : allocator{alloc},
                  device{dev},
                  dispatch{disp} {}

            ~StagingImageUploadGuard() noexcept {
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

            StagingImageUploadGuard(const StagingImageUploadGuard&)            = delete;
            StagingImageUploadGuard& operator=(const StagingImageUploadGuard&) = delete;
            StagingImageUploadGuard(StagingImageUploadGuard&&)                 = delete;
            StagingImageUploadGuard& operator=(StagingImageUploadGuard&&)      = delete;
        };
    }

    aru::base::Result<ImageHandle> handle::Device::createImage(const ImageDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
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
        const bool isColor = isValidColorImageFormat(desc.format);
        const bool isDepth = isDepthFormat(desc.format);
        if (!isColor && !isDepth) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image format must be a supported RGBA8/BGRA8 color or D32/D24S8 depth format");
        }
        if (desc.usage.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image usage flags must not be empty");
        }
        if ((desc.usage.bits() & ~validImageUsageMask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image usage contains unsupported flag bits");
        }
        if (isDepth) {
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

        const VkFormat vkFormat = detail::toVkFormat(static_cast<uint32_t>(desc.format));

        VkImageCreateInfo imageCreateInfo{};
        imageCreateInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageCreateInfo.imageType     = VK_IMAGE_TYPE_2D;
        imageCreateInfo.format        = vkFormat;
        imageCreateInfo.extent        = VkExtent3D{desc.extent.width, desc.extent.height, 1u};
        imageCreateInfo.mipLevels     = 1u;
        imageCreateInfo.arrayLayers   = 1u;
        imageCreateInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
        imageCreateInfo.tiling        = VK_IMAGE_TILING_OPTIMAL;
        imageCreateInfo.usage         = detail::toVkImageUsageFlags(desc.usage.bits());
        imageCreateInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
        imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        VmaAllocationCreateInfo allocCreateInfo{};
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

        VkImage       vkImage    = VK_NULL_HANDLE;
        VmaAllocation allocation = nullptr;

        const VkResult imageResult = vmaCreateImage(allocator, &imageCreateInfo, &allocCreateInfo, &vkImage, &allocation, nullptr);
        if (imageResult != VK_SUCCESS || vkImage == VK_NULL_HANDLE || allocation == nullptr) {
            return aru::base::makeUnexpected(
                mapImageAllocationErrorCode(imageResult),
                std::string{"vmaCreateImage failed: "} + std::string{detail::vkResultName(imageResult)},
                static_cast<int64_t>(imageResult)
            );
        }

        const bool needsImageView = desc.usage.has(ImageUsageFlag::Sampled) ||
                                    desc.usage.has(ImageUsageFlag::Storage) ||
                                    desc.usage.has(ImageUsageFlag::ColorAttachment) ||
                                    desc.usage.has(ImageUsageFlag::DepthStencilAttachment);

        VkImageView vkImageView = VK_NULL_HANDLE;
        if (needsImageView) {
            VkImageViewCreateInfo viewCreateInfo{};
            viewCreateInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewCreateInfo.image                           = vkImage;
            viewCreateInfo.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
            viewCreateInfo.format                          = vkFormat;
            viewCreateInfo.components                      = VkComponentMapping{
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY
            };
            const bool includeStencil                  = !desc.usage.has(ImageUsageFlag::Sampled);
            viewCreateInfo.subresourceRange.aspectMask = isDepth
                ? detail::depthStencilAspectMask(static_cast<uint32_t>(desc.format), includeStencil)
                : static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_COLOR_BIT);
            viewCreateInfo.subresourceRange.baseMipLevel   = 0u;
            viewCreateInfo.subresourceRange.levelCount     = 1u;
            viewCreateInfo.subresourceRange.baseArrayLayer = 0u;
            viewCreateInfo.subresourceRange.layerCount     = 1u;

            const VkResult viewResult = state->dispatch.createImageView(state->device, &viewCreateInfo, nullptr, &vkImageView);
            if (viewResult != VK_SUCCESS || vkImageView == VK_NULL_HANDLE) {
                vmaDestroyImage(allocator, vkImage, allocation);
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkCreateImageView failed: "} + std::string{detail::vkResultName(viewResult)},
                    static_cast<int64_t>(viewResult)
                );
            }
        }

        const ImageRecord record{
            .nativeImage      = detail::handleToUint64(vkImage),
            .nativeView       = (vkImageView != VK_NULL_HANDLE) ? detail::handleToUint64(vkImageView) : 0u,
            .nativeAllocation = static_cast<void*>(allocation),
            .info             = ImageInfo{
                .extent        = desc.extent,
                .format        = desc.format,
                .usage         = desc.usage,
                .bytesPerPixel = detail::imageFormatBytesPerPixel(static_cast<uint32_t>(desc.format))
            }
        };

        return baseDevice.imagePool.emplace(record);
    }

    bool handle::Device::isImageAlive(ImageHandle image) const noexcept {
        return baseDevice.imagePool.isAlive(image);
    }

    aru::base::Result<ImageInfo> handle::Device::imageInfo(ImageHandle image) const {
        const ImageRecord* record = baseDevice.imagePool.get(image);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        return record->info;
    }

    bool handle::Device::destroyImage(ImageHandle image) noexcept {
        ImageRecord* record = baseDevice.imagePool.get(image);
        if (record == nullptr) {
            return false;
        }

        if (baseDevice.nativeState != nullptr) {
            auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
            auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyImageView != nullptr && record->nativeView != 0u) {
                state->dispatch.destroyImageView(state->device, detail::uint64ToHandle<VkImageView>(record->nativeView), nullptr);
            }
            if (allocator != nullptr && record->nativeImage != 0u) {
                vmaDestroyImage(
                    allocator,
                    detail::uint64ToHandle<VkImage>(record->nativeImage),
                    static_cast<VmaAllocation>(record->nativeAllocation)
                );
            }
            record->nativeImage      = 0u;
            record->nativeView       = 0u;
            record->nativeAllocation = nullptr;
        }

        return baseDevice.imagePool.destroy(image);
    }

    aru::base::Result<void> handle::Device::deferDestroyImage(ImageHandle image, const handle::TimelineSemaphore& timeline, uint64_t retireValue) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        const ImageRecord* record = baseDevice.imagePool.get(image);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (!timeline.isValid() || timeline.baseSemaphore.ownerDeviceState != baseDevice.nativeState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Timeline semaphore is invalid or does not belong to this device");
        }

        baseDevice.deferredImageDestructions.push_back(PendingImageDestroy{
            .nativeImage      = record->nativeImage,
            .nativeView       = record->nativeView,
            .nativeAllocation = record->nativeAllocation,
            .timelineId       = timeline.id(),
            .retireValue      = retireValue
        });

        static_cast<void>(baseDevice.imagePool.destroy(image));
        return {};
    }

    aru::base::Result<void> handle::Device::uploadImageData(ImageHandle dstImage, std::span<const std::byte> pixelData, ImageLayout finalLayout) const {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state     = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        auto  allocator = static_cast<VmaAllocator>(state->allocatorHandle);
        if (state->device == VK_NULL_HANDLE || allocator == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device allocator is not initialized");
        }

        const ImageRecord* dstRecord = baseDevice.imagePool.get(dstImage);
        if (dstRecord == nullptr || dstRecord->nativeImage == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination image handle is invalid or expired");
        }
        if (isDepthFormat(dstRecord->info.format)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "uploadImageData does not support depth/stencil image formats");
        }
        if (!dstRecord->info.usage.has(ImageUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination image must be created with ImageUsageFlag::TransferDst");
        }
        if (!isValidTargetLayout(finalLayout)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Target final image layout is invalid");
        }

        size_t expectedBytes = 0u;
        if (!computeImageByteSize(dstRecord->info.extent, dstRecord->info.bytesPerPixel, expectedBytes)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination image byte size is invalid or overflows");
        }
        if (pixelData.size() != expectedBytes) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "pixelData byte size must match width * height * bytesPerPixel");
        }

        const detail::DeviceDispatch& dispatch = state->dispatch;
        if (dispatch.createCommandPool == nullptr || dispatch.destroyCommandPool == nullptr || dispatch.allocateCommandBuffers == nullptr || dispatch.beginCommandBuffer == nullptr || dispatch.endCommandBuffer == nullptr || dispatch.cmdPipelineBarrier2 == nullptr || dispatch.cmdCopyBufferToImage == nullptr || dispatch.createSemaphore == nullptr || dispatch.destroySemaphore == nullptr || dispatch.waitSemaphores == nullptr || dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Required device dispatch functions for image upload are missing");
        }

        if (baseDevice.graphicsQueueIndex == aru::base::invalidIndex || baseDevice.graphicsQueueIndex >= baseDevice.queues.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Graphics queue is not available on this device");
        }
        const aru::graphics::Queue& gfxQueue = *baseDevice.queues[baseDevice.graphicsQueueIndex];
        if (gfxQueue.nativeHandle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics queue handle is null");
        }

        StagingImageUploadGuard guard{allocator, state->device, &dispatch};

        VkBufferCreateInfo stagingBufferInfo{};
        stagingBufferInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        stagingBufferInfo.size        = static_cast<VkDeviceSize>(pixelData.size());
        stagingBufferInfo.usage       = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        VmaAllocationCreateInfo stagingAllocInfo{};
        stagingAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
        stagingAllocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo mappedInfo{};
        const VkResult    stagingResult = vmaCreateBuffer(allocator, &stagingBufferInfo, &stagingAllocInfo, &guard.stagingBuffer, &guard.stagingAllocation, &mappedInfo);
        if (stagingResult != VK_SUCCESS || guard.stagingBuffer == VK_NULL_HANDLE || guard.stagingAllocation == nullptr || mappedInfo.pMappedData == nullptr) {
            return aru::base::makeUnexpected(
                mapImageAllocationErrorCode(stagingResult),
                std::string{"Failed to allocate image staging buffer: "} + std::string{detail::vkResultName(stagingResult)},
                static_cast<int64_t>(stagingResult)
            );
        }

        std::memcpy(mappedInfo.pMappedData, pixelData.data(), pixelData.size());

        const VkResult flushResult = vmaFlushAllocation(allocator, guard.stagingAllocation, 0u, static_cast<VkDeviceSize>(pixelData.size()));
        if (flushResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vmaFlushAllocation (image staging) failed: "} + std::string{detail::vkResultName(flushResult)},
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
                std::string{"vkCreateCommandPool (image staging) failed: "} + std::string{detail::vkResultName(poolResult)},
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
                std::string{"vkAllocateCommandBuffers (image staging) failed: "} + std::string{detail::vkResultName(allocResult)},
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
                std::string{"vkBeginCommandBuffer (image staging) failed: "} + std::string{detail::vkResultName(beginResult)},
                static_cast<int64_t>(beginResult)
            );
        }

        const VkImage vkDstImage = detail::uint64ToHandle<VkImage>(dstRecord->nativeImage);

        VkImageMemoryBarrier2 toTransferBarrier{};
        toTransferBarrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        toTransferBarrier.srcStageMask                    = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        toTransferBarrier.srcAccessMask                   = VK_ACCESS_2_NONE;
        toTransferBarrier.dstStageMask                    = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        toTransferBarrier.dstAccessMask                   = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        toTransferBarrier.oldLayout                       = VK_IMAGE_LAYOUT_UNDEFINED;
        toTransferBarrier.newLayout                       = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toTransferBarrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        toTransferBarrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        toTransferBarrier.image                           = vkDstImage;
        toTransferBarrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        toTransferBarrier.subresourceRange.baseMipLevel   = 0u;
        toTransferBarrier.subresourceRange.levelCount     = 1u;
        toTransferBarrier.subresourceRange.baseArrayLayer = 0u;
        toTransferBarrier.subresourceRange.layerCount     = 1u;

        VkDependencyInfo preCopyDep{};
        preCopyDep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        preCopyDep.imageMemoryBarrierCount = 1u;
        preCopyDep.pImageMemoryBarriers    = &toTransferBarrier;

        dispatch.cmdPipelineBarrier2(cmdBuffer, &preCopyDep);

        VkBufferImageCopy copyRegion{};
        copyRegion.bufferOffset                    = 0u;
        copyRegion.bufferRowLength                 = 0u;
        copyRegion.bufferImageHeight               = 0u;
        copyRegion.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        copyRegion.imageSubresource.mipLevel       = 0u;
        copyRegion.imageSubresource.baseArrayLayer = 0u;
        copyRegion.imageSubresource.layerCount     = 1u;
        copyRegion.imageOffset                     = VkOffset3D{0, 0, 0};
        copyRegion.imageExtent                     = VkExtent3D{dstRecord->info.extent.width, dstRecord->info.extent.height, 1u};

        dispatch.cmdCopyBufferToImage(
            cmdBuffer,
            guard.stagingBuffer,
            vkDstImage,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1u,
            &copyRegion
        );

        VkPipelineStageFlags2 dstStage  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2        dstAccess = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        if (finalLayout == ImageLayout::ShaderReadOnly) {
            dstStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dstAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (finalLayout == ImageLayout::ColorAttachment) {
            dstStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dstAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (finalLayout == ImageLayout::TransferSrc) {
            dstStage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dstAccess = VK_ACCESS_2_TRANSFER_READ_BIT;
        }
        else if (finalLayout == ImageLayout::TransferDst) {
            dstStage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dstAccess = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        }
        else if (finalLayout == ImageLayout::PresentSrc) {
            dstStage  = VK_PIPELINE_STAGE_2_NONE;
            dstAccess = VK_ACCESS_2_NONE;
        }

        VkImageMemoryBarrier2 toFinalBarrier{};
        toFinalBarrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        toFinalBarrier.srcStageMask                    = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        toFinalBarrier.srcAccessMask                   = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        toFinalBarrier.dstStageMask                    = dstStage;
        toFinalBarrier.dstAccessMask                   = dstAccess;
        toFinalBarrier.oldLayout                       = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toFinalBarrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(finalLayout));
        toFinalBarrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        toFinalBarrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        toFinalBarrier.image                           = vkDstImage;
        toFinalBarrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        toFinalBarrier.subresourceRange.baseMipLevel   = 0u;
        toFinalBarrier.subresourceRange.levelCount     = 1u;
        toFinalBarrier.subresourceRange.baseArrayLayer = 0u;
        toFinalBarrier.subresourceRange.layerCount     = 1u;

        VkDependencyInfo postCopyDep{};
        postCopyDep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        postCopyDep.imageMemoryBarrierCount = 1u;
        postCopyDep.pImageMemoryBarriers    = &toFinalBarrier;

        dispatch.cmdPipelineBarrier2(cmdBuffer, &postCopyDep);

        const VkResult endResult = dispatch.endCommandBuffer(cmdBuffer);
        if (endResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer (image staging) failed: "} + std::string{detail::vkResultName(endResult)},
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
                std::string{"vkCreateSemaphore (image staging timeline) failed: "} + std::string{detail::vkResultName(semResult)},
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
                std::string{"vkQueueSubmit2 (image staging) failed: "} + std::string{detail::vkResultName(submitResult)},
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
                std::string{"vkWaitSemaphores (image staging) failed: "} + std::string{detail::vkResultName(waitResult)},
                static_cast<int64_t>(waitResult)
            );
        }

        guard.needsDeviceIdleOnAbort = false;
        return {};
    }

    size_t handle::Device::imageCount() const noexcept {
        return baseDevice.imagePool.size();
    }

    aru::base::Result<SamplerHandle> handle::Device::createSampler(const SamplerDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createSampler == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateSampler is not resolved");
        }

        if (!isValidFilterMode(desc.minFilter) || !isValidFilterMode(desc.magFilter)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported sampler filter mode");
        }
        if (!isValidAddressMode(desc.addressU) || !isValidAddressMode(desc.addressV)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported sampler address mode");
        }

        const VkSamplerAddressMode vkAddressU = detail::toVkSamplerAddressMode(static_cast<uint32_t>(desc.addressU));
        const VkSamplerAddressMode vkAddressV = detail::toVkSamplerAddressMode(static_cast<uint32_t>(desc.addressV));

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter               = detail::toVkFilter(static_cast<uint32_t>(desc.magFilter));
        samplerInfo.minFilter               = detail::toVkFilter(static_cast<uint32_t>(desc.minFilter));
        samplerInfo.mipmapMode              = (desc.minFilter == FilterMode::Nearest) ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
        samplerInfo.addressModeU            = vkAddressU;
        samplerInfo.addressModeV            = vkAddressV;
        samplerInfo.addressModeW            = vkAddressU;
        samplerInfo.anisotropyEnable        = VK_FALSE;
        samplerInfo.maxAnisotropy           = 1.0f;
        samplerInfo.compareEnable           = VK_FALSE;
        samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
        samplerInfo.minLod                  = 0.0f;
        samplerInfo.maxLod                  = 0.0f;
        samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
        samplerInfo.unnormalizedCoordinates = VK_FALSE;

        VkSampler      vkSampler = VK_NULL_HANDLE;
        const VkResult result    = state->dispatch.createSampler(state->device, &samplerInfo, nullptr, &vkSampler);
        if (result != VK_SUCCESS || vkSampler == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateSampler failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const SamplerRecord record{
            .nativeSampler = detail::handleToUint64(vkSampler)
        };
        return baseDevice.samplerPool.emplace(record);
    }

    bool handle::Device::isSamplerAlive(SamplerHandle sampler) const noexcept {
        return baseDevice.samplerPool.isAlive(sampler);
    }

    bool handle::Device::destroySampler(SamplerHandle sampler) noexcept {
        SamplerRecord* record = baseDevice.samplerPool.get(sampler);
        if (record == nullptr) {
            return false;
        }

        if (baseDevice.nativeState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroySampler != nullptr && record->nativeSampler != 0u) {
                state->dispatch.destroySampler(state->device, detail::uint64ToHandle<VkSampler>(record->nativeSampler), nullptr);
            }
            record->nativeSampler = 0u;
        }

        return baseDevice.samplerPool.destroy(sampler);
    }

    size_t handle::Device::samplerCount() const noexcept {
        return baseDevice.samplerPool.size();
    }

    aru::base::Result<uint32_t> handle::Device::registerBindlessTexture(ImageHandle image, SamplerHandle sampler) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->bindlessSet == VK_NULL_HANDLE || state->dispatch.updateDescriptorSets == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set is not initialized");
        }

        const ImageRecord* imageRecord = baseDevice.imagePool.get(image);
        if (imageRecord == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (!imageRecord->info.usage.has(ImageUsageFlag::Sampled)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Image must be created with ImageUsageFlag::Sampled to be registered as a bindless texture");
        }
        if (imageRecord->nativeView == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Image does not have a valid image view");
        }

        const SamplerRecord* samplerRecord = baseDevice.samplerPool.get(sampler);
        if (samplerRecord == nullptr || samplerRecord->nativeSampler == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Sampler handle is invalid or expired");
        }

        if (baseDevice.freeBindlessSlots.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfMemory, "Global bindless texture table is full");
        }

        const uint32_t slot = baseDevice.freeBindlessSlots.back();
        baseDevice.freeBindlessSlots.pop_back();
        baseDevice.activeBindlessSlots[slot] = true;

        VkDescriptorImageInfo imageInfo{};
        imageInfo.sampler     = detail::uint64ToHandle<VkSampler>(samplerRecord->nativeSampler);
        imageInfo.imageView   = detail::uint64ToHandle<VkImageView>(imageRecord->nativeView);
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkWriteDescriptorSet write{};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = state->bindlessSet;
        write.dstBinding      = 0u;
        write.dstArrayElement = slot;
        write.descriptorCount = 1u;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo      = &imageInfo;

        state->dispatch.updateDescriptorSets(state->device, 1u, &write, 0u, nullptr);
        return slot;
    }

    bool handle::Device::unregisterBindlessTexture(uint32_t bindlessIndex) noexcept {
        if (bindlessIndex == invalidBindlessIndex || bindlessIndex >= baseDevice.activeBindlessSlots.size()) {
            return false;
        }
        if (!baseDevice.activeBindlessSlots[bindlessIndex]) {
            return false;
        }
        baseDevice.activeBindlessSlots[bindlessIndex] = false;
        baseDevice.freeBindlessSlots.push_back(bindlessIndex);
        return true;
    }

    size_t handle::Device::bindlessTextureCount() const noexcept {
        if (baseDevice.activeBindlessSlots.size() <= 1u) {
            return 0u;
        }
        const size_t totalUsable = baseDevice.activeBindlessSlots.size() - 1u;
        return (totalUsable >= baseDevice.freeBindlessSlots.size()) ? (totalUsable - baseDevice.freeBindlessSlots.size()) : 0u;
    }
}