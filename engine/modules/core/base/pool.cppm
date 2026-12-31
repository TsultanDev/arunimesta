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
        uint32_t index{invalidIndex};
        uint32_t generation{invalidGeneration};

        [[nodiscard]] constexpr bool isValid() const noexcept {
            return index != invalidIndex && generation != invalidGeneration;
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
        std::vector<uint32_t> freeIndices{};
        size_t                activeCount{0u};

        static constexpr uint32_t nextGeneration(uint32_t current) noexcept {
            ++current;
            return (current == invalidGeneration) ? 1u : current;
        }

        public:
        ResourcePool() = default;

        ~ResourcePool() noexcept {
            clear();
        }

        ResourcePool(const ResourcePool&)            = delete;
        ResourcePool& operator=(const ResourcePool&) = delete;

        ResourcePool(ResourcePool&& other) noexcept
            : slots{std::move(other.slots)},
              freeIndices{std::move(other.freeIndices)},
              activeCount{std::exchange(other.activeCount, 0u)} {}

        ResourcePool& operator=(ResourcePool&& other) noexcept {
            if (this != &other) {
                clear();
                slots       = std::move(other.slots);
                freeIndices = std::move(other.freeIndices);
                activeCount = std::exchange(other.activeCount, 0u);
            }
            return *this;
        }

        template <typename... Args>
        [[nodiscard]] GenerationalHandle<Tag> emplace(Args&&... args) {
            uint32_t index = invalidIndex;
            if (!freeIndices.empty()) {
                index = freeIndices.back();
                freeIndices.pop_back();
                slots[index].data.emplace(std::forward<Args>(args)...);
            }
            else {
                index = static_cast<uint32_t>(slots.size());
                Slot slot{};
                slot.data.emplace(std::forward<Args>(args)...);
                // Reserve freeIndices before pushing into slots so destroy() and clear() never allocate.
                if (freeIndices.capacity() < slots.size() + 1u) {
                    freeIndices.reserve(slots.size() + 1u);
                }
                slots.push_back(std::move(slot));
            }

            ++activeCount;
            return GenerationalHandle<Tag>{
                .index      = index,
                .generation = slots[index].generation
            };
        }

        [[nodiscard]] bool isAlive(GenerationalHandle<Tag> handle) const noexcept {
            if (!handle.isValid() || handle.index >= slots.size()) {
                return false;
            }
            const Slot& slot = slots[handle.index];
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
            Data* ptr = get(handle);
            if (ptr == nullptr) {
                return makeUnexpected(ErrorCode::InvalidHandle, "Handle is invalid or expired");
            }
            return std::ref(*ptr);
        }

        [[nodiscard]] Result<std::reference_wrapper<const Data>> getChecked(GenerationalHandle<Tag> handle) const {
            const Data* ptr = get(handle);
            if (ptr == nullptr) {
                return makeUnexpected(ErrorCode::InvalidHandle, "Handle is invalid or expired");
            }
            return std::cref(*ptr);
        }

        [[nodiscard]] bool destroy(GenerationalHandle<Tag> handle) noexcept {
            if (!isAlive(handle)) {
                return false;
            }

            Slot& slot = slots[handle.index];
            slot.data.reset();
            slot.generation = nextGeneration(slot.generation);
            freeIndices.push_back(handle.index);
            --activeCount;
            return true;
        }

        void clear() noexcept {
            for (size_t i = slots.size(); i > 0u; --i) {
                Slot& slot = slots[i - 1u];
                if (slot.data.has_value()) {
                    slot.data.reset();
                    slot.generation = nextGeneration(slot.generation);
                }
            }

            freeIndices.clear();
            for (size_t i = slots.size(); i > 0u; --i) {
                freeIndices.push_back(static_cast<uint32_t>(i - 1u));
            }
            activeCount = 0u;
        }

        template <typename Fn>
        void forEachAlive(Fn&& fn) {
            for (size_t i = 0u; i < slots.size(); ++i) {
                if (slots[i].data.has_value()) {
                    const GenerationalHandle<Tag> handle{
                        .index      = static_cast<uint32_t>(i),
                        .generation = slots[i].generation
                    };
                    fn(handle, *slots[i].data);
                }
            }
        }

        template <typename Fn>
        void forEachAlive(Fn&& fn) const {
            for (size_t i = 0u; i < slots.size(); ++i) {
                if (slots[i].data.has_value()) {
                    const GenerationalHandle<Tag> handle{
                        .index      = static_cast<uint32_t>(i),
                        .generation = slots[i].generation
                    };
                    fn(handle, *slots[i].data);
                }
            }
        }

        [[nodiscard]] size_t size() const noexcept { return activeCount; }
        [[nodiscard]] size_t capacity() const noexcept { return slots.size(); }
        [[nodiscard]] bool   empty() const noexcept { return activeCount == 0u; }
    };
}
