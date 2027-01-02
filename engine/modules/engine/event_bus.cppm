module;
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

export module aru.engine:EventBus;

import aru.core;

export namespace aru::engine {
    using EventSubscriptionId = uint64_t;
    inline constexpr auto invalid_event_subscription_id = EventSubscriptionId{0u};

    class EventBus {
        template <typename E>
        struct TypedChannel {
            struct Subscriber {
                EventSubscriptionId id{invalid_event_subscription_id};
                void                (*callback)(const E&, void*){nullptr};
                void*               user_data{nullptr};
            };

            std::vector<E>          queued{};
            std::vector<Subscriber> subscribers{};
            uint32_t                dispatch_depth{0u};
            bool                    needs_compact{false};

            void dispatch(const E& event) {
                if (subscribers.empty()) {
                    return;
                }
                ++dispatch_depth;
                const auto initial_count = subscribers.size();
                for (auto i = size_t{0u}; i < initial_count; ++i) {
                    const auto cb   = subscribers[i].callback;
                    auto*      data = subscribers[i].user_data;
                    if (cb != nullptr) {
                        cb(event, data);
                    }
                }
                --dispatch_depth;
                if (dispatch_depth == 0u && needs_compact) {
                    subscribers.erase(
                        std::remove_if(
                            subscribers.begin(),
                            subscribers.end(),
                            [](const Subscriber& s) noexcept { return s.callback == nullptr; }
                        ),
                        subscribers.end()
                    );
                    needs_compact = false;
                }
            }
        };

        struct ErasedChannel {
            void*  ptr{nullptr};
            void   (*clear_queue_fn)(void*) noexcept{nullptr};
            size_t (*queue_size_fn)(const void*) noexcept{nullptr};
            void   (*destroy_fn)(void*) noexcept{nullptr};

            ErasedChannel() = default;
            ErasedChannel(
                void*  in_ptr,
                void   (*in_clear_queue_fn)(void*) noexcept,
                size_t (*in_queue_size_fn)(const void*) noexcept,
                void   (*in_destroy_fn)(void*) noexcept
            ) noexcept
                : ptr(in_ptr)
                , clear_queue_fn(in_clear_queue_fn)
                , queue_size_fn(in_queue_size_fn)
                , destroy_fn(in_destroy_fn) {}

            ErasedChannel(const ErasedChannel&)            = delete;
            ErasedChannel& operator=(const ErasedChannel&) = delete;

            ErasedChannel(ErasedChannel&& other) noexcept
                : ptr(std::exchange(other.ptr, nullptr))
                , clear_queue_fn(std::exchange(other.clear_queue_fn, nullptr))
                , queue_size_fn(std::exchange(other.queue_size_fn, nullptr))
                , destroy_fn(std::exchange(other.destroy_fn, nullptr)) {}

            ErasedChannel& operator=(ErasedChannel&& other) noexcept {
                if (this != &other) {
                    reset();
                    ptr            = std::exchange(other.ptr, nullptr);
                    clear_queue_fn = std::exchange(other.clear_queue_fn, nullptr);
                    queue_size_fn  = std::exchange(other.queue_size_fn, nullptr);
                    destroy_fn     = std::exchange(other.destroy_fn, nullptr);
                }
                return *this;
            }

            ~ErasedChannel() noexcept {
                reset();
            }

            void reset() noexcept {
                if (ptr != nullptr && destroy_fn != nullptr) {
                    destroy_fn(ptr);
                }
                ptr            = nullptr;
                clear_queue_fn = nullptr;
                queue_size_fn  = nullptr;
                destroy_fn     = nullptr;
            }
        };

        [[nodiscard]] static uint32_t nextEventTypeId() noexcept;

        template <typename E>
        [[nodiscard]] static uint32_t eventTypeId() noexcept {
            static const auto id = nextEventTypeId();
            return id;
        }

        template <typename E>
        [[nodiscard]] TypedChannel<E>& channel() {
            static_assert(!std::is_reference_v<E> && !std::is_const_v<E> && !std::is_volatile_v<E>, "Event type must be a plain unqualified type.");
            const auto id = eventTypeId<E>();
            if (id >= channels.size()) {
                channels.resize(static_cast<size_t>(id) + 1u);
            }
            auto& entry = channels[id];
            if (entry.ptr == nullptr) {
                entry = ErasedChannel{
                    new TypedChannel<E>{},
                    [](void* ch_ptr) noexcept {
                        static_cast<TypedChannel<E>*>(ch_ptr)->queued.clear();
                    },
                    [](const void* ch_ptr) noexcept -> size_t {
                        return static_cast<const TypedChannel<E>*>(ch_ptr)->queued.size();
                    },
                    [](void* ch_ptr) noexcept {
                        delete static_cast<TypedChannel<E>*>(ch_ptr);
                    }
                };
            }
            return *static_cast<TypedChannel<E>*>(entry.ptr);
        }

