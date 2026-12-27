module;
#include "win32_internal.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Error;
import :windowing.Event;
import :windowing.Input;
import :windowing.Window;

namespace aru::windowing {
    struct WindowInternal {
        static void setNativeHandle(Window& window, void* handle) noexcept {
            window.nativeHandle = handle;
        }

        static void pushEvent(Window& window, Event event) noexcept {
            if (window.eventSink != nullptr) {
                event.windowId = window.id;
                window.eventSink->push_back(event);
            }
        }

        static void handleClose(Window& window) noexcept {
            window.closeRequested = true;
            pushEvent(window, Event{.type = EventType::WindowCloseRequested});
        }

        static void handleSize(Window& window, uint32_t width, uint32_t height, bool isMinimized) noexcept {
            const bool wasMinimized = window.minimized;
            window.minimized        = isMinimized;
            window.clientExtent     = WindowExtent{.width = width, .height = height};

            if (isMinimized) {
                if (!wasMinimized) {
                    pushEvent(window, Event{.type = EventType::WindowMinimized, .width = width, .height = height});
                }
            }
            else {
                if (wasMinimized) {
                    pushEvent(window, Event{.type = EventType::WindowRestored, .width = width, .height = height});
                }
                pushEvent(window, Event{.type = EventType::WindowResized, .width = width, .height = height});
            }
        }

        static void handleFocus(Window& window, bool isFocused) noexcept {
            window.focused = isFocused;
            pushEvent(window, Event{.type = isFocused ? EventType::WindowFocused : EventType::WindowUnfocused});
        }

        static void handleChar(Window& window, uint16_t unit, KeyModifierFlagBits modifiers) noexcept {
            if (unit < 0x20u || unit == 0x7Fu) {
                window.pendingHighSurrogate = 0u;
                return;
            }
            if (unit >= 0xD800u && unit <= 0xDBFFu) {
                window.pendingHighSurrogate = unit;
                return;
            }
            if (unit >= 0xDC00u && unit <= 0xDFFFu) {
                if (window.pendingHighSurrogate == 0u) {
                    return;
                }
                const uint32_t high         = static_cast<uint32_t>(window.pendingHighSurrogate);
                const uint32_t low          = static_cast<uint32_t>(unit);
                window.pendingHighSurrogate = 0u;
                const uint32_t scalar       = 0x10000u + (((high - 0xD800u) << 10u) | (low - 0xDC00u));
                pushEvent(window, Event{
                    .type      = EventType::TextInput,
                    .modifiers = modifiers,
                    .codepoint = scalar
                });
                return;
            }

            window.pendingHighSurrogate = 0u;
            pushEvent(window, Event{
                .type      = EventType::TextInput,
                .modifiers = modifiers,
                .codepoint = static_cast<uint32_t>(unit)
            });
        }
    };

    namespace {
        [[nodiscard]] KeyModifierFlagBits queryModifiers() noexcept {
            KeyModifierFlagBits bits = static_cast<KeyModifierFlagBits>(KeyModifier::None);
            if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
                bits |= static_cast<KeyModifierFlagBits>(KeyModifier::Shift);
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                bits |= static_cast<KeyModifierFlagBits>(KeyModifier::Control);
            }
            if ((GetKeyState(VK_MENU) & 0x8000) != 0) {
                bits |= static_cast<KeyModifierFlagBits>(KeyModifier::Alt);
            }
            if ((GetKeyState(VK_LWIN) & 0x8000) != 0 || (GetKeyState(VK_RWIN) & 0x8000) != 0) {
                bits |= static_cast<KeyModifierFlagBits>(KeyModifier::Super);
            }
            return bits;
        }

