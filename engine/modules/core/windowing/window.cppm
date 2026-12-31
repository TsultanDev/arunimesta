module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.core:windowing.Window;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :windowing.Event;
import :windowing.Input;

namespace aru::windowing {
    struct WindowInternal;
}

export namespace aru::windowing {
    struct WindowExtent {
        uint32_t width{0u};
        uint32_t height{0u};

        [[nodiscard]] constexpr bool operator==(const WindowExtent&) const noexcept = default;
    };

    enum class WindowFlag : uint32_t {
        None      = 0x00000000,
        Resizable = 0x00000001,
        Visible   = 0x00000002,
        Centered  = 0x00000004,
        HighDpi   = 0x00000008,
        FlagMax   = 0xFFFFFFFF
    };

    using WindowFlagBits = uint32_t;

    struct WindowDesc {
        std::string                  title{"Arunimesta"};
        WindowExtent                 extent{1280u, 720u};
        aru::base::Flags<WindowFlag> flags{WindowFlag::Resizable | aru::base::Flags<WindowFlag>{WindowFlag::Visible}};
    };

    struct NativeSurfaceHandle {
        aru::base::Platform platform{aru::base::currentPlatform()};
        void*               displayOrInstance{};
        void*               windowOrSurface{};

        [[nodiscard]] constexpr bool isValid() const noexcept {
            return displayOrInstance != nullptr && windowOrSurface != nullptr;
        }
    };

    namespace handle {
        class Window;
        class Context;
    }

    class Context;

    class Window {
        uint32_t            id{0u};
        void*               nativeHandle{};
        void*               nativeInstance{};
        void*               nativeIcon{};
        std::string         title{};
        WindowExtent        clientExtent{};
        bool                closeRequested{false};
        bool                minimized{false};
        bool                focused{false};
        bool                visible{false};
        uint16_t            pendingHighSurrogate{0u};
        InputState          input{};
        std::vector<Event>* eventSink{};

        Window(uint32_t windowId, void* instanceHandle, std::string windowTitle, WindowExtent extent, bool isVisible, std::vector<Event>* sink) noexcept;

        friend struct WindowInternal;
        friend class handle::Window;
        friend class Context;
        friend class handle::Context;

        public:
        ~Window() noexcept;

        Window(const Window&)            = delete;
        Window& operator=(const Window&) = delete;

        Window(Window&&) noexcept            = delete;
        Window& operator=(Window&&) noexcept = delete;
    };

    using WindowOwner = aru::base::Owner<Window>;

    namespace handle {
        class Window {
            aru::windowing::Window& baseWindow;

            public:
            explicit Window(aru::windowing::Window& target) noexcept;

            Window(const Window&) noexcept = default;
            Window(Window&&) noexcept      = default;

            [[nodiscard]] uint32_t                id() const noexcept;
            [[nodiscard]] std::string_view        title() const noexcept;
            [[nodiscard]] aru::base::Result<void> setTitle(std::string_view newTitle);
            [[nodiscard]] aru::base::Result<void> setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8Pixels);
            [[nodiscard]] WindowExtent            extent() const noexcept;
            [[nodiscard]] bool                    shouldClose() const noexcept;
            void                                  requestClose() noexcept;
            [[nodiscard]] bool                    isMinimized() const noexcept;
            [[nodiscard]] bool                    isFocused() const noexcept;
            [[nodiscard]] bool                    isVisible() const noexcept;
            void                                  show() noexcept;
            void                                  hide() noexcept;
            [[nodiscard]] const InputState&       input() const noexcept;
            [[nodiscard]] NativeSurfaceHandle     nativeSurfaceHandle() const noexcept;
        };
    }
}
