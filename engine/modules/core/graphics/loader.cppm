module;
#include <string_view>

export module aru.core:graphics.Loader;

import :base.Owner;
import :base.Error;
import :windowing.DynLib;
import :graphics.Types;

namespace aru::graphics {
    struct LoaderInternal;
}

export namespace aru::graphics {
    namespace handle {
        class Loader;
        class Instance;
    }

    class Instance;
    class Loader;
    using LoaderOwner = aru::base::Owner<Loader>;

    [[nodiscard]] aru::base::Result<LoaderOwner> createLoader(std::string_view overrideLibraryPath = {});

    class Loader {
        aru::windowing::DynLibHandle library{};
        void*                        nativeState{};
        ApiVersion                   runtimeApiVersion{};

        Loader(aru::windowing::DynLibHandle loadedLibrary, void* state, ApiVersion apiVersion) noexcept;

        friend struct LoaderInternal;
        friend class handle::Loader;
        friend class Instance;
        friend class handle::Instance;
        friend aru::base::Result<LoaderOwner> createLoader(std::string_view overrideLibraryPath);

        public:
        ~Loader() noexcept;

        Loader(const Loader&)            = delete;
        Loader& operator=(const Loader&) = delete;

        Loader(Loader&&) noexcept            = delete;
        Loader& operator=(Loader&&) noexcept = delete;
    };

    namespace handle {
        class Loader {
            aru::graphics::Loader& baseLoader;

            public:
            explicit Loader(aru::graphics::Loader& target) noexcept;

            Loader(const Loader&) noexcept = default;
            Loader(Loader&&) noexcept      = default;

            [[nodiscard]] bool             isLoaded() const noexcept;
            [[nodiscard]] std::string_view libraryPath() const noexcept;
            [[nodiscard]] ApiVersion       runtimeApiVersion() const noexcept;
        };
    }
}