        [[nodiscard]] KeyCode mapVirtualKey(WPARAM wParam, LPARAM lParam) noexcept {
            const UINT virtualKey = static_cast<UINT>(wParam);
            const bool extended   = (lParam & (static_cast<LPARAM>(1) << 24)) != 0;
            const UINT scanCode   = static_cast<UINT>((lParam >> 16) & 0xFF);

            if (virtualKey >= 'A' && virtualKey <= 'Z') {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::A) + (virtualKey - 'A'));
            }
            if (virtualKey >= '0' && virtualKey <= '9') {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::Num0) + (virtualKey - '0'));
            }
            if (virtualKey >= VK_F1 && virtualKey <= VK_F12) {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::F1) + (virtualKey - VK_F1));
            }

            switch (virtualKey) {
                case VK_ESCAPE:
                    return KeyCode::Escape;
                case VK_RETURN:
                    return KeyCode::Enter;
                case VK_SPACE:
                    return KeyCode::Space;
                case VK_TAB:
                    return KeyCode::Tab;
                case VK_BACK:
                    return KeyCode::Backspace;
                case VK_LEFT:
                    return KeyCode::Left;
                case VK_RIGHT:
                    return KeyCode::Right;
                case VK_UP:
                    return KeyCode::Up;
                case VK_DOWN:
                    return KeyCode::Down;
                case VK_SHIFT: {
                    const UINT mapped = MapVirtualKeyW(scanCode, MAPVK_VSC_TO_VK_EX);
                    return (mapped == VK_RSHIFT) ? KeyCode::RightShift : KeyCode::LeftShift;
                }
                case VK_LSHIFT:
                    return KeyCode::LeftShift;
                case VK_RSHIFT:
                    return KeyCode::RightShift;
                case VK_CONTROL:
                    return extended ? KeyCode::RightControl : KeyCode::LeftControl;
                case VK_LCONTROL:
                    return KeyCode::LeftControl;
                case VK_RCONTROL:
                    return KeyCode::RightControl;
                case VK_MENU:
                    return extended ? KeyCode::RightAlt : KeyCode::LeftAlt;
                case VK_LMENU:
                    return KeyCode::LeftAlt;
                case VK_RMENU:
                    return KeyCode::RightAlt;
                default:
                    return KeyCode::Unknown;
            }
        }

        [[nodiscard]] int32_t unpackCoordX(LPARAM lParam) noexcept {
            return static_cast<int32_t>(static_cast<int16_t>(LOWORD(lParam)));
        }

        [[nodiscard]] int32_t unpackCoordY(LPARAM lParam) noexcept {
            return static_cast<int32_t>(static_cast<int16_t>(HIWORD(lParam)));
        }
    }

    Window::Window(uint32_t windowId, void* instanceHandle, std::string windowTitle, WindowExtent extent, bool isVisible, std::vector<Event>* sink) noexcept
        : id{windowId},
          nativeInstance{instanceHandle},
          title{std::move(windowTitle)},
          clientExtent{extent},
          visible{isVisible},
          eventSink{sink} {}

    Window::~Window() noexcept {
        if (nativeHandle != nullptr) {
            HWND hwnd = static_cast<HWND>(nativeHandle);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            DestroyWindow(hwnd);
            nativeHandle = nullptr;
        }
        eventSink = nullptr;
    }

    handle::Window::Window(aru::windowing::Window& target) noexcept
        : baseWindow{target} {}

    uint32_t handle::Window::id() const noexcept {
        return baseWindow.id;
    }

    std::string_view handle::Window::title() const noexcept {
        return baseWindow.title;
    }

    aru::base::Result<void> handle::Window::setTitle(std::string_view newTitle) {
        if (baseWindow.nativeHandle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Window native handle is not initialized");
        }

        const std::optional<std::wstring> wideTitle = win32::utf8ToWide(newTitle);
        if (!wideTitle.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window title is not valid UTF-8");
        }

        if (SetWindowTextW(static_cast<HWND>(baseWindow.nativeHandle), wideTitle->c_str()) == 0) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to update window title", static_cast<int64_t>(errorCode));
        }

        baseWindow.title.assign(newTitle);
        return {};
    }

    WindowExtent handle::Window::extent() const noexcept {
        return baseWindow.clientExtent;
    }

    bool handle::Window::shouldClose() const noexcept {
        return baseWindow.closeRequested;
    }

    void handle::Window::requestClose() noexcept {
        baseWindow.closeRequested = true;
    }

    bool handle::Window::isMinimized() const noexcept {
        return baseWindow.minimized;
    }

    bool handle::Window::isFocused() const noexcept {
        return baseWindow.focused;
    }

    bool handle::Window::isVisible() const noexcept {
        return baseWindow.visible;
    }

    void handle::Window::show() noexcept {
        if (baseWindow.nativeHandle != nullptr) {
            ShowWindow(static_cast<HWND>(baseWindow.nativeHandle), SW_SHOW);
            baseWindow.visible = true;
        }
    }

    void handle::Window::hide() noexcept {
        if (baseWindow.nativeHandle != nullptr) {
            ShowWindow(static_cast<HWND>(baseWindow.nativeHandle), SW_HIDE);
            baseWindow.visible = false;
        }
    }

    const InputState& handle::Window::input() const noexcept {
        return baseWindow.input;
    }

    NativeSurfaceHandle handle::Window::nativeSurfaceHandle() const noexcept {
        return NativeSurfaceHandle{
            .platform          = aru::base::currentPlatform(),
            .displayOrInstance = baseWindow.nativeInstance,
            .windowOrSurface   = baseWindow.nativeHandle
        };
    }
}

