module;
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

export module aru.core:base.Pool;

import :base.Types;
import :base.Error;

export namespace aru::base {
    template <typename Tag>
    struct GenerationalHandle {
        uint32_t index{invalid_index};
        uint32_t generation{invalid_generation};

        [[nodiscard]] constexpr bool isValid() const noexcept {
            return index != invalid_index && generation != invalid_generation;
        }

        [[nodiscard]] constexpr bool operator==(const GenerationalHandle&) const noexcept = default;
    };

    template <typename Data, typename Tag>
    class ResourcePool {
        struct Slot {
            std::optional<Data> data{};
            uint32_t            generation{1u};
        };

        std::vector<Slot>     slots{};
        std::vector<uint32_t> free_indices{};
        size_t                active_count{0u};

        static constexpr uint32_t nextGeneration(uint32_t current) noexcept {
            ++current;
            return (current == invalid_generation) ? 1u : current;
        }

        public:
        ResourcePool() = default;

        ~ResourcePool() noexcept {
            clear();
        }

        ResourcePool(const ResourcePool&)            = delete("ResourcePool is non-copyable; move instead");
        ResourcePool& operator=(const ResourcePool&) = delete("ResourcePool is non-copyable; move instead");

        ResourcePool(ResourcePool&& other) noexcept
            : slots{std::move(other.slots)},
              free_indices{std::move(other.free_indices)},
              active_count{std::exchange(other.active_count, 0u)} {}

        ResourcePool& operator=(ResourcePool&& other) noexcept {
            if (this != &other) {
                clear();
                slots        = std::move(other.slots);
                free_indices = std::move(other.free_indices);
                active_count = std::exchange(other.active_count, 0u);
            }
            return *this;
        }

        template <typename... Args>
        [[nodiscard]] GenerationalHandle<Tag> emplace(Args&&... args) {
            auto index = uint32_t{invalid_index};
            if (!free_indices.empty()) {
                index = free_indices.back();
                free_indices.pop_back();
                slots[index].data.emplace(std::forward<Args>(args)...);
            }
            else {
                index     = static_cast<uint32_t>(slots.size());
                auto slot = Slot{};
                slot.data.emplace(std::forward<Args>(args)...);
                // Reserve free_indices before pushing into slots so destroy() and clear() never allocate.
                if (free_indices.capacity() < slots.size() + 1u) {
                    free_indices.reserve(slots.size() + 1u);
                }
                slots.push_back(std::move(slot));
            }

            ++active_count;
            return GenerationalHandle<Tag>{
                .index      = index,
                .generation = slots[index].generation
            };
        }

        [[nodiscard]] bool isAlive(GenerationalHandle<Tag> handle) const noexcept {
            if (!handle.isValid() || handle.index >= slots.size()) {
                return false;
            }
            const auto& slot = slots[handle.index];
            return slot.data.has_value() && slot.generation == handle.generation;
        }

        [[nodiscard]] Data* get(GenerationalHandle<Tag> handle) noexcept {
            if (!isAlive(handle)) {
                return nullptr;
            }
            return &(*slots[handle.index].data);
        }

        [[nodiscard]] const Data* get(GenerationalHandle<Tag> handle) const noexcept {
            if (!isAlive(handle)) {
                return nullptr;
            }
            return &(*slots[handle.index].data);
        }

        [[nodiscard]] Result<std::reference_wrapper<Data>> getChecked(GenerationalHandle<Tag> handle) {
            auto* ptr = get(handle);
            if (ptr == nullptr) {
                return makeUnexpected(ErrorCode::InvalidHandle, "Handle is invalid or expired");
            }
            return std::ref(*ptr);
        }

        [[nodiscard]] Result<std::reference_wrapper<const Data>> getChecked(GenerationalHandle<Tag> handle) const {
            const auto* ptr = get(handle);
            if (ptr == nullptr) {
                return makeUnexpected(ErrorCode::InvalidHandle, "Handle is invalid or expired");
            }
            return std::cref(*ptr);
        }

        [[nodiscard]] bool destroy(GenerationalHandle<Tag> handle) noexcept {
            if (!isAlive(handle)) {
                return false;
            }

            auto& slot = slots[handle.index];
            slot.data.reset();
            slot.generation = nextGeneration(slot.generation);
            free_indices.push_back(handle.index);
            --active_count;
            return true;
        }

        void clear() noexcept {
            for (auto i = slots.size(); i > 0u; --i) {
                auto& slot = slots[i - 1u];
                if (slot.data.has_value()) {
                    slot.data.reset();
                    slot.generation = nextGeneration(slot.generation);
                }
            }

            free_indices.clear();
            for (auto i = slots.size(); i > 0u; --i) {
                free_indices.push_back(static_cast<uint32_t>(i - 1u));
            }
            active_count = 0u;
        }

        template <typename Fn>
        void forEachAlive(Fn&& fn) {
            for (auto i = size_t{0u}; i < slots.size(); ++i) {
                if (slots[i].data.has_value()) {
                    const auto handle = GenerationalHandle<Tag>{
                        .index      = static_cast<uint32_t>(i),
                        .generation = slots[i].generation
                    };
                    fn(handle, *slots[i].data);
                }
            }
        }

        template <typename Fn>
        void forEachAlive(Fn&& fn) const {
            for (auto i = size_t{0u}; i < slots.size(); ++i) {
                if (slots[i].data.has_value()) {
                    const auto handle = GenerationalHandle<Tag>{
                        .index      = static_cast<uint32_t>(i),
                        .generation = slots[i].generation
                    };
                    fn(handle, *slots[i].data);
                }
            }
        }

        [[nodiscard]] size_t size() const noexcept { return active_count; }
        [[nodiscard]] size_t capacity() const noexcept { return slots.size(); }
        [[nodiscard]] bool   empty() const noexcept { return active_count == 0u; }
    };
}
