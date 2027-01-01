module;
#include <cstdint>

export module aru.core:graphics.Buffer;

import :base.Types;
import :base.Error;
import :base.Flags;
import :base.Pool;
import :graphics.Types;

export namespace aru::graphics {
    struct BufferTag {};

    using BufferHandle = aru::base::GenerationalHandle<BufferTag>;

    struct BufferDesc {
        uint64_t                          size{0u};
        aru::base::Flags<BufferUsageFlag> usage{};
        MemoryUsage                       memory_usage{MemoryUsage::GpuOnly};
        bool                              persistently_mapped{false};
    };

    struct BufferInfo {
        uint64_t                          size{0u};
        aru::base::Flags<BufferUsageFlag> usage{};
        MemoryUsage                       memory_usage{MemoryUsage::GpuOnly};
        uint64_t                          device_address{0u};
        bool                              host_visible{false};
    };

    struct BufferCopyRegion {
        uint64_t src_offset{0u};
        uint64_t dst_offset{0u};
        uint64_t size{0u};
    };
}

namespace aru::graphics {
    struct BufferRecord {
        uint64_t   native_buffer{0u};
        void*      native_allocation{};
        void*      mapped_pointer{};
        BufferInfo info{};
    };

    struct PendingBufferDestroy {
        uint64_t native_buffer{0u};
        void*    native_allocation{};
        uint32_t timeline_id{0u};
        uint64_t retire_value{0u};
    };
}