extern "C" LRESULT CALLBACK aruWin32WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    using aru::windowing::Event;
    using aru::windowing::EventType;
    using aru::windowing::KeyCode;
    using aru::windowing::MouseButton;
    using aru::windowing::Window;
    using aru::windowing::WindowInternal;

    if (msg == WM_NCCREATE) {
        const auto* createStruct = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto*       window       = static_cast<Window*>(createStruct->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        if (window != nullptr) {
            WindowInternal::setNativeHandle(*window, static_cast<void*>(hwnd));
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (window == nullptr) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_NCDESTROY: {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            WindowInternal::setNativeHandle(*window, nullptr);
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_CLOSE: {
            WindowInternal::handleClose(*window);
            return 0;
        }
        case WM_SIZE: {
            const uint32_t width       = static_cast<uint32_t>(LOWORD(lParam));
            const uint32_t height      = static_cast<uint32_t>(HIWORD(lParam));
            const bool     isMinimized = (wParam == SIZE_MINIMIZED) || (width == 0u) || (height == 0u);
            WindowInternal::handleSize(*window, width, height, isMinimized);
            return 0;
        }
        case WM_SETFOCUS: {
            WindowInternal::handleFocus(*window, true);
            return 0;
        }
        case WM_KILLFOCUS: {
            WindowInternal::handleFocus(*window, false);
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            const KeyCode key = aru::windowing::mapVirtualKey(wParam, lParam);
            if (key != KeyCode::Unknown) {
                const bool repeated = (lParam & (static_cast<LPARAM>(1) << 30)) != 0;
                WindowInternal::pushEvent(*window, Event{
                    .type      = EventType::KeyDown,
                    .key       = key,
                    .modifiers = aru::windowing::queryModifiers(),
                    .repeated  = repeated
                });
            }
            return (msg == WM_SYSKEYDOWN) ? DefWindowProcW(hwnd, msg, wParam, lParam) : 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            const KeyCode key = aru::windowing::mapVirtualKey(wParam, lParam);
            if (key != KeyCode::Unknown) {
                WindowInternal::pushEvent(*window, Event{
                    .type      = EventType::KeyUp,
                    .key       = key,
                    .modifiers = aru::windowing::queryModifiers()
                });
            }
            return (msg == WM_SYSKEYUP) ? DefWindowProcW(hwnd, msg, wParam, lParam) : 0;
        }
        case WM_CHAR: {
            const uint16_t unit = static_cast<uint16_t>(wParam);
            WindowInternal::handleChar(*window, unit, aru::windowing::queryModifiers());
            return 0;
        }
        case WM_MOUSEMOVE: {
            WindowInternal::pushEvent(*window, Event{
                .type      = EventType::MouseMoved,
                .modifiers = aru::windowing::queryModifiers(),
                .mouseX    = aru::windowing::unpackCoordX(lParam),
                .mouseY    = aru::windowing::unpackCoordY(lParam)
            });
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type        = (msg == WM_LBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers   = aru::windowing::queryModifiers(),
                .mouseButton = MouseButton::Left,
                .mouseX      = aru::windowing::unpackCoordX(lParam),
                .mouseY      = aru::windowing::unpackCoordY(lParam)
            });
            return 0;
        }
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type        = (msg == WM_RBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers   = aru::windowing::queryModifiers(),
                .mouseButton = MouseButton::Right,
                .mouseX      = aru::windowing::unpackCoordX(lParam),
                .mouseY      = aru::windowing::unpackCoordY(lParam)
            });
            return 0;
        }
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type        = (msg == WM_MBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers   = aru::windowing::queryModifiers(),
                .mouseButton = MouseButton::Middle,
                .mouseX      = aru::windowing::unpackCoordX(lParam),
                .mouseY      = aru::windowing::unpackCoordY(lParam)
            });
            return 0;
        }
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP: {
            const UINT        xButton = GET_XBUTTON_WPARAM(wParam);
            const MouseButton button  = (xButton == XBUTTON2) ? MouseButton::Extra2 : MouseButton::Extra1;
            WindowInternal::pushEvent(*window, Event{
                .type        = (msg == WM_XBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers   = aru::windowing::queryModifiers(),
                .mouseButton = button,
                .mouseX      = aru::windowing::unpackCoordX(lParam),
                .mouseY      = aru::windowing::unpackCoordY(lParam)
            });
            return TRUE;
        }
        case WM_MOUSEWHEEL: {
            POINT cursorPos{
                .x = static_cast<LONG>(aru::windowing::unpackCoordX(lParam)),
                .y = static_cast<LONG>(aru::windowing::unpackCoordY(lParam))
            };
            ScreenToClient(hwnd, &cursorPos);
            const float scrollY = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / 120.0f;
            WindowInternal::pushEvent(*window, Event{
                .type         = EventType::MouseScrolled,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouseX       = static_cast<int32_t>(cursorPos.x),
                .mouseY       = static_cast<int32_t>(cursorPos.y),
                .scrollDeltaY = scrollY
            });
            return 0;
        }
        case WM_MOUSEHWHEEL: {
            POINT cursorPos{
                .x = static_cast<LONG>(aru::windowing::unpackCoordX(lParam)),
                .y = static_cast<LONG>(aru::windowing::unpackCoordY(lParam))
            };
            ScreenToClient(hwnd, &cursorPos);
            const float scrollX = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / 120.0f;
            WindowInternal::pushEvent(*window, Event{
                .type         = EventType::MouseScrolled,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouseX       = static_cast<int32_t>(cursorPos.x),
                .mouseY       = static_cast<int32_t>(cursorPos.y),
                .scrollDeltaX = scrollX
            });
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}
