module;
#include <cstdint>

export module aru.core:graphics.Surface;

import :base.Owner;
import :windowing.Window;

namespace aru::graphics {
    struct SurfaceInternal;
}

export namespace aru::graphics {
    namespace handle {
        class Surface;
        class Instance;
        class Adapter;
        class Device;
    }

    class Instance;
    class Adapter;
    class Device;

    class Surface {
        uint32_t                            id{0u};
        uint64_t                            nativeHandle{0u};
        void*                               ownerInstanceState{};
        aru::windowing::NativeSurfaceHandle windowSurface{};

        Surface(uint32_t surfaceId, uint64_t rawHandle, void* instanceState, aru::windowing::NativeSurfaceHandle nativeWindowSurface) noexcept;

        friend struct SurfaceInternal;
        friend class handle::Surface;
        friend class handle::Instance;
        friend class handle::Adapter;
        friend class handle::Device;
        friend class Instance;
        friend class Adapter;
        friend class Device;

        public:
        ~Surface() noexcept;

        Surface(const Surface&)            = delete;
        Surface& operator=(const Surface&) = delete;

        Surface(Surface&&) noexcept            = delete;
        Surface& operator=(Surface&&) noexcept = delete;
    };

    using SurfaceOwner = aru::base::Owner<Surface>;

    namespace handle {
        class Surface {
            aru::graphics::Surface& baseSurface;

            friend class Adapter;
            friend class Device;
            friend class Instance;

            public:
            explicit Surface(aru::graphics::Surface& target) noexcept;

            Surface(const Surface&) noexcept = default;
            Surface(Surface&&) noexcept      = default;

            [[nodiscard]] uint32_t id() const noexcept;
            [[nodiscard]] bool     isValid() const noexcept;
        };
    }
}
