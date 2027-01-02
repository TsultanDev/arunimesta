module;
#include <cstdint>

export module aru.core:graphics.Query;

import :base.Types;
import :base.Pool;
import :graphics.Types;

export namespace aru::graphics {
    struct QueryPoolTag {};

    using QueryPoolHandle = aru::base::GenerationalHandle<QueryPoolTag>;

    struct TimestampQueryPoolDesc {
        uint32_t query_count{64u};
    };

    struct TimestampQueryPoolInfo {
        uint32_t query_count{0u};
        float    timestamp_period_ns{0.0f};
        bool     supported{false};
    };
}

namespace aru::graphics {
    struct QueryPoolRecord {
        uint64_t               native_pool{0u};
        TimestampQueryPoolInfo info{};
    };
}
