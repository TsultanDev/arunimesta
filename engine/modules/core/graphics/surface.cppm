module;
#include <cstdint>

export module aru.core:graphics.Surface;

import :base.Handle;
import :windowing.Window;

namespace aru::graphics {
    struct SurfaceInternal;
}

export namespace aru::graphics {
    class Instance;
    class Adapter;
    class Device;

    class Surface {
        uint32_t                            surface_id{0u};
        uint64_t                            native_handle{0u};
        Instance*                           owner_instance{};
        void*                               owner_instance_state{};
        aru::windowing::NativeSurfaceHandle window_surface{};

        Surface(uint32_t id_value, uint64_t raw_handle, Instance* instance_ptr, void* instance_state, aru::windowing::NativeSurfaceHandle native_window_surface) noexcept;
        void teardownResources() noexcept;

        friend struct SurfaceInternal;
        friend class Instance;
        friend class Adapter;
        friend class Device;

        public:
        ~Surface() noexcept;

        Surface(const Surface&)            = delete("Pinned engine object; manage via Handle<T>");
        Surface& operator=(const Surface&) = delete("Pinned engine object; manage via Handle<T>");

        Surface(Surface&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Surface& operator=(Surface&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t id() const noexcept;
        [[nodiscard]] bool     isValid() const noexcept;
    };

    using SurfaceHandle = aru::base::Handle<Surface>;
}
