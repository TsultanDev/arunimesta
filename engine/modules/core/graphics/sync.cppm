module;
#include <cstdint>

export module aru.core:graphics.Sync;

import :base.Owner;
import :base.Error;
import :base.Flags;
import :graphics.Types;

namespace aru::graphics {
    struct SyncInternal;
}

export namespace aru::graphics {
    namespace handle {
        class Device;
        class Queue;
        class Swapchain;
        class BinarySemaphore;
        class TimelineSemaphore;
    }

    class Device;
    class Queue;
    class Swapchain;

    class BinarySemaphore;
    using BinarySemaphoreOwner = aru::base::Owner<BinarySemaphore>;

    class TimelineSemaphore;
    using TimelineSemaphoreOwner = aru::base::Owner<TimelineSemaphore>;

    class BinarySemaphore {
        uint32_t id{0u};
        uint64_t nativeHandle{0u};
        void*    ownerDeviceState{};

        BinarySemaphore(uint32_t semaphoreId, uint64_t rawHandle, void* deviceState) noexcept;

        [[nodiscard]] static aru::base::Result<BinarySemaphoreOwner> create(uint32_t semaphoreId, void* deviceState);

        friend struct SyncInternal;
        friend class handle::BinarySemaphore;
        friend class handle::Device;
        friend class handle::Queue;
        friend class handle::Swapchain;
        friend class Device;
        friend class Queue;
        friend class Swapchain;

        public:
        ~BinarySemaphore() noexcept;

        BinarySemaphore(const BinarySemaphore&)            = delete;
        BinarySemaphore& operator=(const BinarySemaphore&) = delete;

        BinarySemaphore(BinarySemaphore&&) noexcept            = delete;
        BinarySemaphore& operator=(BinarySemaphore&&) noexcept = delete;
    };

    class TimelineSemaphore {
        uint32_t id{0u};
        uint64_t nativeHandle{0u};
        void*    ownerDeviceState{};

        TimelineSemaphore(uint32_t semaphoreId, uint64_t rawHandle, void* deviceState) noexcept;

        [[nodiscard]] static aru::base::Result<TimelineSemaphoreOwner> create(uint32_t semaphoreId, void* deviceState, uint64_t initialValue);

        friend struct SyncInternal;
        friend class handle::TimelineSemaphore;
        friend class handle::Device;
        friend class handle::Queue;
        friend class Device;
        friend class Queue;

        public:
        ~TimelineSemaphore() noexcept;

        TimelineSemaphore(const TimelineSemaphore&)            = delete;
        TimelineSemaphore& operator=(const TimelineSemaphore&) = delete;

        TimelineSemaphore(TimelineSemaphore&&) noexcept            = delete;
        TimelineSemaphore& operator=(TimelineSemaphore&&) noexcept = delete;
    };

    namespace handle {
        class BinarySemaphore {
            aru::graphics::BinarySemaphore& baseSemaphore;

            friend struct aru::graphics::SyncInternal;
            friend class aru::graphics::Queue;
            friend class aru::graphics::Swapchain;
            friend class Queue;
            friend class Swapchain;

            public:
            explicit BinarySemaphore(aru::graphics::BinarySemaphore& target) noexcept;

            BinarySemaphore(const BinarySemaphore&) noexcept = default;
            BinarySemaphore(BinarySemaphore&&) noexcept      = default;

            [[nodiscard]] uint32_t id() const noexcept;
            [[nodiscard]] bool     isValid() const noexcept;
        };

        class TimelineSemaphore {
            aru::graphics::TimelineSemaphore& baseSemaphore;

            friend struct aru::graphics::SyncInternal;
            friend class aru::graphics::Device;
            friend class aru::graphics::Queue;
            friend class Device;
            friend class Queue;

            public:
            explicit TimelineSemaphore(aru::graphics::TimelineSemaphore& target) noexcept;

            TimelineSemaphore(const TimelineSemaphore&) noexcept = default;
            TimelineSemaphore(TimelineSemaphore&&) noexcept      = default;

            [[nodiscard]] uint32_t                    id() const noexcept;
            [[nodiscard]] bool                        isValid() const noexcept;
            [[nodiscard]] aru::base::Result<uint64_t> value() const;
            [[nodiscard]] aru::base::Result<bool>     wait(uint64_t targetValue, uint64_t timeoutNanoseconds = infiniteTimeout) const;
            [[nodiscard]] aru::base::Result<void>     signal(uint64_t nextValue) const;
        };
    }

    struct BinarySemaphoreOp {
        handle::BinarySemaphore             semaphore;
        aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
    };

    struct TimelineSemaphoreOp {
        handle::TimelineSemaphore           semaphore;
        uint64_t                            value{0u};
        aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
    };
}
