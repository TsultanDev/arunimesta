module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

export module aru.core:windowing.Context;

import :base.Handle;
import :base.Error;
import :windowing.Event;
import :windowing.Window;

namespace aru::windowing {
    struct ContextInternal;
}

export namespace aru::windowing {
    class Context;
    using ContextHandle = aru::base::Handle<Context>;

    [[nodiscard]] aru::base::Result<ContextHandle> createContext();

    class Context {
        void*                native_instance{};
        std::string          window_class_name{};
        uint32_t             next_window_id{1u};
        std::vector<Window*> windows{};
        std::vector<Event>   frame_events{};

        Context(void* instance_handle, std::string class_name) noexcept;

        friend struct ContextInternal;
        friend aru::base::Result<ContextHandle> createContext();

        public:
        ~Context() noexcept;

        Context(const Context&)            = delete("Pinned engine object; manage via Handle<T>");
        Context& operator=(const Context&) = delete("Pinned engine object; manage via Handle<T>");

        Context(Context&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Context& operator=(Context&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<WindowHandle> createWindow(const WindowDesc& desc);
        void                                          pollEvents() noexcept;
        void                                          waitEvents(uint32_t timeout_ms = infinite_wait_ms) noexcept;
        [[nodiscard]] std::span<const Event>          events() const noexcept;
        [[nodiscard]] size_t                          windowCount() const noexcept;
    };
}

namespace aru::windowing {
    struct ContextInternal {
        static void detachWindow(Context& context, Window* window) noexcept;
    };
}
