module;
#include "vulkan_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

module aru.core;

import :base.Types;
import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Swapchain;
import :graphics.Buffer;
import :graphics.Image;
import :graphics.Pipeline;
import :graphics.Query;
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

        inline constexpr auto valid_shader_stage_mask = uint32_t{0x00000007u};

        [[nodiscard]] VkCommandPoolCreateFlags toVkCommandPoolFlags(aru::base::Flags<CommandPoolFlag> flags) noexcept {
            auto vk_flags = VkCommandPoolCreateFlags{0u};
            if (flags.has(CommandPoolFlag::Transient)) {
                vk_flags |= VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            }
            if (flags.has(CommandPoolFlag::ResetCommandBuffer)) {
                vk_flags |= VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            }
            return vk_flags;
        }

        [[nodiscard]] constexpr bool isRangeWithin(uint64_t total_size, uint64_t offset, uint64_t length) noexcept {
            return (offset <= total_size) && (length <= (total_size - offset));
        }

        [[nodiscard]] aru::base::Result<void> buildDepthAttachmentInfo(
            const ImageRecord*         depth_record,
            const DepthAttachmentDesc& depth_attachment,
            VkExtent2D                 color_extent,
            VkRenderingAttachmentInfo& out_depth_info,
            bool&                      out_has_stencil
        ) {
            if (depth_record == nullptr) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Depth target image handle is invalid or expired");
            }
            if (!isDepthFormat(depth_record->info.format)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target image must use a depth format");
            }
            if (!depth_record->info.usage.has(ImageUsageFlag::DepthStencilAttachment)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target image must be created with ImageUsageFlag::DepthStencilAttachment");
            }
            if (depth_record->native_view == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Depth target image does not have a valid image view");
            }
            if (depth_record->info.extent.width != color_extent.width || depth_record->info.extent.height != color_extent.height) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Depth target extent must match color target extent");
            }

            out_depth_info                         = VkRenderingAttachmentInfo{};
            out_depth_info.sType                   = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            out_depth_info.imageView               = detail::uint64ToHandle<VkImageView>(depth_record->native_view);
            out_depth_info.imageLayout             = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            out_depth_info.resolveMode             = VK_RESOLVE_MODE_NONE;
            out_depth_info.loadOp                  = detail::toVkLoadOp(static_cast<uint32_t>(depth_attachment.load_op));
            out_depth_info.storeOp                 = detail::toVkStoreOp(static_cast<uint32_t>(depth_attachment.store_op));
            out_depth_info.clearValue.depthStencil = VkClearDepthStencilValue{
                .depth   = depth_attachment.clear_value.depth,
                .stencil = depth_attachment.clear_value.stencil
            };
            out_has_stencil = isStencilFormat(depth_record->info.format);
            return {};
        }

        [[nodiscard]] constexpr VkAccessFlags2 accessMaskForStages(aru::base::Flags<PipelineStageFlag> stages, bool is_destination) noexcept {
            auto access = VkAccessFlags2{VK_ACCESS_2_NONE};
            if (stages.has(PipelineStageFlag::AllCommands)) {
                access |= VK_ACCESS_2_MEMORY_WRITE_BIT;
                if (is_destination) {
                    access |= VK_ACCESS_2_MEMORY_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::Transfer)) {
                access |= VK_ACCESS_2_TRANSFER_WRITE_BIT;
                if (is_destination) {
                    access |= VK_ACCESS_2_TRANSFER_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::Host)) {
                access |= VK_ACCESS_2_HOST_WRITE_BIT;
                if (is_destination) {
                    access |= VK_ACCESS_2_HOST_READ_BIT;
                }
            }
            if (stages.has(PipelineStageFlag::ColorAttachmentOutput)) {
                access |= VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
                if (is_destination) {
                    access |= VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
                }
            }
            if (is_destination && (stages.has(PipelineStageFlag::VertexShader) || stages.has(PipelineStageFlag::FragmentShader))) {
                access |= VK_ACCESS_2_SHADER_READ_BIT;
            }
            return access;
        }
    }

    void CommandInternal::detachCommandBuffer(CommandPool& pool, CommandBuffer* buffer) noexcept {
        std::erase(pool.command_buffers, buffer);
    }

    CommandBuffer::CommandBuffer(void* raw_handle, CommandPool* pool_ptr, void* device_state) noexcept
        : native_handle{raw_handle},
          owner_pool{pool_ptr},
          owner_device_state{device_state} {}

    CommandBuffer::~CommandBuffer() noexcept {
        if (owner_pool != nullptr) {
            CommandInternal::detachCommandBuffer(*owner_pool, this);
            owner_pool = nullptr;
        }
        native_handle      = nullptr;
        owner_device_state = nullptr;
    }

    CommandPool::CommandPool(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state, uint32_t family_index) noexcept
        : pool_id{id_value},
          native_handle{raw_handle},
          owner_device{owner},
          owner_device_state{device_state},
          queue_family_index{family_index} {}

    void CommandPool::teardownResources() noexcept {
        for (auto* buffer : command_buffers) {
            if (buffer != nullptr) {
                buffer->owner_pool         = nullptr;
                buffer->native_handle      = nullptr;
                buffer->owner_device_state = nullptr;
            }
        }
        command_buffers.clear();

        if (native_handle != 0u && owner_device_state != nullptr) {
            auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
            if (state->device != VK_NULL_HANDLE && state->dispatch.destroyCommandPool != nullptr) {
                state->dispatch.destroyCommandPool(state->device, detail::uint64ToHandle<VkCommandPool>(native_handle), nullptr);
            }
            native_handle = 0u;
        }
        owner_device_state = nullptr;
    }

    CommandPool::~CommandPool() noexcept {
        teardownResources();
        if (owner_device != nullptr) {
            DeviceInternal::detachCommandPool(*owner_device, this);
            owner_device = nullptr;
        }
    }

    bool CommandBuffer::isValid() const noexcept {
        return (native_handle != nullptr) && (owner_device_state != nullptr);
    }

    aru::base::Result<void> CommandBuffer::reset() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.resetCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkResetCommandBuffer is not resolved");
        }

        const auto result = state->dispatch.resetCommandBuffer(static_cast<VkCommandBuffer>(native_handle), 0u);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkResetCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> CommandBuffer::begin(aru::base::Flags<CommandBufferUsageFlag> usage) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.beginCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkBeginCommandBuffer is not resolved");
        }

        auto begin_info  = VkCommandBufferBeginInfo{};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        if (usage.has(CommandBufferUsageFlag::OneTimeSubmit)) {
            begin_info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        }

        const auto result = state->dispatch.beginCommandBuffer(static_cast<VkCommandBuffer>(native_handle), &begin_info);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkBeginCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> CommandBuffer::end() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.endCommandBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkEndCommandBuffer is not resolved");
        }

        const auto result = state->dispatch.endCommandBuffer(static_cast<VkCommandBuffer>(native_handle));
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEndCommandBuffer failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<void> CommandBuffer::transitionSwapchainImage(const Swapchain& swapchain, uint32_t image_index, ImageLayout old_layout, ImageLayout new_layout) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain is not valid");
        }
        if (swapchain.owner_device_state != owner_device_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* device_state    = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(swapchain.native_state);
        if (device_state->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdPipelineBarrier2 is not resolved");
        }
        if (image_index >= swapchain_state->images.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image index is out of range");
        }

        auto src_stage  = VkPipelineStageFlags2{VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        auto src_access = VkAccessFlags2{VK_ACCESS_2_MEMORY_WRITE_BIT};
        auto dst_stage  = VkPipelineStageFlags2{VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        auto dst_access = VkAccessFlags2{VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};

        if (old_layout == ImageLayout::Undefined && new_layout == ImageLayout::ColorAttachment) {
            src_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            src_access = VK_ACCESS_2_NONE;
            dst_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (old_layout == ImageLayout::ColorAttachment && new_layout == ImageLayout::PresentSrc) {
            src_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            src_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_NONE;
            dst_access = VK_ACCESS_2_NONE;
        }

        auto barrier                            = VkImageMemoryBarrier2{};
        barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask                    = src_stage;
        barrier.srcAccessMask                   = src_access;
        barrier.dstStageMask                    = dst_stage;
        barrier.dstAccessMask                   = dst_access;
        barrier.oldLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(old_layout));
        barrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(new_layout));
        barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.image                           = swapchain_state->images[image_index];
        barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier.subresourceRange.baseMipLevel   = 0u;
        barrier.subresourceRange.levelCount     = 1u;
        barrier.subresourceRange.baseArrayLayer = 0u;
        barrier.subresourceRange.layerCount     = 1u;

        auto dependency_info                    = VkDependencyInfo{};
        dependency_info.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependency_info.imageMemoryBarrierCount = 1u;
        dependency_info.pImageMemoryBarriers    = &barrier;

        device_state->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(native_handle), &dependency_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::transitionImage(ImageHandle image, ImageLayout old_layout, ImageLayout new_layout) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPipelineBarrier2 is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->image_pool.get(image);
        if (record == nullptr || record->native_image == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Image handle is invalid or expired");
        }
        if (new_layout == ImageLayout::Undefined) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Target image layout must not be ImageLayout::Undefined");
        }

        auto src_stage  = VkPipelineStageFlags2{VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        auto src_access = VkAccessFlags2{VK_ACCESS_2_MEMORY_WRITE_BIT};
        auto dst_stage  = VkPipelineStageFlags2{VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        auto dst_access = VkAccessFlags2{VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};

        if (old_layout == ImageLayout::Undefined && new_layout == ImageLayout::ColorAttachment) {
            src_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            src_access = VK_ACCESS_2_NONE;
            dst_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (old_layout == ImageLayout::ShaderReadOnly && new_layout == ImageLayout::ColorAttachment) {
            src_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            src_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            dst_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        }
        else if (old_layout == ImageLayout::ColorAttachment && new_layout == ImageLayout::ShaderReadOnly) {
            src_stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            src_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (old_layout == ImageLayout::Undefined && new_layout == ImageLayout::TransferDst) {
            src_stage  = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            src_access = VK_ACCESS_2_NONE;
            dst_stage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            dst_access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        }
        else if (old_layout == ImageLayout::TransferDst && new_layout == ImageLayout::ShaderReadOnly) {
            src_stage  = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            src_access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (old_layout == ImageLayout::Undefined && new_layout == ImageLayout::DepthStencilAttachment) {
            src_stage  = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            src_access = VK_ACCESS_2_NONE;
            dst_stage  = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dst_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }
        else if (old_layout == ImageLayout::DepthStencilAttachment && new_layout == ImageLayout::ShaderReadOnly) {
            src_stage  = VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            src_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            dst_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        }
        else if (old_layout == ImageLayout::ShaderReadOnly && new_layout == ImageLayout::DepthStencilAttachment) {
            src_stage  = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            src_access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            dst_stage  = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dst_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        }

        const auto is_depth = isDepthFormat(record->info.format);

        auto barrier                            = VkImageMemoryBarrier2{};
        barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask                    = src_stage;
        barrier.srcAccessMask                   = src_access;
        barrier.dstStageMask                    = dst_stage;
        barrier.dstAccessMask                   = dst_access;
        barrier.oldLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(old_layout));
        barrier.newLayout                       = detail::toVkImageLayout(static_cast<uint32_t>(new_layout));
        barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.image                           = detail::uint64ToHandle<VkImage>(record->native_image);
        barrier.subresourceRange.aspectMask     = is_depth
            ? detail::depthStencilAspectMask(static_cast<uint32_t>(record->info.format), true)
            : static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_COLOR_BIT);
        barrier.subresourceRange.baseMipLevel   = 0u;
        barrier.subresourceRange.levelCount     = 1u;
        barrier.subresourceRange.baseArrayLayer = 0u;
        barrier.subresourceRange.layerCount     = 1u;

        auto dependency_info                    = VkDependencyInfo{};
        dependency_info.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependency_info.imageMemoryBarrierCount = 1u;
        dependency_info.pImageMemoryBarriers    = &barrier;

        device_state->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(native_handle), &dependency_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::copyBuffer(BufferHandle src_buffer, BufferHandle dst_buffer, const BufferCopyRegion& region) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdCopyBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdCopyBuffer is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* src_record   = owner_device->buffer_pool.get(src_buffer);
        if (src_record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Source buffer handle is invalid or expired");
        }
        const auto* dst_record = owner_device->buffer_pool.get(dst_buffer);
        if (dst_record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Destination buffer handle is invalid or expired");
        }
        if (!src_record->info.usage.has(BufferUsageFlag::TransferSrc)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Source buffer must be created with BufferUsageFlag::TransferSrc");
        }
        if (!dst_record->info.usage.has(BufferUsageFlag::TransferDst)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Destination buffer must be created with BufferUsageFlag::TransferDst");
        }
        if (!isRangeWithin(src_record->info.size, region.src_offset, region.size)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "copyBuffer region exceeds source buffer bounds");
        }
        if (!isRangeWithin(dst_record->info.size, region.dst_offset, region.size)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "copyBuffer region exceeds destination buffer bounds");
        }
        if (region.size == 0u) {
            return {};
        }
        if (src_buffer == dst_buffer) {
            const auto src_end = region.src_offset + region.size;
            const auto dst_end = region.dst_offset + region.size;
            if (region.src_offset < dst_end && region.dst_offset < src_end) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "copyBuffer regions must not overlap when source and destination are the same buffer");
            }
        }

        const auto vk_region = VkBufferCopy{
            .srcOffset = static_cast<VkDeviceSize>(region.src_offset),
            .dstOffset = static_cast<VkDeviceSize>(region.dst_offset),
            .size      = static_cast<VkDeviceSize>(region.size)
        };

        device_state->dispatch.cmdCopyBuffer(
            static_cast<VkCommandBuffer>(native_handle),
            detail::uint64ToHandle<VkBuffer>(src_record->native_buffer),
            detail::uint64ToHandle<VkBuffer>(dst_record->native_buffer),
            1u,
            &vk_region
        );
        return {};
    }

    aru::base::Result<void> CommandBuffer::bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> src_stage, aru::base::Flags<PipelineStageFlag> dst_stage) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdPipelineBarrier2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPipelineBarrier2 is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->buffer_pool.get(buffer);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Buffer handle is invalid or expired");
        }

        auto barrier                = VkBufferMemoryBarrier2{};
        barrier.sType               = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
        barrier.srcStageMask        = detail::toVkPipelineStageFlags2(src_stage.bits());
        barrier.srcAccessMask       = accessMaskForStages(src_stage, false);
        barrier.dstStageMask        = detail::toVkPipelineStageFlags2(dst_stage.bits());
        barrier.dstAccessMask       = accessMaskForStages(dst_stage, true);
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer              = detail::uint64ToHandle<VkBuffer>(record->native_buffer);
        barrier.offset              = 0u;
        barrier.size                = VK_WHOLE_SIZE;

        auto dependency_info                     = VkDependencyInfo{};
        dependency_info.sType                    = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependency_info.bufferMemoryBarrierCount = 1u;
        dependency_info.pBufferMemoryBarriers    = &barrier;

        device_state->dispatch.cmdPipelineBarrier2(static_cast<VkCommandBuffer>(native_handle), &dependency_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::beginSwapchainRendering(const Swapchain& swapchain, uint32_t image_index, const ColorAttachmentDesc& color_attachment) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain is not valid");
        }
        if (swapchain.owner_device_state != owner_device_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* device_state    = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(swapchain.native_state);
        if (device_state->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdBeginRendering is not resolved");
        }
        if (image_index >= swapchain_state->imageViews.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image view index is out of range");
        }

        auto attachment_info        = VkRenderingAttachmentInfo{};
        attachment_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment_info.imageView   = swapchain_state->imageViews[image_index];
        attachment_info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment_info.resolveMode = VK_RESOLVE_MODE_NONE;
        attachment_info.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(color_attachment.load_op));
        attachment_info.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(color_attachment.store_op));

        attachment_info.clearValue.color.float32[0] = color_attachment.clear_color.r;
        attachment_info.clearValue.color.float32[1] = color_attachment.clear_color.g;
        attachment_info.clearValue.color.float32[2] = color_attachment.clear_color.b;
        attachment_info.clearValue.color.float32[3] = color_attachment.clear_color.a;

        auto rendering_info                 = VkRenderingInfo{};
        rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering_info.renderArea.offset    = VkOffset2D{0, 0};
        rendering_info.renderArea.extent    = swapchain_state->extent;
        rendering_info.layerCount           = 1u;
        rendering_info.viewMask             = 0u;
        rendering_info.colorAttachmentCount = 1u;
        rendering_info.pColorAttachments    = &attachment_info;

        device_state->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(native_handle), &rendering_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::beginSwapchainRendering(
        const Swapchain&           swapchain,
        uint32_t                   image_index,
        const ColorAttachmentDesc& color_attachment,
        ImageHandle                depth_target,
        const DepthAttachmentDesc& depth_attachment
    ) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }
        if (!swapchain.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain is not valid");
        }
        if (swapchain.owner_device_state != owner_device_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Swapchain does not belong to the same device as the command buffer");
        }

        auto* device_state    = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(swapchain.native_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }
        if (image_index >= swapchain_state->imageViews.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Swapchain image view index is out of range");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* depth_record = owner_device->image_pool.get(depth_target);
        auto        depth_info   = VkRenderingAttachmentInfo{};
        auto        has_stencil  = bool{false};
        const auto  depth_result = buildDepthAttachmentInfo(depth_record, depth_attachment, swapchain_state->extent, depth_info, has_stencil);
        if (!depth_result) {
            return depth_result;
        }

        auto attachment_info        = VkRenderingAttachmentInfo{};
        attachment_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment_info.imageView   = swapchain_state->imageViews[image_index];
        attachment_info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment_info.resolveMode = VK_RESOLVE_MODE_NONE;
        attachment_info.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(color_attachment.load_op));
        attachment_info.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(color_attachment.store_op));

        attachment_info.clearValue.color.float32[0] = color_attachment.clear_color.r;
        attachment_info.clearValue.color.float32[1] = color_attachment.clear_color.g;
        attachment_info.clearValue.color.float32[2] = color_attachment.clear_color.b;
        attachment_info.clearValue.color.float32[3] = color_attachment.clear_color.a;

        auto rendering_info                 = VkRenderingInfo{};
        rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering_info.renderArea.offset    = VkOffset2D{0, 0};
        rendering_info.renderArea.extent    = swapchain_state->extent;
        rendering_info.layerCount           = 1u;
        rendering_info.viewMask             = 0u;
        rendering_info.colorAttachmentCount = 1u;
        rendering_info.pColorAttachments    = &attachment_info;
        rendering_info.pDepthAttachment     = &depth_info;
        rendering_info.pStencilAttachment   = has_stencil ? &depth_info : nullptr;

        device_state->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(native_handle), &rendering_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::beginRendering(ImageHandle color_target, const ColorAttachmentDesc& color_attachment) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->image_pool.get(color_target);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Color target image handle is invalid or expired");
        }
        if (!record->info.usage.has(ImageUsageFlag::ColorAttachment)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Color target image must be created with ImageUsageFlag::ColorAttachment");
        }
        if (record->native_view == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Color target image does not have a valid image view");
        }

        auto attachment_info        = VkRenderingAttachmentInfo{};
        attachment_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment_info.imageView   = detail::uint64ToHandle<VkImageView>(record->native_view);
        attachment_info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment_info.resolveMode = VK_RESOLVE_MODE_NONE;
        attachment_info.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(color_attachment.load_op));
        attachment_info.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(color_attachment.store_op));

        attachment_info.clearValue.color.float32[0] = color_attachment.clear_color.r;
        attachment_info.clearValue.color.float32[1] = color_attachment.clear_color.g;
        attachment_info.clearValue.color.float32[2] = color_attachment.clear_color.b;
        attachment_info.clearValue.color.float32[3] = color_attachment.clear_color.a;

        auto rendering_info                 = VkRenderingInfo{};
        rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering_info.renderArea.offset    = VkOffset2D{0, 0};
        rendering_info.renderArea.extent    = VkExtent2D{record->info.extent.width, record->info.extent.height};
        rendering_info.layerCount           = 1u;
        rendering_info.viewMask             = 0u;
        rendering_info.colorAttachmentCount = 1u;
        rendering_info.pColorAttachments    = &attachment_info;

        device_state->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(native_handle), &rendering_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::beginRendering(
        ImageHandle                color_target,
        const ColorAttachmentDesc& color_attachment,
        ImageHandle                depth_target,
        const DepthAttachmentDesc& depth_attachment
    ) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->image_pool.get(color_target);
        if (record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Color target image handle is invalid or expired");
        }
        if (!record->info.usage.has(ImageUsageFlag::ColorAttachment)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Color target image must be created with ImageUsageFlag::ColorAttachment");
        }
        if (record->native_view == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Color target image does not have a valid image view");
        }

        const auto  color_extent = VkExtent2D{record->info.extent.width, record->info.extent.height};
        const auto* depth_record = owner_device->image_pool.get(depth_target);
        auto        depth_info   = VkRenderingAttachmentInfo{};
        auto        has_stencil  = bool{false};
        const auto  depth_result = buildDepthAttachmentInfo(depth_record, depth_attachment, color_extent, depth_info, has_stencil);
        if (!depth_result) {
            return depth_result;
        }

        auto attachment_info        = VkRenderingAttachmentInfo{};
        attachment_info.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        attachment_info.imageView   = detail::uint64ToHandle<VkImageView>(record->native_view);
        attachment_info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment_info.resolveMode = VK_RESOLVE_MODE_NONE;
        attachment_info.loadOp      = detail::toVkLoadOp(static_cast<uint32_t>(color_attachment.load_op));
        attachment_info.storeOp     = detail::toVkStoreOp(static_cast<uint32_t>(color_attachment.store_op));

        attachment_info.clearValue.color.float32[0] = color_attachment.clear_color.r;
        attachment_info.clearValue.color.float32[1] = color_attachment.clear_color.g;
        attachment_info.clearValue.color.float32[2] = color_attachment.clear_color.b;
        attachment_info.clearValue.color.float32[3] = color_attachment.clear_color.a;

        auto rendering_info                 = VkRenderingInfo{};
        rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering_info.renderArea.offset    = VkOffset2D{0, 0};
        rendering_info.renderArea.extent    = color_extent;
        rendering_info.layerCount           = 1u;
        rendering_info.viewMask             = 0u;
        rendering_info.colorAttachmentCount = 1u;
        rendering_info.pColorAttachments    = &attachment_info;
        rendering_info.pDepthAttachment     = &depth_info;
        rendering_info.pStencilAttachment   = has_stencil ? &depth_info : nullptr;

        device_state->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(native_handle), &rendering_info);
        return {};
    }

    aru::base::Result<void> CommandBuffer::beginDepthRendering(ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBeginRendering == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBeginRendering is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* depth_record = owner_device->image_pool.get(depth_target);
        if (depth_record == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Depth target image handle is invalid or expired");
        }

        const auto depth_extent = VkExtent2D{depth_record->info.extent.width, depth_record->info.extent.height};
        auto       depth_info   = VkRenderingAttachmentInfo{};
        auto       has_stencil  = bool{false};
        const auto depth_result = buildDepthAttachmentInfo(depth_record, depth_attachment, depth_extent, depth_info, has_stencil);
        if (!depth_result) {
            return depth_result;
        }

        auto rendering_info                 = VkRenderingInfo{};
        rendering_info.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
        rendering_info.renderArea.offset    = VkOffset2D{0, 0};
        rendering_info.renderArea.extent    = depth_extent;
        rendering_info.layerCount           = 1u;
        rendering_info.viewMask             = 0u;
        rendering_info.colorAttachmentCount = 0u;
        rendering_info.pColorAttachments    = nullptr;
        rendering_info.pDepthAttachment     = &depth_info;
        rendering_info.pStencilAttachment   = has_stencil ? &depth_info : nullptr;

        device_state->dispatch.cmdBeginRendering(static_cast<VkCommandBuffer>(native_handle), &rendering_info);
        return {};
    }

    void CommandBuffer::endRendering() const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.cmdEndRendering != nullptr) {
            state->dispatch.cmdEndRendering(static_cast<VkCommandBuffer>(native_handle));
        }
    }

    void CommandBuffer::setViewport(const Viewport& viewport) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.cmdSetViewport == nullptr) {
            return;
        }

        const auto vk_viewport = VkViewport{
            .x        = viewport.x,
            .y        = viewport.y,
            .width    = viewport.width,
            .height   = viewport.height,
            .minDepth = viewport.min_depth,
            .maxDepth = viewport.max_depth
        };
        state->dispatch.cmdSetViewport(static_cast<VkCommandBuffer>(native_handle), 0u, 1u, &vk_viewport);
    }

    void CommandBuffer::setScissor(const Rect2D& scissor) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.cmdSetScissor == nullptr) {
            return;
        }

        const auto vk_scissor = VkRect2D{
            .offset = VkOffset2D{scissor.x, scissor.y},
            .extent = VkExtent2D{scissor.width, scissor.height}
        };
        state->dispatch.cmdSetScissor(static_cast<VkCommandBuffer>(native_handle), 0u, 1u, &vk_scissor);
    }

    aru::base::Result<void> CommandBuffer::bindGraphicsPipeline(PipelineHandle pipeline) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBindPipeline == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBindPipeline is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->pipeline_pool.get(pipeline);
        if (record == nullptr || record->native_pipeline == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }

        device_state->dispatch.cmdBindPipeline(
            static_cast<VkCommandBuffer>(native_handle),
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            detail::uint64ToHandle<VkPipeline>(record->native_pipeline)
        );
        if (record->uses_bindless_textures) {
            if (device_state->bindlessSet == VK_NULL_HANDLE || device_state->dispatch.cmdBindDescriptorSets == nullptr || record->native_layout == 0u) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Global bindless descriptor set or vkCmdBindDescriptorSets is not initialized");
            }
            device_state->dispatch.cmdBindDescriptorSets(
                static_cast<VkCommandBuffer>(native_handle),
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                detail::uint64ToHandle<VkPipelineLayout>(record->native_layout),
                0u,
                1u,
                &device_state->bindlessSet,
                0u,
                nullptr
            );
        }
        return {};
    }

    aru::base::Result<void> CommandBuffer::pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdPushConstants == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdPushConstants is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->pipeline_pool.get(pipeline);
        if (record == nullptr || record->native_layout == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Pipeline handle is invalid or expired");
        }

        if (stages.empty() || (stages.bits() & ~valid_shader_stage_mask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant stages must be valid and non-empty");
        }
        if (data.empty() || (data.size() % 4u) != 0u || (offset % 4u) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant data must be non-empty and offset/size must be 4-byte aligned");
        }
        if (offset > record->max_push_constant_size || data.size() > static_cast<size_t>(record->max_push_constant_size - offset)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Push constant range exceeds pipeline push constant size");
        }
        if ((stages.bits() & ~record->push_constant_stage_mask) != 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Push constant stages are not declared on the pipeline layout");
        }

        device_state->dispatch.cmdPushConstants(
            static_cast<VkCommandBuffer>(native_handle),
            detail::uint64ToHandle<VkPipelineLayout>(record->native_layout),
            detail::toVkShaderStageFlags(stages.bits()),
            offset,
            static_cast<uint32_t>(data.size()),
            data.data()
        );
        return {};
    }

    aru::base::Result<void> CommandBuffer::bindIndexBuffer(BufferHandle buffer, uint64_t offset, IndexType index_type) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }

        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdBindIndexBuffer == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device pointer or vkCmdBindIndexBuffer is not initialized");
        }

        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->buffer_pool.get(buffer);
        if (record == nullptr || record->native_buffer == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "Index buffer handle is invalid or expired");
        }
        if (!record->info.usage.has(BufferUsageFlag::Index)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Buffer must be created with BufferUsageFlag::Index");
        }

        auto alignment = uint64_t{0u};
        if (index_type == IndexType::Uint16) {
            alignment = 2u;
        }
        else if (index_type == IndexType::Uint32) {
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

        device_state->dispatch.cmdBindIndexBuffer(
            static_cast<VkCommandBuffer>(native_handle),
            detail::uint64ToHandle<VkBuffer>(record->native_buffer),
            static_cast<VkDeviceSize>(offset),
            detail::toVkIndexType(static_cast<uint32_t>(index_type))
        );
        return {};
    }

    void CommandBuffer::draw(uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex, uint32_t first_instance) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.cmdDraw != nullptr) {
            state->dispatch.cmdDraw(
                static_cast<VkCommandBuffer>(native_handle),
                vertex_count,
                instance_count,
                first_vertex,
                first_instance
            );
        }
    }

    void CommandBuffer::drawIndexed(uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset, uint32_t first_instance) const noexcept {
        if (!isValid()) {
            return;
        }
        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.cmdDrawIndexed != nullptr) {
            state->dispatch.cmdDrawIndexed(
                static_cast<VkCommandBuffer>(native_handle),
                index_count,
                instance_count,
                first_index,
                vertex_offset,
                first_instance
            );
        }
    }

    aru::base::Result<void> CommandBuffer::resetQueryPool(QueryPoolHandle pool, uint32_t first_query, uint32_t query_count) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }
        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdResetQueryPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdResetQueryPool is not resolved");
        }
        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->query_pool_storage.get(pool);
        if (record == nullptr || record->native_pool == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "QueryPool handle is invalid or expired");
        }
        if (query_count == 0u) {
            return {};
        }
        if (first_query >= record->info.query_count || query_count > (record->info.query_count - first_query)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "resetQueryPool range exceeds pool size");
        }
        device_state->dispatch.cmdResetQueryPool(
            static_cast<VkCommandBuffer>(native_handle),
            detail::uint64ToHandle<VkQueryPool>(record->native_pool),
            first_query,
            query_count
        );
        return {};
    }

    aru::base::Result<void> CommandBuffer::writeTimestamp(QueryPoolHandle pool, uint32_t query_index, PipelineStageFlag stage) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandBuffer is not valid");
        }
        auto* device_state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (device_state->ownerDevicePtr == nullptr || device_state->dispatch.cmdWriteTimestamp2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCmdWriteTimestamp2 is not resolved");
        }
        auto*       owner_device = static_cast<Device*>(device_state->ownerDevicePtr);
        const auto* record       = owner_device->query_pool_storage.get(pool);
        if (record == nullptr || record->native_pool == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidHandle, "QueryPool handle is invalid or expired");
        }
        if (query_index >= record->info.query_count) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "writeTimestamp query index exceeds pool size");
        }
        device_state->dispatch.cmdWriteTimestamp2(
            static_cast<VkCommandBuffer>(native_handle),
            detail::toVkPipelineStageFlags2(static_cast<uint32_t>(stage)),
            detail::uint64ToHandle<VkQueryPool>(record->native_pool),
            query_index
        );
        return {};
    }

    uint32_t CommandPool::id() const noexcept {
        return pool_id;
    }

    bool CommandPool::isValid() const noexcept {
        return (native_handle != 0u) && (owner_device_state != nullptr);
    }

    uint32_t CommandPool::queueFamilyIndex() const noexcept {
        return queue_family_index;
    }

    aru::base::Result<void> CommandPool::reset() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandPool is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.resetCommandPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkResetCommandPool is not resolved");
        }

        const auto result = state->dispatch.resetCommandPool(
            state->device,
            detail::uint64ToHandle<VkCommandPool>(native_handle),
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

    aru::base::Result<CommandBufferHandle> CommandPool::allocateCommandBuffer() {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "CommandPool is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.allocateCommandBuffers == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkAllocateCommandBuffers is not resolved");
        }

        auto alloc_info               = VkCommandBufferAllocateInfo{};
        alloc_info.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        alloc_info.commandPool        = detail::uint64ToHandle<VkCommandPool>(native_handle);
        alloc_info.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc_info.commandBufferCount = 1u;

        auto       vk_command_buffer = VkCommandBuffer{VK_NULL_HANDLE};
        const auto result            = state->dispatch.allocateCommandBuffers(state->device, &alloc_info, &vk_command_buffer);
        if (result != VK_SUCCESS || vk_command_buffer == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkAllocateCommandBuffers failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        auto buffer = aru::base::adoptHandle(new CommandBuffer(
            static_cast<void*>(vk_command_buffer),
            this,
            owner_device_state
        ));
        command_buffers.push_back(buffer.get());

        return buffer;
    }

    size_t CommandPool::commandBufferCount() const noexcept {
        return command_buffers.size();
    }

    aru::base::Result<CommandPoolHandle> Device::createCommandPool(const CommandPoolDesc& desc) {
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Device is not initialized");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(native_state);
        if (state->device == VK_NULL_HANDLE || state->dispatch.createCommandPool == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkCreateCommandPool is not resolved");
        }

        const auto family_index = (desc.queue_family_index == aru::base::invalid_index) ? adapter_info.graphics_queue_family : desc.queue_family_index;
        if (family_index == aru::base::invalid_index) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Command pool queue family index is invalid");
        }

        auto create_info             = VkCommandPoolCreateInfo{};
        create_info.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        create_info.flags            = toVkCommandPoolFlags(desc.flags);
        create_info.queueFamilyIndex = family_index;

        auto       vk_pool = VkCommandPool{VK_NULL_HANDLE};
        const auto result  = state->dispatch.createCommandPool(state->device, &create_info, nullptr, &vk_pool);
        if (result != VK_SUCCESS || vk_pool == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateCommandPool failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const auto id_value = next_command_pool_id;
        auto       pool     = aru::base::adoptHandle(new CommandPool(
            id_value,
            detail::handleToUint64(vk_pool),
            this,
            native_state,
            family_index
        ));

        ++next_command_pool_id;
        command_pools.push_back(pool.get());

        return pool;
    }

    size_t Device::commandPoolCount() const noexcept {
        return command_pools.size();
    }
}
