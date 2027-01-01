module;
#include "vulkan_internal.hpp"

#include <cstdint>
#include <string>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Swapchain;
import :graphics.Command;
import :graphics.Queue;

namespace aru::graphics {
    namespace {
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::None)) == VK_PIPELINE_STAGE_2_NONE);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::TopOfPipe)) == VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::ColorAttachmentOutput)) == VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::Transfer)) == VK_PIPELINE_STAGE_2_TRANSFER_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::BottomOfPipe)) == VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT);
        static_assert(detail::toVkPipelineStageFlags2(static_cast<uint32_t>(PipelineStageFlag::AllCommands)) == VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT);
    }

    Queue::Queue(void* raw_handle, void* device_state, uint32_t queue_family_index, uint32_t index_in_family, aru::base::Flags<QueueFlag> flags_value) noexcept
        : native_handle{raw_handle},
          owner_device_state{device_state},
          family_index{queue_family_index},
          queue_index{index_in_family},
          queue_flags{flags_value} {}

    Queue::~Queue() noexcept {
        native_handle      = nullptr;
        owner_device_state = nullptr;
    }

    uint32_t Queue::familyIndex() const noexcept {
        return family_index;
    }

    uint32_t Queue::queueIndex() const noexcept {
        return queue_index;
    }

    aru::base::Flags<QueueFlag> Queue::flags() const noexcept {
        return queue_flags;
    }

    bool Queue::isValid() const noexcept {
        return (native_handle != nullptr) && (owner_device_state != nullptr);
    }

    aru::base::Result<void> Queue::submit(const QueueSubmitDesc& desc) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueueSubmit2 is not resolved on device dispatch table");
        }

        auto wait_infos = std::vector<VkSemaphoreSubmitInfo>{};
        wait_infos.reserve(desc.wait_binary_semaphores.size() + desc.wait_timeline_semaphores.size());
        for (const auto& op : desc.wait_binary_semaphores) {
            if (op.semaphore == nullptr || !op.semaphore->isValid() || op.semaphore->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Wait binary semaphore is invalid or belongs to a different device");
            }
            auto info      = VkSemaphoreSubmitInfo{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore->native_handle);
            info.value     = 0u;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            wait_infos.push_back(info);
        }
        for (const auto& op : desc.wait_timeline_semaphores) {
            if (op.semaphore == nullptr || !op.semaphore->isValid() || op.semaphore->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Wait timeline semaphore is invalid or belongs to a different device");
            }
            auto info      = VkSemaphoreSubmitInfo{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore->native_handle);
            info.value     = op.value;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            wait_infos.push_back(info);
        }

        auto command_infos = std::vector<VkCommandBufferSubmitInfo>{};
        command_infos.reserve(desc.command_buffers.size());
        for (const auto* command_buffer : desc.command_buffers) {
            if (command_buffer == nullptr || !command_buffer->isValid() || command_buffer->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Command buffer is invalid or belongs to a different device");
            }
            auto info          = VkCommandBufferSubmitInfo{};
            info.sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
            info.commandBuffer = static_cast<VkCommandBuffer>(command_buffer->native_handle);
            command_infos.push_back(info);
        }

        auto signal_infos = std::vector<VkSemaphoreSubmitInfo>{};
        signal_infos.reserve(desc.signal_binary_semaphores.size() + desc.signal_timeline_semaphores.size());
        for (const auto& op : desc.signal_binary_semaphores) {
            if (op.semaphore == nullptr || !op.semaphore->isValid() || op.semaphore->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Signal binary semaphore is invalid or belongs to a different device");
            }
            auto info      = VkSemaphoreSubmitInfo{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore->native_handle);
            info.value     = 0u;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            signal_infos.push_back(info);
        }
        for (const auto& op : desc.signal_timeline_semaphores) {
            if (op.semaphore == nullptr || !op.semaphore->isValid() || op.semaphore->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Signal timeline semaphore is invalid or belongs to a different device");
            }
            auto info      = VkSemaphoreSubmitInfo{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore->native_handle);
            info.value     = op.value;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            signal_infos.push_back(info);
        }

        auto submit_info                     = VkSubmitInfo2{};
        submit_info.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit_info.waitSemaphoreInfoCount   = static_cast<uint32_t>(wait_infos.size());
        submit_info.pWaitSemaphoreInfos      = wait_infos.empty() ? nullptr : wait_infos.data();
        submit_info.commandBufferInfoCount   = static_cast<uint32_t>(command_infos.size());
        submit_info.pCommandBufferInfos      = command_infos.empty() ? nullptr : command_infos.data();
        submit_info.signalSemaphoreInfoCount = static_cast<uint32_t>(signal_infos.size());
        submit_info.pSignalSemaphoreInfos    = signal_infos.empty() ? nullptr : signal_infos.data();

        const auto result = state->dispatch.queueSubmit2(static_cast<VkQueue>(native_handle), 1u, &submit_info, VK_NULL_HANDLE);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueSubmit2 failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<SwapchainStatus> Queue::present(const QueuePresentDesc& desc) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue is not valid");
        }
        if (desc.swapchain == nullptr || !desc.swapchain->isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present swapchain pointer is null or invalid");
        }
        if (desc.swapchain->owner_device_state != owner_device_state) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present swapchain belongs to a different device");
        }

        auto* state           = static_cast<detail::DeviceNativeState*>(owner_device_state);
        auto* swapchain_state = static_cast<detail::SwapchainNativeState*>(desc.swapchain->native_state);
        if (state->dispatch.queuePresentKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueuePresentKHR is not resolved on device dispatch table");
        }
        if (desc.image_index >= swapchain_state->images.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Present image index is out of range");
        }

        auto wait_semaphores = std::vector<VkSemaphore>{};
        wait_semaphores.reserve(desc.wait_semaphores.size());
        for (const auto* semaphore : desc.wait_semaphores) {
            if (semaphore == nullptr || !semaphore->isValid() || semaphore->owner_device_state != owner_device_state) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present wait semaphore is invalid or belongs to a different device");
            }
            wait_semaphores.push_back(detail::uint64ToHandle<VkSemaphore>(semaphore->native_handle));
        }

        const auto vk_swapchain = swapchain_state->swapchain;
        const auto image_index  = desc.image_index;

        auto present_info               = VkPresentInfoKHR{};
        present_info.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = static_cast<uint32_t>(wait_semaphores.size());
        present_info.pWaitSemaphores    = wait_semaphores.empty() ? nullptr : wait_semaphores.data();
        present_info.swapchainCount     = 1u;
        present_info.pSwapchains        = &vk_swapchain;
        present_info.pImageIndices      = &image_index;

        const auto result = state->dispatch.queuePresentKhr(static_cast<VkQueue>(native_handle), &present_info);
        if (result == VK_SUCCESS) {
            return SwapchainStatus::Ok;
        }
        if (result == VK_SUBOPTIMAL_KHR) {
            return SwapchainStatus::Suboptimal;
        }
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return SwapchainStatus::OutOfDate;
        }

        return aru::base::makeUnexpected(
            aru::base::ErrorCode::GraphicsFailure,
            std::string{"vkQueuePresentKHR failed: "} + std::string{detail::vkResultName(result)},
            static_cast<int64_t>(result)
        );
    }

    aru::base::Result<void> Queue::waitIdle() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(owner_device_state);
        if (state->dispatch.queueWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueueWaitIdle is not resolved on device dispatch table");
        }

        const auto result = state->dispatch.queueWaitIdle(static_cast<VkQueue>(native_handle));
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueWaitIdle failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }
}
