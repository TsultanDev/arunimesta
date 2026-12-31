module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

module aru.core;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Swapchain;
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Pipeline;
import :graphics.Command;
import :graphics.Device;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::Undefined)) == VK_IMAGE_LAYOUT_UNDEFINED);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::General)) == VK_IMAGE_LAYOUT_GENERAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::ColorAttachment)) == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::DepthStencilAttachment)) == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::ShaderReadOnly)) == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::TransferSrc)) == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::TransferDst)) == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        static_assert(detail::toVkImageLayout(static_cast<uint32_t>(ImageLayout::PresentSrc)) == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);

        static_assert(detail::toVkLoadOp(static_cast<uint32_t>(LoadOp::Load)) == VK_ATTACHMENT_LOAD_OP_LOAD);
        static_assert(detail::toVkLoadOp(static_cast<uint32_t>(LoadOp::Clear)) == VK_ATTACHMENT_LOAD_OP_CLEAR);
        static_assert(detail::toVkLoadOp(static_cast<uint32_t>(LoadOp::DontCare)) == VK_ATTACHMENT_LOAD_OP_DONT_CARE);

        static_assert(detail::toVkStoreOp(static_cast<uint32_t>(StoreOp::Store)) == VK_ATTACHMENT_STORE_OP_STORE);
        static_assert(detail::toVkStoreOp(static_cast<uint32_t>(StoreOp::DontCare)) == VK_ATTACHMENT_STORE_OP_DONT_CARE);

        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::VertexShader)) == VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::FragmentShader)) == VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::EarlyFragmentTests)) == VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::LateFragmentTests)) == VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT);

        inline constexpr uint32_t validShaderStageMask = 0x00000007u;

        [[nodiscard]] VkCommandPoolCreateFlags toVkCommandPoolFlags(aru::base::Flags<CommandPoolFlag> flags) noexcept {
            VkCommandPoolCreateFlags vkFlags = 0u;
            if (flags.has(CommandPoolFlag::Transient)) {
                vkFlags |= VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            }
            if (flags.has(CommandPoolFlag::ResetCommandBuffer)) {
                vkFlags |= VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            }
            return vkFlags;
        }

        [[nodiscard]] constexpr bool isRangeWithin(uint64_t totalSize, uint64_t offset, uint64_t length) noexcept {
            return (offset <= totalSize) && (length <= (totalSize - offset));
        }

        [[nodiscard]] aru::base::Result<void> buildDepthAttachmentInfo(
            const ImageRecord*         depthRecord,
            const DepthAttachmentDesc& depthAttachment,
            VkExtent2D                 colorExtent,
            VkRenderingAttachmentInfo& outDepthInfo,
            bool&                      outHasStencil
        ) {
            if (depthRecord == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Depth target image handle is invalid or expired");
            }
            if (!isDepthFormat(depthRecord->info.format)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target image must use a depth format");
            }
            if (!depthRecord->info.usage.has(ImageUsageFlag::DepthStencilAttachment)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target image must be created with ImageUsageFlag::DepthStencilAttachment");
            }
            if (depthRecord->nativeView == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Depth target image does not have a valid image view");
            }
            if (depthRecord->info.extent.width != colorExtent.width || depthRecord->info.extent.height != colorExtent.height) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target extent must match color target extent");
            }

            outDepthInfo                           = VkRenderingAttachmentInfo{};
            outDepthInfo.sType                     = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            outDepthInfo.imageView                 = detail::uint64ToHandle<VkImageView>(depthRecord->nativeView);
            outDepthInfo.imageLayout               = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            outDepthInfo.resolveMode               = VK_RESOLVE_MODE_NONE;
            outDepthInfo.loadOp                    = detail::toVkLoadOp(static_cast<uint32_t>(depthAttachment.loadOp));
            outDepthInfo.storeOp                   = detail::toVkStoreOp(static_cast<uint32_t>(depthAttachment.storeOp));
            outDepthInfo.clearValue.depthStencil   = VkClearDepthStencilValue{
                .depth   = depthAttachment.clearValue.depth,
                .stencil = depthAttachment.clearValue.stencil
            };
            outHasStencil = isStencilFormat(depthRecord->info.format);
            return {};
        }

        [[nodiscard]] constexpr VkAccessFlags2 accessMaskForStages(aru::base::Flags<PipelineStageFlag> stages, bool isDestination) noexcept {
            VkAccessFlags2 access = VK_ACCESS_2_NONE;
            if (stages.has(PipelineStageFlag::AllCommands)) {
                access |= VK_ACCESS_2_MEMORY_WRITE_BIT;
                if (isDestination) {
                    access |= VK_ACCESS_2_MEMORY_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::Transfer)) {
                access |= VK_ACCESS_2_TRANSFER_WRITE_BIT;
                if (isDestination) {
                    access |= VK_ACCESS_2_TRANSFER_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::Host)) {
                access |= VK_ACCESS_2_HOST_WRITE_BIT;
                if (isDestination) {
                    access |= VK_ACCESS_2_HOST_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::ColorAttachmentOutput)) {
                access |= VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
                if (isDestination) {
                    access |= VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
                }
            }
            if (isDestination && (stages.has(PipelineStageFlag::VertexShader) || stages.has(PipelineStageFlag::FragmentShader))) {
                access |= VK_ACCESS_2_SHADER_READ_BIT;
            }
            return access;
        }
    }

    CommandBuffer::CommandBuffer(void* rawHandle, void* deviceState) noexcept
        : nativeHandle{rawHandle},
          ownerDeviceState{deviceState} {}

    CommandBuffer::~CommandBuffer() noexcept {
        nativeHandle     = nullptr;
        ownerDeviceState = nullptr;
    }

    CommandPool::CommandPool(uint32_t poolId, uint64_t rawHandle, void* deviceState, uint32_t familyIndex) noexcept
        : id{poolId},
          nativeHandle{rawHandle},
          ownerDeviceState{deviceState},
          queueFamilyIndex{familyIndex} {}

    CommandPool::~CommandPool() noexcept {
        while (!commandBuffers.empty()) {
            commandBuffers.pop_back();
        }

        if (nativeHandle != 0u && ownerDeviceState != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(ownerDeviceState);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyCommandPool != nullptr) {
                state->dispatch.destroyCommandPool(state->device, detail::uint64ToHandle<VkCommandPool>(nativeHandle), nullptr);
            }
            nativeHandle = 0u;
        }
        ownerDeviceState = nullptr;
    }

    handle::CommandBuffer::CommandBuffer(aru::graphics::CommandBuffer& target) noexcept
        : baseBuffer{target} {}

    bool handle::CommandBuffer::isValid() const noexcept {
        return (baseBuffer.nativeHandle != nullptr) && (baseBuffer.ownerDeviceState != nullptr);
    }

    aru::base::Result<void> handle::CommandBuffer::reset() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.resetCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkResetCommandBuffer is not resolved");
        }

        const VkResult result = state->dispatch.resetCommandBuffer(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), 0u);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkResetCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::begin(aru::base::Flags<CommandBufferUsageFlag> usage) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.beginCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkBeginCommandBuffer is not resolved");
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        if (usage.has(CommandBufferUsageFlag::OneTimeSubmit)) {
            beginInfo.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        }

        const VkResult result = state->dispatch.beginCommandBuffer(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &beginInfo);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkBeginCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::end() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.endCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkEndCommandBuffer is not resolved");
        }

        const VkResult result = state->dispatch.endCommandBuffer(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle));
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::transitionSwapchainImage(const handle::Swapchain& swapchain, uint32_t imageIndex, ImageLayout oldLayout, ImageLayout newLayout) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain handle is not valid");
        }
        if (swapchain.baseSwapchain.ownerDeviceState != baseBuffer.ownerDeviceState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* deviceState    = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(swapchain.baseSwapchain.nativeState);
        if (deviceState->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdPipelineBarrier2 is not resolved");
        }
        if (imageIndex >= swapchainState->images.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image index is out of range");
        }

        VkPipelineStageFlags2 srcStage  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2        srcAccess = VK_ACCESS_2_MEMORY_WRITE_BIT;
        VkPipelineStageFlags2 dstStage  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2        dstAccess = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;

        if (oldLayout == ImageLayout::Undefined && newLayout == ImageLayout::ColorAttachment) {
            srcStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            srcAccess = VK_ACCESS_2_NONE;
            dstStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dstAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (oldLayout == ImageLayout::ColorAttachment && newLayout == ImageLayout::PresentSrc) {
            srcStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            srcAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_NONE;
            dstAccess = VK_ACCESS_2_NONE;
        }

        VkImageMemoryBarrier2 barrier{};
        barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask                    = srcStage;
        barrier.srcAccessMask                   = srcAccess;
        barrier.dstStageMask                    = dstStage;
        barrier.dstAccessMask                   = dstAccess;
        barrier.oldLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(oldLayout));
        barrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(newLayout));
        barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.image                           = swapchainState->images[imageIndex];
        barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier.subresourceRange.baseMipLevel   = 0u;
        barrier.subresourceRange.levelCount     = 1u;
        barrier.subresourceRange.baseArrayLayer = 0u;
        barrier.subresourceRange.layerCount     = 1u;

        VkDependencyInfo dependencyInfo{};
        dependencyInfo.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependencyInfo.imageMemoryBarrierCount = 1u;
        dependencyInfo.pImageMemoryBarriers    = &barrier;

        deviceState->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &dependencyInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::transitionImage(ImageHandle image, ImageLayout oldLayout, ImageLayout newLayout) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPipelineBarrier2 is not initialized");
        }

        auto*              ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const ImageRecord* record      = ownerDevice->imagePool.get(image);
        if (record == nullptr || record->nativeImage == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (newLayout == ImageLayout::Undefined) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Target image layout must not be ImageLayout::Undefined");
        }

        VkPipelineStageFlags2 srcStage  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2        srcAccess = VK_ACCESS_2_MEMORY_WRITE_BIT;
        VkPipelineStageFlags2 dstStage  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2        dstAccess = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;

        if (oldLayout == ImageLayout::Undefined && newLayout == ImageLayout::ColorAttachment) {
            srcStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            srcAccess = VK_ACCESS_2_NONE;
            dstStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dstAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (oldLayout == ImageLayout::ShaderReadOnly && newLayout == ImageLayout::ColorAttachment) {
            srcStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            srcAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dstAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (oldLayout == ImageLayout::ColorAttachment && newLayout == ImageLayout::ShaderReadOnly) {
            srcStage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            srcAccess = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dstAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (oldLayout == ImageLayout::Undefined && newLayout == ImageLayout::TransferDst) {
            srcStage  = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            srcAccess = VK_ACCESS_2_NONE;
            dstStage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dstAccess = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        }
        else if (oldLayout == ImageLayout::TransferDst && newLayout == ImageLayout::ShaderReadOnly) {
            srcStage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            srcAccess = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dstAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (oldLayout == ImageLayout::Undefined && newLayout == ImageLayout::DepthStencilAttachment) {
            srcStage  = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            srcAccess = VK_ACCESS_2_NONE;
            dstStage  = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dstAccess = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }
        else if (oldLayout == ImageLayout::DepthStencilAttachment && newLayout == ImageLayout::ShaderReadOnly) {
            srcStage  = VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            srcAccess = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dstAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (oldLayout == ImageLayout::ShaderReadOnly && newLayout == ImageLayout::DepthStencilAttachment) {
            srcStage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            srcAccess = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            dstStage  = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dstAccess = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }

        const bool isDepth = isDepthFormat(record->info.format);

        VkImageMemoryBarrier2 barrier{};
        barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask                    = srcStage;
        barrier.srcAccessMask                   = srcAccess;
        barrier.dstStageMask                    = dstStage;
        barrier.dstAccessMask                   = dstAccess;
        barrier.oldLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(oldLayout));
        barrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(newLayout));
        barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.image                           = detail::uint64ToHandle<VkImage>(record->nativeImage);
        barrier.subresourceRange.aspectMask     = isDepth
            ? detail::depthStencilAspectMask(static_cast<uint32_t>(record->info.format), true)
            : static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_COLOR_BIT);
        barrier.subresourceRange.baseMipLevel   = 0u;
        barrier.subresourceRange.levelCount     = 1u;
        barrier.subresourceRange.baseArrayLayer = 0u;
        barrier.subresourceRange.layerCount     = 1u;

        VkDependencyInfo dependencyInfo{};
        dependencyInfo.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependencyInfo.imageMemoryBarrierCount = 1u;
        dependencyInfo.pImageMemoryBarriers    = &barrier;

        deviceState->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &dependencyInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::copyBuffer(BufferHandle srcBuffer, BufferHandle dstBuffer, const BufferCopyRegion& region) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdCopyBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdCopyBuffer is not initialized");
        }

        auto*               ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const BufferRecord* srcRecord   = ownerDevice->bufferPool.get(srcBuffer);
        if (srcRecord == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Source buffer handle is invalid or expired");
        }
        const BufferRecord* dstRecord = ownerDevice->bufferPool.get(dstBuffer);
        if (dstRecord == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination buffer handle is invalid or expired");
        }
        if (!srcRecord->info.usage.has(BufferUsageFlag::TransferSrc)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Source buffer must be created with BufferUsageFlag::TransferSrc");
        }
        if (!dstRecord->info.usage.has(BufferUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination buffer must be created with BufferUsageFlag::TransferDst");
        }
        if (!isRangeWithin(srcRecord->info.size, region.srcOffset, region.size)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "copyBuffer region exceeds source buffer bounds");
        }
        if (!isRangeWithin(dstRecord->info.size, region.dstOffset, region.size)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "copyBuffer region exceeds destination buffer bounds");
        }
        if (region.size == 0u) {
            return {};
        }
        if (srcBuffer == dstBuffer) {
            const uint64_t srcEnd = region.srcOffset + region.size;
            const uint64_t dstEnd = region.dstOffset + region.size;
            if (region.srcOffset < dstEnd && region.dstOffset < srcEnd) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "copyBuffer regions must not overlap when source and destination are the same buffer");
            }
        }

        const VkBufferCopy vkRegion{
            .srcOffset = static_cast<VkDeviceSize>(region.srcOffset),
            .dstOffset = static_cast<VkDeviceSize>(region.dstOffset),
            .size      = static_cast<VkDeviceSize>(region.size)
        };

        deviceState->dispatch.cmdCopyBuffer(
            static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
            detail::uint64ToHandle<VkBuffer>(srcRecord->nativeBuffer),
            detail::uint64ToHandle<VkBuffer>(dstRecord->nativeBuffer),
            1u,
            &vkRegion
        );
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> srcStage, aru::base::Flags<PipelineStageFlag> dstStage) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPipelineBarrier2 is not initialized");
        }

        auto*               ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const BufferRecord* record      = ownerDevice->bufferPool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }

        VkBufferMemoryBarrier2 barrier{};
        barrier.sType               = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
        barrier.srcStageMask        = detail::toVkPipelineStageFlags2(srcStage.bits());
        barrier.srcAccessMask       = accessMaskForStages(srcStage, false);
        barrier.dstStageMask        = detail::toVkPipelineStageFlags2(dstStage.bits());
        barrier.dstAccessMask       = accessMaskForStages(dstStage, true);
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer              = detail::uint64ToHandle<VkBuffer>(record->nativeBuffer);
        barrier.offset              = 0u;
        barrier.size                = VK_WHOLE_SIZE;

        VkDependencyInfo dependencyInfo{};
        dependencyInfo.sType                    = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependencyInfo.bufferMemoryBarrierCount = 1u;
        dependencyInfo.pBufferMemoryBarriers    = &barrier;

        deviceState->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &dependencyInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::beginSwapchainRendering(const handle::Swapchain& swapchain, uint32_t imageIndex, const ColorAttachmentDesc& colorAttachment) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain handle is not valid");
        }
        if (swapchain.baseSwapchain.ownerDeviceState != baseBuffer.ownerDeviceState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* deviceState    = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(swapchain.baseSwapchain.nativeState);
        if (deviceState->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdBeginRendering is not resolved");
        }
        if (imageIndex >= swapchainState->imageViews.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image view index is out of range");
        }

        VkRenderingAttachmentInfo attachmentInfo{};
        attachmentInfo.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachmentInfo.imageView   = swapchainState->imageViews[imageIndex];
        attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        attachmentInfo.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(colorAttachment.loadOp));
        attachmentInfo.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(colorAttachment.storeOp));

        attachmentInfo.clearValue.color.float32[0] = colorAttachment.clearColor.r;
        attachmentInfo.clearValue.color.float32[1] = colorAttachment.clearColor.g;
        attachmentInfo.clearValue.color.float32[2] = colorAttachment.clearColor.b;
        attachmentInfo.clearValue.color.float32[3] = colorAttachment.clearColor.a;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea.offset    = VkOffset2D{0, 0};
        renderingInfo.renderArea.extent    = swapchainState->extent;
        renderingInfo.layerCount           = 1u;
        renderingInfo.viewMask             = 0u;
        renderingInfo.colorAttachmentCount = 1u;
        renderingInfo.pColorAttachments    = &attachmentInfo;

        deviceState->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &renderingInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::beginSwapchainRendering(
        const handle::Swapchain&   swapchain,
        uint32_t                   imageIndex,
        const ColorAttachmentDesc& colorAttachment,
        ImageHandle                depthTarget,
        const DepthAttachmentDesc& depthAttachment
    ) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain handle is not valid");
        }
        if (swapchain.baseSwapchain.ownerDeviceState != baseBuffer.ownerDeviceState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* deviceState    = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(swapchain.baseSwapchain.nativeState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }
        if (imageIndex >= swapchainState->imageViews.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image view index is out of range");
        }

        auto*                     ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const ImageRecord*        depthRecord = ownerDevice->imagePool.get(depthTarget);
        VkRenderingAttachmentInfo depthInfo{};
        bool                      hasStencil  = false;
        auto                      depthResult = buildDepthAttachmentInfo(depthRecord, depthAttachment, swapchainState->extent, depthInfo, hasStencil);
        if (!depthResult) {
            return depthResult;
        }

        VkRenderingAttachmentInfo attachmentInfo{};
        attachmentInfo.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachmentInfo.imageView   = swapchainState->imageViews[imageIndex];
        attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        attachmentInfo.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(colorAttachment.loadOp));
        attachmentInfo.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(colorAttachment.storeOp));

        attachmentInfo.clearValue.color.float32[0] = colorAttachment.clearColor.r;
        attachmentInfo.clearValue.color.float32[1] = colorAttachment.clearColor.g;
        attachmentInfo.clearValue.color.float32[2] = colorAttachment.clearColor.b;
        attachmentInfo.clearValue.color.float32[3] = colorAttachment.clearColor.a;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea.offset    = VkOffset2D{0, 0};
        renderingInfo.renderArea.extent    = swapchainState->extent;
        renderingInfo.layerCount           = 1u;
        renderingInfo.viewMask             = 0u;
        renderingInfo.colorAttachmentCount = 1u;
        renderingInfo.pColorAttachments    = &attachmentInfo;
        renderingInfo.pDepthAttachment     = &depthInfo;
        renderingInfo.pStencilAttachment   = hasStencil ? &depthInfo : nullptr;

        deviceState->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &renderingInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::beginRendering(ImageHandle colorTarget, const ColorAttachmentDesc& colorAttachment) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }

        auto*              ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const ImageRecord* record      = ownerDevice->imagePool.get(colorTarget);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Color target image handle is invalid or expired");
        }
        if (!record->info.usage.has(ImageUsageFlag::ColorAttachment)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Color target image must be created with ImageUsageFlag::ColorAttachment");
        }
        if (record->nativeView == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Color target image does not have a valid image view");
        }

        VkRenderingAttachmentInfo attachmentInfo{};
        attachmentInfo.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachmentInfo.imageView   = detail::uint64ToHandle<VkImageView>(record->nativeView);
        attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        attachmentInfo.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(colorAttachment.loadOp));
        attachmentInfo.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(colorAttachment.storeOp));

        attachmentInfo.clearValue.color.float32[0] = colorAttachment.clearColor.r;
        attachmentInfo.clearValue.color.float32[1] = colorAttachment.clearColor.g;
        attachmentInfo.clearValue.color.float32[2] = colorAttachment.clearColor.b;
        attachmentInfo.clearValue.color.float32[3] = colorAttachment.clearColor.a;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea.offset    = VkOffset2D{0, 0};
        renderingInfo.renderArea.extent    = VkExtent2D{record->info.extent.width, record->info.extent.height};
        renderingInfo.layerCount           = 1u;
        renderingInfo.viewMask             = 0u;
        renderingInfo.colorAttachmentCount = 1u;
        renderingInfo.pColorAttachments    = &attachmentInfo;

        deviceState->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &renderingInfo);
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::beginRendering(
        ImageHandle                colorTarget,
        const ColorAttachmentDesc& colorAttachment,
        ImageHandle                depthTarget,
        const DepthAttachmentDesc& depthAttachment
    ) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }

        auto*              ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const ImageRecord* record      = ownerDevice->imagePool.get(colorTarget);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Color target image handle is invalid or expired");
        }
        if (!record->info.usage.has(ImageUsageFlag::ColorAttachment)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Color target image must be created with ImageUsageFlag::ColorAttachment");
        }
        if (record->nativeView == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Color target image does not have a valid image view");
        }

        const VkExtent2D          colorExtent{record->info.extent.width, record->info.extent.height};
        const ImageRecord*        depthRecord = ownerDevice->imagePool.get(depthTarget);
        VkRenderingAttachmentInfo depthInfo{};
        bool                      hasStencil  = false;
        auto                      depthResult = buildDepthAttachmentInfo(depthRecord, depthAttachment, colorExtent, depthInfo, hasStencil);
        if (!depthResult) {
            return depthResult;
        }

        VkRenderingAttachmentInfo attachmentInfo{};
        attachmentInfo.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachmentInfo.imageView   = detail::uint64ToHandle<VkImageView>(record->nativeView);
        attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        attachmentInfo.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(colorAttachment.loadOp));
        attachmentInfo.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(colorAttachment.storeOp));

        attachmentInfo.clearValue.color.float32[0] = colorAttachment.clearColor.r;
        attachmentInfo.clearValue.color.float32[1] = colorAttachment.clearColor.g;
        attachmentInfo.clearValue.color.float32[2] = colorAttachment.clearColor.b;
        attachmentInfo.clearValue.color.float32[3] = colorAttachment.clearColor.a;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea.offset    = VkOffset2D{0, 0};
        renderingInfo.renderArea.extent    = colorExtent;
        renderingInfo.layerCount           = 1u;
        renderingInfo.viewMask             = 0u;
        renderingInfo.colorAttachmentCount = 1u;
        renderingInfo.pColorAttachments    = &attachmentInfo;
        renderingInfo.pDepthAttachment     = &depthInfo;
        renderingInfo.pStencilAttachment   = hasStencil ? &depthInfo : nullptr;

        deviceState->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), &renderingInfo);
        return {};
    }

    void handle::CommandBuffer::endRendering() const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.cmdEndRendering != nullptr) {
            state->dispatch.cmdEndRendering(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle));
        }
    }

    void handle::CommandBuffer::setViewport(const Viewport& viewport) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.cmdSetViewport == nullptr) {
            return;
        }

        const VkViewport vkViewport{
            .x        = viewport.x,
            .y        = viewport.y,
            .width    = viewport.width,
            .height   = viewport.height,
            .minDepth = viewport.minDepth,
            .maxDepth = viewport.maxDepth
        };
        state->dispatch.cmdSetViewport(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), 0u, 1u, &vkViewport);
    }

    void handle::CommandBuffer::setScissor(const Rect2D& scissor) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.cmdSetScissor == nullptr) {
            return;
        }

        const VkRect2D vkScissor{
            .offset = VkOffset2D{scissor.x, scissor.y},
            .extent = VkExtent2D{scissor.width, scissor.height}
        };
        state->dispatch.cmdSetScissor(static_cast<VkCommandBuffer>(baseBuffer.nativeHandle), 0u, 1u, &vkScissor);
    }

    aru::base::Result<void> handle::CommandBuffer::bindGraphicsPipeline(PipelineHandle pipeline) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdBindPipeline == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBindPipeline is not initialized");
        }

        auto*                 ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const PipelineRecord* record      = ownerDevice->pipelinePool.get(pipeline);
        if (record == nullptr || record->nativePipeline == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }

        deviceState->dispatch.cmdBindPipeline(
            static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            detail::uint64ToHandle<VkPipeline>(record->nativePipeline)
        );
        if (record->usesBindlessTextures) {
            if (deviceState->bindlessSet == VK_NULL_HANDLE || deviceState->dispatch.cmdBindDescriptorSets == nullptr || record->nativeLayout == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set or vkCmdBindDescriptorSets is not initialized");
            }
            deviceState->dispatch.cmdBindDescriptorSets(
                static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                detail::uint64ToHandle<VkPipelineLayout>(record->nativeLayout),
                0u,
                1u,
                &deviceState->bindlessSet,
                0u,
                nullptr
            );
        }
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdPushConstants == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPushConstants is not initialized");
        }

        auto*                 ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const PipelineRecord* record      = ownerDevice->pipelinePool.get(pipeline);
        if (record == nullptr || record->nativeLayout == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }

        if (stages.empty() || (stages.bits() & ~validShaderStageMask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant stages must be valid and non-empty");
        }
        if (data.empty() || (data.size() % 4u) != 0u || (offset % 4u) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant data must be non-empty and offset/size must be 4-byte aligned");
        }
        if (offset > record->maxPushConstantSize || data.size() > static_cast<size_t>(record->maxPushConstantSize - offset)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Push constant range exceeds pipeline push constant size");
        }
        if ((stages.bits() & ~record->pushConstantStageMask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant stages are not declared on the pipeline layout");
        }

        deviceState->dispatch.cmdPushConstants(
            static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
            detail::uint64ToHandle<VkPipelineLayout>(record->nativeLayout),
            detail::toVkShaderStageFlags(stages.bits()),
            offset,
            static_cast<uint32_t>(data.size()),
            data.data()
        );
        return {};
    }

    aru::base::Result<void> handle::CommandBuffer::bindIndexBuffer(BufferHandle buffer, uint64_t offset, IndexType indexType) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer handle is not valid");
        }

        auto* deviceState = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (deviceState->ownerDevicePtr == nullptr || deviceState->dispatch.cmdBindIndexBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBindIndexBuffer is not initialized");
        }

        auto*               ownerDevice = static_cast<aru::graphics::Device*>(deviceState->ownerDevicePtr);
        const BufferRecord* record      = ownerDevice->bufferPool.get(buffer);
        if (record == nullptr || record->nativeBuffer == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Index buffer handle is invalid or expired");
        }
        if (!record->info.usage.has(BufferUsageFlag::Index)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer must be created with BufferUsageFlag::Index");
        }

        uint64_t alignment = 0u;
        if (indexType == IndexType::Uint16) {
            alignment = 2u;
        }
        else if (indexType == IndexType::Uint32) {
            alignment = 4u;
        }
        else {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Unsupported index type");
        }

        if ((offset % alignment) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Index buffer offset is not aligned to the index element size");
        }
        if (offset >= record->info.size) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Index buffer offset exceeds buffer bounds");
        }

        deviceState->dispatch.cmdBindIndexBuffer(
            static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
            detail::uint64ToHandle<VkBuffer>(record->nativeBuffer),
            static_cast<VkDeviceSize>(offset),
            detail::toVkIndexType(static_cast<uint32_t>(indexType))
        );
        return {};
    }

    void handle::CommandBuffer::draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.cmdDraw != nullptr) {
            state->dispatch.cmdDraw(
                static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
                vertexCount,
                instanceCount,
                firstVertex,
                firstInstance
            );
        }
    }

    void handle::CommandBuffer::drawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(baseBuffer.ownerDeviceState);
        if (state->dispatch.cmdDrawIndexed != nullptr) {
            state->dispatch.cmdDrawIndexed(
                static_cast<VkCommandBuffer>(baseBuffer.nativeHandle),
                indexCount,
                instanceCount,
                firstIndex,
                vertexOffset,
                firstInstance
            );
        }
    }

    handle::CommandPool::CommandPool(aru::graphics::CommandPool& target) noexcept
        : basePool{target} {}

    uint32_t handle::CommandPool::id() const noexcept {
        return basePool.id;
    }

    bool handle::CommandPool::isValid() const noexcept {
        return (basePool.nativeHandle != 0u) && (basePool.ownerDeviceState != nullptr);
    }

    uint32_t handle::CommandPool::queueFamilyIndex() const noexcept {
        return basePool.queueFamilyIndex;
    }

    aru::base::Result<void> handle::CommandPool::reset() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandPool handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(basePool.ownerDeviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.resetCommandPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkResetCommandPool is not resolved");
        }

        const VkResult result = state->dispatch.resetCommandPool(
            state->device,
            detail::uint64ToHandle<VkCommandPool>(basePool.nativeHandle),
            0u
        );
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkResetCommandPool failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<handle::CommandBuffer> handle::CommandPool::allocateCommandBuffer() {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandPool handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(basePool.ownerDeviceState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.allocateCommandBuffers == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkAllocateCommandBuffers is not resolved");
        }

        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool        = detail::uint64ToHandle<VkCommandPool>(basePool.nativeHandle);
        allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1u;

        VkCommandBuffer vkCommandBuffer = VK_NULL_HANDLE;
        const VkResult  result          = state->dispatch.allocateCommandBuffers(state->device, &allocInfo, &vkCommandBuffer);
        if (result != VK_SUCCESS || vkCommandBuffer == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateCommandBuffers failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        CommandBufferOwner bufferOwner = aru::base::adoptOwner(new aru::graphics::CommandBuffer(
            static_cast<void*>(vkCommandBuffer),
            basePool.ownerDeviceState
        ));
        basePool.commandBuffers.push_back(std::move(bufferOwner));

        return handle::CommandBuffer{*basePool.commandBuffers.back()};
    }

    size_t handle::CommandPool::commandBufferCount() const noexcept {
        return basePool.commandBuffers.size();
    }

    aru::base::Result<handle::CommandPool> handle::Device::createCommandPool(const CommandPoolDesc& desc) {
        if (baseDevice.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseDevice.nativeState);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createCommandPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateCommandPool is not resolved");
        }

        const uint32_t familyIndex = (desc.queueFamilyIndex == aru::base::invalidIndex) ? baseDevice.adapterInfo.graphicsQueueFamily : desc.queueFamilyIndex;
        if (familyIndex == aru::base::invalidIndex) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Command pool queue family index is invalid");
        }

        VkCommandPoolCreateInfo createInfo{};
        createInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        createInfo.flags            = toVkCommandPoolFlags(desc.flags);
        createInfo.queueFamilyIndex = familyIndex;

        VkCommandPool  vkPool = VK_NULL_HANDLE;
        const VkResult result = state->dispatch.createCommandPool(state->device, &createInfo, nullptr, &vkPool);
        if (result != VK_SUCCESS || vkPool == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateCommandPool failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const uint32_t   poolId    = baseDevice.nextCommandPoolId;
        CommandPoolOwner poolOwner = aru::base::adoptOwner(new aru::graphics::CommandPool(
            poolId,
            detail::handleToUint64(vkPool),
            baseDevice.nativeState,
            familyIndex
        ));

        ++baseDevice.nextCommandPoolId;
        baseDevice.commandPools.push_back(std::move(poolOwner));

        return handle::CommandPool{*baseDevice.commandPools.back()};
    }

    bool handle::Device::destroyCommandPool(uint32_t poolId) noexcept {
        for (size_t i = 0u; i < baseDevice.commandPools.size(); ++i) {
            if (baseDevice.commandPools[i]->id == poolId) {
                baseDevice.commandPools.erase(baseDevice.commandPools.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    size_t handle::Device::commandPoolCount() const noexcept {
        return baseDevice.commandPools.size();
    }
}