        template <typename E>
        [[nodiscard]] TypedChannel<E>* tryChannel() noexcept {
            static_assert(!std::is_reference_v<E> && !std::is_const_v<E> && !std::is_volatile_v<E>, "Event type must be a plain unqualified type.");
            const auto id = eventTypeId<E>();
            if (id >= channels.size() || channels[id].ptr == nullptr) {
                return nullptr;
            }
            return static_cast<TypedChannel<E>*>(channels[id].ptr);
        }

        template <typename E>
        [[nodiscard]] const TypedChannel<E>* tryChannel() const noexcept {
            static_assert(!std::is_reference_v<E> && !std::is_const_v<E> && !std::is_volatile_v<E>, "Event type must be a plain unqualified type.");
            const auto id = eventTypeId<E>();
            if (id >= channels.size() || channels[id].ptr == nullptr) {
                return nullptr;
            }
            return static_cast<const TypedChannel<E>*>(channels[id].ptr);
        }

        std::vector<ErasedChannel> channels{};
        EventSubscriptionId        next_subscription_id{1u};

        public:
        EventBus()                               = default;
        EventBus(const EventBus&)                = delete;
        EventBus& operator=(const EventBus&)     = delete;
        EventBus(EventBus&&) noexcept            = default;
        EventBus& operator=(EventBus&&) noexcept = default;
        ~EventBus() noexcept                     = default;

        template <typename E>
        void publish(E event) {
            auto& ch = channel<E>();
            if (ch.subscribers.empty()) {
                ch.queued.push_back(std::move(event));
                return;
            }
            // Copy into queue and dispatch from the local parameter so re-entrant reallocation cannot dangle.
            ch.queued.push_back(event);
            ch.dispatch(event);
        }

        template <typename E>
        void enqueue(E event) {
            channel<E>().queued.push_back(std::move(event));
        }

        template <typename E>
        void emitImmediate(const E& event) {
            if (auto* ch = tryChannel<E>()) {
                ch->dispatch(event);
            }
        }

        template <typename E>
        [[nodiscard]] std::span<const E> events() const noexcept {
            const auto* ch = tryChannel<E>();
            if (ch == nullptr) {
                return {};
            }
            return ch->queued;
        }

        template <typename E, typename Fn>
        size_t drain(Fn&& fn) {
            auto* ch = tryChannel<E>();
            if (ch == nullptr || ch->queued.empty()) {
                return 0u;
            }
            auto local = std::vector<E>{};
            local.swap(ch->queued);
            for (const auto& ev : local) {
                fn(ev);
            }
            return local.size();
        }

        template <typename E>
        EventSubscriptionId subscribe(void (*callback)(const E&, void*), void* user_data = nullptr) {
            if (callback == nullptr) {
                return invalid_event_subscription_id;
            }
            const auto id = next_subscription_id++;
            channel<E>().subscribers.push_back(typename TypedChannel<E>::Subscriber{
                .id        = id,
                .callback  = callback,
                .user_data = user_data
            });
            return id;
        }

        template <typename E>
        bool unsubscribe(EventSubscriptionId id) noexcept {
            if (id == invalid_event_subscription_id) {
                return false;
            }
            auto* ch = tryChannel<E>();
            if (ch == nullptr) {
                return false;
            }
            for (auto it = ch->subscribers.begin(); it != ch->subscribers.end(); ++it) {
                if (it->id == id && it->callback != nullptr) {
                    if (ch->dispatch_depth > 0u) {
                        it->id           = invalid_event_subscription_id;
                        it->callback     = nullptr;
                        it->user_data    = nullptr;
                        ch->needs_compact = true;
                    }
                    else {
                        ch->subscribers.erase(it);
                    }
                    return true;
                }
            }
            return false;
        }

        template <typename E>
        [[nodiscard]] size_t queuedCount() const noexcept {
            const auto* ch = tryChannel<E>();
            return (ch != nullptr) ? ch->queued.size() : size_t{0u};
        }

        template <typename E>
        [[nodiscard]] size_t subscriberCount() const noexcept {
            const auto* ch = tryChannel<E>();
            if (ch == nullptr) {
                return 0u;
            }
            auto count = size_t{0u};
            for (const auto& s : ch->subscribers) {
                if (s.callback != nullptr) {
                    ++count;
                }
            }
            return count;
        }

        template <typename E>
        void clear() noexcept {
            if (auto* ch = tryChannel<E>()) {
                ch->queued.clear();
            }
        }

        void                 clearAll() noexcept;
        void                 reset() noexcept;
        [[nodiscard]] size_t channelCount() const noexcept;
        [[nodiscard]] size_t totalQueuedCount() const noexcept;
    };
}
