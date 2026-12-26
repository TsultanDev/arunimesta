module;
#include <cstdint>

export module aru.core:graphics.Queue;

import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;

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

    namespace handle {
        class Queue {
            aru::graphics::Queue& baseQueue;

            public:
            explicit Queue(aru::graphics::Queue& target) noexcept;

            Queue(const Queue&) noexcept = default;
            Queue(Queue&&) noexcept      = default;

            [[nodiscard]] uint32_t                    familyIndex() const noexcept;
            [[nodiscard]] uint32_t                    queueIndex() const noexcept;
            [[nodiscard]] aru::base::Flags<QueueFlag> flags() const noexcept;
            [[nodiscard]] bool                        isValid() const noexcept;
            [[nodiscard]] aru::base::Result<void>     waitIdle() const;
        };
    }
}
