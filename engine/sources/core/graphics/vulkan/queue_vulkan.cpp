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
    Queue::Queue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags) noexcept
        : nativeHandle{rawHandle},
          ownerDeviceState{deviceState},
          familyIndex{queueFamilyIndex},
          queueIndex{indexInFamily},
          flags{queueFlags} {}

    Queue::~Queue() noexcept {
        nativeHandle     = nullptr;
        ownerDeviceState = nullptr;
    }

    handle::Queue::Queue(aru::graphics::Queue& target) noexcept
        : baseQueue{target} {}

    uint32_t handle::Queue::familyIndex() const noexcept {
        return baseQueue.familyIndex;
    }

    uint32_t handle::Queue::queueIndex() const noexcept {
        return baseQueue.queueIndex;
    }

    aru::base::Flags<QueueFlag> handle::Queue::flags() const noexcept {
        return baseQueue.flags;
    }

    bool handle::Queue::isValid() const noexcept {
        return (baseQueue.nativeHandle != nullptr) && (baseQueue.ownerDeviceState != nullptr);
    }

    aru::base::Result<void> handle::Queue::submit(const QueueSubmitDesc& desc) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseQueue.ownerDeviceState);
        if (state->dispatch.queueSubmit2 == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueueSubmit2 is not resolved on device dispatch table");
        }

        std::vector<VkSemaphoreSubmitInfo> waitInfos{};
        waitInfos.reserve(desc.waitBinarySemaphores.size() + desc.waitTimelineSemaphores.size());
        for (const BinarySemaphoreOp& op : desc.waitBinarySemaphores) {
            if (!op.semaphore.isValid() || op.semaphore.baseSemaphore.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Wait binary semaphore is invalid or belongs to a different device");
            }
            VkSemaphoreSubmitInfo info{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore.baseSemaphore.nativeHandle);
            info.value     = 0u;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            waitInfos.push_back(info);
        }
        for (const TimelineSemaphoreOp& op : desc.waitTimelineSemaphores) {
            if (!op.semaphore.isValid() || op.semaphore.baseSemaphore.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Wait timeline semaphore is invalid or belongs to a different device");
            }
            VkSemaphoreSubmitInfo info{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore.baseSemaphore.nativeHandle);
            info.value     = op.value;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            waitInfos.push_back(info);
        }

        std::vector<VkCommandBufferSubmitInfo> commandInfos{};
        commandInfos.reserve(desc.commandBuffers.size());
        for (const handle::CommandBuffer& commandBuffer : desc.commandBuffers) {
            if (!commandBuffer.isValid() || commandBuffer.baseBuffer.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Command buffer is invalid or belongs to a different device");
            }
            VkCommandBufferSubmitInfo info{};
            info.sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
            info.commandBuffer = static_cast<VkCommandBuffer>(commandBuffer.baseBuffer.nativeHandle);
            commandInfos.push_back(info);
        }

        std::vector<VkSemaphoreSubmitInfo> signalInfos{};
        signalInfos.reserve(desc.signalBinarySemaphores.size() + desc.signalTimelineSemaphores.size());
        for (const BinarySemaphoreOp& op : desc.signalBinarySemaphores) {
            if (!op.semaphore.isValid() || op.semaphore.baseSemaphore.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Signal binary semaphore is invalid or belongs to a different device");
            }
            VkSemaphoreSubmitInfo info{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore.baseSemaphore.nativeHandle);
            info.value     = 0u;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            signalInfos.push_back(info);
        }
        for (const TimelineSemaphoreOp& op : desc.signalTimelineSemaphores) {
            if (!op.semaphore.isValid() || op.semaphore.baseSemaphore.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Signal timeline semaphore is invalid or belongs to a different device");
            }
            VkSemaphoreSubmitInfo info{};
            info.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
            info.semaphore = detail::uint64ToHandle<VkSemaphore>(op.semaphore.baseSemaphore.nativeHandle);
            info.value     = op.value;
            info.stageMask = detail::toVkPipelineStageFlags2(op.stage.bits());
            signalInfos.push_back(info);
        }

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.waitSemaphoreInfoCount   = static_cast<uint32_t>(waitInfos.size());
        submitInfo.pWaitSemaphoreInfos      = waitInfos.empty() ? nullptr : waitInfos.data();
        submitInfo.commandBufferInfoCount   = static_cast<uint32_t>(commandInfos.size());
        submitInfo.pCommandBufferInfos      = commandInfos.empty() ? nullptr : commandInfos.data();
        submitInfo.signalSemaphoreInfoCount = static_cast<uint32_t>(signalInfos.size());
        submitInfo.pSignalSemaphoreInfos    = signalInfos.empty() ? nullptr : signalInfos.data();

        const VkResult result = state->dispatch.queueSubmit2(static_cast<VkQueue>(baseQueue.nativeHandle), 1u, &submitInfo, VK_NULL_HANDLE);
        if (result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkQueueSubmit2 failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        return {};
    }

    aru::base::Result<SwapchainStatus> handle::Queue::present(const QueuePresentDesc& desc) const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue handle is not valid");
        }
        if (desc.swapchain == nullptr || !desc.swapchain->isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present swapchain pointer is null or invalid");
        }
        if (desc.swapchain->baseSwapchain.ownerDeviceState != baseQueue.ownerDeviceState) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present swapchain belongs to a different device");
        }

        auto* state          = static_cast<detail::DeviceNativeState*>(baseQueue.ownerDeviceState);
        auto* swapchainState = static_cast<detail::SwapchainNativeState*>(desc.swapchain->baseSwapchain.nativeState);
        if (state->dispatch.queuePresentKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueuePresentKHR is not resolved on device dispatch table");
        }
        if (desc.imageIndex >= swapchainState->images.size()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::OutOfRange, "Present image index is out of range");
        }

        std::vector<VkSemaphore> waitSemaphores{};
        waitSemaphores.reserve(desc.waitSemaphores.size());
        for (const handle::BinarySemaphore& semaphore : desc.waitSemaphores) {
            if (!semaphore.isValid() || semaphore.baseSemaphore.ownerDeviceState != baseQueue.ownerDeviceState) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Present wait semaphore is invalid or belongs to a different device");
            }
            waitSemaphores.push_back(detail::uint64ToHandle<VkSemaphore>(semaphore.baseSemaphore.nativeHandle));
        }

        const VkSwapchainKHR vkSwapchain = swapchainState->swapchain;
        const uint32_t       imageIndex  = desc.imageIndex;

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphores.size());
        presentInfo.pWaitSemaphores    = waitSemaphores.empty() ? nullptr : waitSemaphores.data();
        presentInfo.swapchainCount     = 1u;
        presentInfo.pSwapchains        = &vkSwapchain;
        presentInfo.pImageIndices      = &imageIndex;

        const VkResult result = state->dispatch.queuePresentKhr(static_cast<VkQueue>(baseQueue.nativeHandle), &presentInfo);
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

    aru::base::Result<void> handle::Queue::waitIdle() const {
        if (!isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Queue handle is not valid");
        }

        auto* state = static_cast<detail::DeviceNativeState*>(baseQueue.ownerDeviceState);
        if (state->dispatch.queueWaitIdle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "vkQueueWaitIdle is not resolved on device dispatch table");
        }

        const VkResult result = state->dispatch.queueWaitIdle(static_cast<VkQueue>(baseQueue.nativeHandle));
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
