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
        MemoryUsage                       memoryUsage{MemoryUsage::GpuOnly};
        bool                              persistentlyMapped{false};
    };

    struct BufferInfo {
        uint64_t                          size{0u};
        aru::base::Flags<BufferUsageFlag> usage{};
        MemoryUsage                       memoryUsage{MemoryUsage::GpuOnly};
        uint64_t                          deviceAddress{0u};
        bool                              hostVisible{false};
    };

    struct BufferCopyRegion {
        uint64_t srcOffset{0u};
        uint64_t dstOffset{0u};
        uint64_t size{0u};
    };
}

namespace aru::graphics {
    struct BufferRecord {
        uint64_t   nativeBuffer{0u};
        void*      nativeAllocation{};
        void*      mappedPointer{};
        BufferInfo info{};
    };

    struct PendingBufferDestroy {
        uint64_t nativeBuffer{0u};
        void*    nativeAllocation{};
        uint32_t timelineId{0u};
        uint64_t retireValue{0u};
    };
}
