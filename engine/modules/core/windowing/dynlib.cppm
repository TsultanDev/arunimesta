module;
#include <expected>
#include <string>
#include <string_view>
#include <type_traits>

export module aru.core:windowing.DynLib;

import :base.Handle;
import :base.Error;

export namespace aru::windowing {
    class DynLib;
    using DynLibHandle = aru::base::Handle<DynLib>;

    [[nodiscard]] aru::base::Result<DynLibHandle> loadDynLib(std::string_view library_name);

    class DynLib {
        void*       native_handle{};
        std::string library_path{};

        DynLib(void* raw_handle, std::string path) noexcept;

        friend aru::base::Result<DynLibHandle> loadDynLib(std::string_view library_name);

        public:
        ~DynLib() noexcept;

        DynLib(const DynLib&)            = delete("Pinned engine object; manage via Handle<T>");
        DynLib& operator=(const DynLib&) = delete("Pinned engine object; manage via Handle<T>");

        DynLib(DynLib&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        DynLib& operator=(DynLib&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] bool                   isLoaded() const noexcept;
        [[nodiscard]] std::string_view       path() const noexcept;
        [[nodiscard]] aru::base::Result<void*> symbolRaw(std::string_view symbol_name) const;

        template <typename FnPtr>
        [[nodiscard]] aru::base::Result<FnPtr> symbol(std::string_view symbol_name) const {
            static_assert(std::is_pointer_v<FnPtr>, "DynLib::symbol requires a pointer type");
            const auto raw_result = symbolRaw(symbol_name);
            if (!raw_result.has_value()) {
                return std::unexpected(raw_result.error());
            }
            return reinterpret_cast<FnPtr>(raw_result.value());
        }
    };
}
