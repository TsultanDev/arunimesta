module;
#include <cstdint>

export module aru.core:graphics.Sync;

import :base.Handle;
import :base.Error;
import :base.Flags;
import :graphics.Types;

namespace aru::graphics {
    struct SyncInternal;
}

export namespace aru::graphics {
    class Device;
    class Queue;
    class Swapchain;

    class BinarySemaphore;
    using BinarySemaphoreHandle = aru::base::Handle<BinarySemaphore>;

    class TimelineSemaphore;
    using TimelineSemaphoreHandle = aru::base::Handle<TimelineSemaphore>;

    class BinarySemaphore {
        uint32_t semaphore_id{0u};
        uint64_t native_handle{0u};
        Device*  owner_device{};
        void*    owner_device_state{};

        BinarySemaphore(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state) noexcept;
        void teardownResources() noexcept;

        [[nodiscard]] static aru::base::Result<BinarySemaphoreHandle> create(uint32_t id_value, Device* owner, void* device_state);

        friend struct SyncInternal;
        friend class Device;
        friend class Queue;
        friend class Swapchain;

        public:
        ~BinarySemaphore() noexcept;

        BinarySemaphore(const BinarySemaphore&)            = delete("Pinned engine object; manage via Handle<T>");
        BinarySemaphore& operator=(const BinarySemaphore&) = delete("Pinned engine object; manage via Handle<T>");

        BinarySemaphore(BinarySemaphore&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        BinarySemaphore& operator=(BinarySemaphore&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t id() const noexcept;
        [[nodiscard]] bool     isValid() const noexcept;
    };

    class TimelineSemaphore {
        uint32_t semaphore_id{0u};
        uint64_t native_handle{0u};
        Device*  owner_device{};
        void*    owner_device_state{};

        TimelineSemaphore(uint32_t id_value, uint64_t raw_handle, Device* owner, void* device_state) noexcept;
        void teardownResources() noexcept;

        [[nodiscard]] static aru::base::Result<TimelineSemaphoreHandle> create(uint32_t id_value, Device* owner, void* device_state, uint64_t initial_value);

        friend struct SyncInternal;
        friend class Device;
        friend class Queue;

        public:
        ~TimelineSemaphore() noexcept;

        TimelineSemaphore(const TimelineSemaphore&)            = delete("Pinned engine object; manage via Handle<T>");
        TimelineSemaphore& operator=(const TimelineSemaphore&) = delete("Pinned engine object; manage via Handle<T>");

        TimelineSemaphore(TimelineSemaphore&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        TimelineSemaphore& operator=(TimelineSemaphore&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                    id() const noexcept;
        [[nodiscard]] bool                        isValid() const noexcept;
        [[nodiscard]] aru::base::Result<uint64_t> value() const;
        [[nodiscard]] aru::base::Result<bool>     wait(uint64_t target_value, uint64_t timeout_nanoseconds = infinite_timeout) const;
        [[nodiscard]] aru::base::Result<void>     signal(uint64_t next_value) const;
    };

    struct BinarySemaphoreOp {
        const BinarySemaphore*              semaphore{};
        aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
    };

    struct TimelineSemaphoreOp {
        const TimelineSemaphore*            semaphore{};
        uint64_t                            value{0u};
        aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
    };
}
