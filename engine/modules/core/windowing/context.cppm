module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

export module aru.core:windowing.Context;

import :base.Owner;
import :base.Error;
import :windowing.Event;
import :windowing.Window;

export namespace aru::windowing {
    namespace handle {
        class Context;
    }

    class Context;
    using ContextOwner = aru::base::Owner<Context>;

    [[nodiscard]] aru::base::Result<ContextOwner> createContext();

    class Context {
        void*                    nativeInstance{};
        std::string              windowClassName{};
        uint32_t                 nextWindowId{1u};
        std::vector<WindowOwner> windows{};
        std::vector<Event>       frameEvents{};

        Context(void* instanceHandle, std::string className) noexcept;

        friend class handle::Context;
        friend aru::base::Result<ContextOwner> createContext();

        public:
        ~Context() noexcept;

        Context(const Context&)            = delete;
        Context& operator=(const Context&) = delete;

        Context(Context&&) noexcept            = delete;
        Context& operator=(Context&&) noexcept = delete;
    };

    namespace handle {
        class Context {
            aru::windowing::Context& baseContext;

            public:
            explicit Context(aru::windowing::Context& target) noexcept;

            Context(const Context&) noexcept = default;
            Context(Context&&) noexcept      = default;

            [[nodiscard]] aru::base::Result<Window> createWindow(const WindowDesc& desc);
            [[nodiscard]] bool                      destroyWindow(uint32_t windowId) noexcept;
            void                                    pollEvents() noexcept;
            void                                    waitEvents(uint32_t timeoutMs = infiniteWaitMs) noexcept;
            [[nodiscard]] std::span<const Event>    events() const noexcept;
            [[nodiscard]] size_t                    windowCount() const noexcept;
        };
    }
}
