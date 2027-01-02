module;
#include <atomic>
#include <cstddef>
#include <cstdint>

module aru.engine;

import :EventBus;

namespace aru::engine {
    uint32_t EventBus::nextEventTypeId() noexcept {
        static auto counter = std::atomic<uint32_t>{0u};
        return counter.fetch_add(1u, std::memory_order_relaxed);
    }

    void EventBus::clearAll() noexcept {
        for (auto& entry : channels) {
            if (entry.ptr != nullptr && entry.clear_queue_fn != nullptr) {
                entry.clear_queue_fn(entry.ptr);
            }
        }
    }

    void EventBus::reset() noexcept {
        channels.clear();
    }

    size_t EventBus::channelCount() const noexcept {
        auto count = size_t{0u};
        for (const auto& entry : channels) {
            if (entry.ptr != nullptr) {
                ++count;
            }
        }
        return count;
    }

    size_t EventBus::totalQueuedCount() const noexcept {
        auto total = size_t{0u};
        for (const auto& entry : channels) {
            if (entry.ptr != nullptr && entry.queue_size_fn != nullptr) {
                total += entry.queue_size_fn(entry.ptr);
            }
        }
        return total;
    }
}
