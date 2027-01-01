export module aru.core:base.Owner;

export import :base.Handle;

// Transitional bridge kept until Stages 3-5 complete the Handle<T> migration.
export namespace aru::base {
    template <typename T>
    using Owner = Handle<T>;

    template <typename T>
    concept PinnedDataClass = PinnedObject<T>;

    template <typename T>
    [[nodiscard]] Owner<T> adoptOwner(T* raw) noexcept {
        return adoptHandle(raw);
    }
}
