module;
#include <cstdint>
#include <span>

export module aru.core:graphics.Queue;

import :base.Types;
import :base.Owner;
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
    namespace handle {
        class Queue;
        class Device;
    }

    class Device;

    class Queue {
        void*                       nativeHandle{};
        void*                       ownerDeviceState{};
        uint32_t                    familyIndex{0u};
        uint32_t                    queueIndex{0u};
        aru::base::Flags<QueueFlag> flags{};

        Queue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags) noexcept;

        friend struct QueueInternal;
        friend class handle::Queue;
        friend class handle::Device;
        friend class Device;

        public:
        ~Queue() noexcept;

        Queue(const Queue&)            = delete;
        Queue& operator=(const Queue&) = delete;

        Queue(Queue&&) noexcept            = delete;
        Queue& operator=(Queue&&) noexcept = delete;
    };

    using QueueOwner = aru::base::Owner<Queue>;

    struct QueueSubmitDesc {
        std::span<const handle::CommandBuffer> commandBuffers{};
        std::span<const BinarySemaphoreOp>     waitBinarySemaphores{};
        std::span<const TimelineSemaphoreOp>   waitTimelineSemaphores{};
        std::span<const BinarySemaphoreOp>     signalBinarySemaphores{};
        std::span<const TimelineSemaphoreOp>   signalTimelineSemaphores{};
    };

    struct QueuePresentDesc {
        const handle::Swapchain*                 swapchain{};
        uint32_t                                 imageIndex{aru::base::invalidIndex};
        std::span<const handle::BinarySemaphore> waitSemaphores{};
    };

    namespace handle {
        class Queue {
            aru::graphics::Queue& baseQueue;

            public:
            explicit Queue(aru::graphics::Queue& target) noexcept;

            Queue(const Queue&) noexcept = default;
            Queue(Queue&&) noexcept      = default;

            [[nodiscard]] uint32_t                         familyIndex() const noexcept;
            [[nodiscard]] uint32_t                         queueIndex() const noexcept;
            [[nodiscard]] aru::base::Flags<QueueFlag>      flags() const noexcept;
            [[nodiscard]] bool                             isValid() const noexcept;
            [[nodiscard]] aru::base::Result<void>          submit(const QueueSubmitDesc& desc) const;
            [[nodiscard]] aru::base::Result<SwapchainStatus> present(const QueuePresentDesc& desc) const;
            [[nodiscard]] aru::base::Result<void>          waitIdle() const;
        };
    }
}
