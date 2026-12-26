module;
#include <expected>
#include <string>
#include <string_view>
#include <type_traits>

export module aru.core:windowing.DynLib;

import :base.Owner;
import :base.Error;

export namespace aru::windowing {
    namespace handle {
        class DynLib;
    }

    class DynLib;
    using DynLibOwner = aru::base::Owner<DynLib>;

    [[nodiscard]] aru::base::Result<DynLibOwner> loadDynLib(std::string_view libraryName);

    class DynLib {
        void*       nativeHandle{};
        std::string libraryPath{};

        DynLib(void* rawHandle, std::string path) noexcept;

        friend class handle::DynLib;
        friend aru::base::Result<DynLibOwner> loadDynLib(std::string_view libraryName);

        public:
        ~DynLib() noexcept;

        DynLib(const DynLib&)            = delete;
        DynLib& operator=(const DynLib&) = delete;

        DynLib(DynLib&&) noexcept            = delete;
        DynLib& operator=(DynLib&&) noexcept = delete;
    };

    namespace handle {
        class DynLib {
            aru::windowing::DynLib& baseDynLib;

            public:
            explicit DynLib(aru::windowing::DynLib& target) noexcept;

            DynLib(const DynLib&) noexcept = default;
            DynLib(DynLib&&) noexcept      = default;

            [[nodiscard]] bool                   isLoaded() const noexcept;
            [[nodiscard]] std::string_view       path() const noexcept;
            [[nodiscard]] aru::base::Result<void*> symbolRaw(std::string_view symbolName) const;

            template <typename FnPtr>
            [[nodiscard]] aru::base::Result<FnPtr> symbol(std::string_view symbolName) const {
                static_assert(std::is_pointer_v<FnPtr>, "handle::DynLib::symbol requires a pointer type");
                const aru::base::Result<void*> rawResult = symbolRaw(symbolName);
                if (!rawResult.has_value()) {
                    return std::unexpected(rawResult.error());
                }
                return reinterpret_cast<FnPtr>(rawResult.value());
            }
        };
    }
}
