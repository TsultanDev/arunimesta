module;
#include <memory>
#include <type_traits>

export module aru.core:base.Handle;

export namespace aru::base {
    template <typename T>
    using Handle = std::unique_ptr<T>;

    template <typename T>
    concept PinnedObject = (!std::is_copy_constructible_v<T>) && (!std::is_copy_assignable_v<T>) && (!std::is_move_constructible_v<T>) && (!std::is_move_assignable_v<T>);

    template <typename T>
    [[nodiscard]] Handle<T> adoptHandle(T* raw) noexcept {
        return Handle<T>(raw);
    }
}
