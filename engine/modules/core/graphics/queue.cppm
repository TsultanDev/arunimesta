module;
#include <cstdint>
#include <span>

export module aru.core:graphics.Queue;

import :base.Types;
import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;
import :graphics.Sync;
import :graphics.Swapchain;
import :graphics.Command;

namespace aru::graphics {
    struct QueueInternal;
}

export namespace aru::graphics {
    class Device;

    struct QueueSubmitDesc {
        std::span<const CommandBuffer* const> command_buffers{};
        std::span<const BinarySemaphoreOp>    wait_binary_semaphores{};
        std::span<const TimelineSemaphoreOp>  wait_timeline_semaphores{};
        std::span<const BinarySemaphoreOp>    signal_binary_semaphores{};
        std::span<const TimelineSemaphoreOp>  signal_timeline_semaphores{};
    };

    struct QueuePresentDesc {
        const Swapchain*                        swapchain{};
        uint32_t                                image_index{aru::base::invalid_index};
        std::span<const BinarySemaphore* const> wait_semaphores{};
    };

    class Queue {
        void*                       native_handle{};
        void*                       owner_device_state{};
        uint32_t                    family_index{0u};
        uint32_t                    queue_index{0u};
        aru::base::Flags<QueueFlag> queue_flags{};

        Queue(void* raw_handle, void* device_state, uint32_t queue_family_index, uint32_t index_in_family, aru::base::Flags<QueueFlag> flags_value) noexcept;

        friend struct QueueInternal;
        friend class Device;

        public:
        ~Queue() noexcept;

        Queue(const Queue&)            = delete("Pinned engine object; manage via Handle<T>");
        Queue& operator=(const Queue&) = delete("Pinned engine object; manage via Handle<T>");

        Queue(Queue&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Queue& operator=(Queue&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                         familyIndex() const noexcept;
        [[nodiscard]] uint32_t                         queueIndex() const noexcept;
        [[nodiscard]] aru::base::Flags<QueueFlag>      flags() const noexcept;
        [[nodiscard]] bool                             isValid() const noexcept;
        [[nodiscard]] aru::base::Result<void>          submit(const QueueSubmitDesc& desc) const;
        [[nodiscard]] aru::base::Result<SwapchainStatus> present(const QueuePresentDesc& desc) const;
        [[nodiscard]] aru::base::Result<void>          waitIdle() const;
    };

    using QueueHandle = aru::base::Handle<Queue>;
}
