module;
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module aru.core:windowing.Window;

import :base.Types;
import :base.Handle;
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
        void*               display_or_instance{};
        void*               window_or_surface{};

        [[nodiscard]] constexpr bool isValid() const noexcept {
            return display_or_instance != nullptr && window_or_surface != nullptr;
        }
    };

    class Context;

    class Window {
        uint32_t            window_id{0u};
        void*               native_handle{};
        void*               native_instance{};
        void*               native_icon{};
        std::string         window_title{};
        WindowExtent        client_extent{};
        bool                close_requested{false};
        bool                minimized{false};
        bool                focused{false};
        bool                visible{false};
        uint16_t            pending_high_surrogate{0u};
        InputState          input_state{};
        Context*            owner_context{};
        std::vector<Event>* event_sink{};

        Window(uint32_t id_value, void* instance_handle, std::string title_value, WindowExtent extent_value, bool is_visible, Context* context_ptr, std::vector<Event>* sink) noexcept;

        friend struct WindowInternal;
        friend class Context;

        public:
        ~Window() noexcept;

        Window(const Window&)            = delete("Pinned engine object; manage via Handle<T>");
        Window& operator=(const Window&) = delete("Pinned engine object; manage via Handle<T>");

        Window(Window&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Window& operator=(Window&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] uint32_t                id() const noexcept;
        [[nodiscard]] std::string_view        title() const noexcept;
        [[nodiscard]] aru::base::Result<void> setTitle(std::string_view new_title);
        [[nodiscard]] aru::base::Result<void> setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8_pixels);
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

    using WindowHandle = aru::base::Handle<Window>;
}
