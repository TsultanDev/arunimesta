module;
#include <memory>
#include <type_traits>

export module aru.core:base.Owner;

export namespace aru::base {
    template <typename T>
    using Owner = std::unique_ptr<T>;

    template <typename T>
    concept PinnedDataClass = (!std::is_copy_constructible_v<T>) && (!std::is_copy_assignable_v<T>) && (!std::is_move_constructible_v<T>) && (!std::is_move_assignable_v<T>);

    template <typename T>
    [[nodiscard]] Owner<T> adoptOwner(T* raw) noexcept {
        return Owner<T>(raw);
    }
}
