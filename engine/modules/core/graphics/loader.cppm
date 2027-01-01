module;
#include <string_view>

export module aru.core:graphics.Loader;

import :base.Handle;
import :base.Error;
import :windowing.DynLib;
import :graphics.Types;

namespace aru::graphics {
    struct LoaderInternal;
}

export namespace aru::graphics {
    class Instance;
    class Loader;
    using LoaderHandle = aru::base::Handle<Loader>;

    [[nodiscard]] aru::base::Result<LoaderHandle> createLoader(std::string_view override_library_path = {});

    class Loader {
        aru::windowing::DynLibHandle library{};
        void*                        native_state{};
        ApiVersion                   runtime_api_version{};

        Loader(aru::windowing::DynLibHandle loaded_library, void* state, ApiVersion api_version) noexcept;

        friend struct LoaderInternal;
        friend class Instance;
        friend aru::base::Result<LoaderHandle> createLoader(std::string_view override_library_path);

        public:
        ~Loader() noexcept;

        Loader(const Loader&)            = delete("Pinned engine object; manage via Handle<T>");
        Loader& operator=(const Loader&) = delete("Pinned engine object; manage via Handle<T>");

        Loader(Loader&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Loader& operator=(Loader&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] bool             isLoaded() const noexcept;
        [[nodiscard]] std::string_view libraryPath() const noexcept;
        [[nodiscard]] ApiVersion       runtimeApiVersion() const noexcept;
    };
}
