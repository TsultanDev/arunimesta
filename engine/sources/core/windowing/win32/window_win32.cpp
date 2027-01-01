module;
#include "win32_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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
import :windowing.Context;

namespace aru::windowing {
    struct WindowInternal {
        static void setNativeHandle(Window& window, void* handle) noexcept {
            window.native_handle = handle;
        }

        static void pushEvent(Window& window, Event event) noexcept {
            if (window.event_sink != nullptr) {
                event.window_id = window.window_id;
                window.event_sink->push_back(event);
            }
        }

        static void handleClose(Window& window) noexcept {
            window.close_requested = true;
            pushEvent(window, Event{.type = EventType::WindowCloseRequested});
        }

        static void handleSize(Window& window, uint32_t width, uint32_t height, bool is_minimized) noexcept {
            const auto was_minimized = window.minimized;
            window.minimized         = is_minimized;
            window.client_extent     = WindowExtent{.width = width, .height = height};

            if (is_minimized) {
                if (!was_minimized) {
                    pushEvent(window, Event{.type = EventType::WindowMinimized, .width = width, .height = height});
                }
            }
            else {
                if (was_minimized) {
                    pushEvent(window, Event{.type = EventType::WindowRestored, .width = width, .height = height});
                }
                pushEvent(window, Event{.type = EventType::WindowResized, .width = width, .height = height});
            }
        }

        static void handleFocus(Window& window, bool is_focused) noexcept {
            window.focused = is_focused;
            pushEvent(window, Event{.type = is_focused ? EventType::WindowFocused : EventType::WindowUnfocused});
        }

        static void handleChar(Window& window, uint16_t unit, KeyModifierFlagBits modifiers) noexcept {
            if (unit < 0x20u || unit == 0x7Fu) {
                window.pending_high_surrogate = 0u;
                return;
            }
            if (unit >= 0xD800u && unit <= 0xDBFFu) {
                window.pending_high_surrogate = unit;
                return;
            }
            if (unit >= 0xDC00u && unit <= 0xDFFFu) {
                if (window.pending_high_surrogate == 0u) {
                    return;
                }
                const auto high               = static_cast<uint32_t>(window.pending_high_surrogate);
                const auto low                = static_cast<uint32_t>(unit);
                window.pending_high_surrogate = 0u;
                const auto scalar             = uint32_t{0x10000u + (((high - 0xD800u) << 10u) | (low - 0xDC00u))};
                pushEvent(window, Event{
                    .type      = EventType::TextInput,
                    .modifiers = modifiers,
                    .codepoint = scalar
                });
                return;
            }

            window.pending_high_surrogate = 0u;
            pushEvent(window, Event{
                .type      = EventType::TextInput,
                .modifiers = modifiers,
                .codepoint = static_cast<uint32_t>(unit)
            });
        }
    };

    namespace {
        [[nodiscard]] KeyModifierFlagBits queryModifiers() noexcept {
            auto bits = static_cast<KeyModifierFlagBits>(KeyModifier::None);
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

        [[nodiscard]] KeyCode mapVirtualKey(WPARAM w_param, LPARAM l_param) noexcept {
            const auto virtual_key = static_cast<UINT>(w_param);
            const auto extended    = (l_param & (static_cast<LPARAM>(1) << 24)) != 0;
            const auto scan_code   = static_cast<UINT>((l_param >> 16) & 0xFF);

            if (virtual_key >= 'A' && virtual_key <= 'Z') {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::A) + (virtual_key - 'A'));
            }
            if (virtual_key >= '0' && virtual_key <= '9') {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::Num0) + (virtual_key - '0'));
            }
            if (virtual_key >= VK_F1 && virtual_key <= VK_F12) {
                return static_cast<KeyCode>(static_cast<uint32_t>(KeyCode::F1) + (virtual_key - VK_F1));
            }

            switch (virtual_key) {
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
                case VK_DELETE:
                    return KeyCode::Delete;
                case VK_LEFT:
                    return KeyCode::Left;
                case VK_RIGHT:
                    return KeyCode::Right;
                case VK_UP:
                    return KeyCode::Up;
                case VK_DOWN:
                    return KeyCode::Down;
                case VK_SHIFT: {
                    const auto mapped = MapVirtualKeyW(scan_code, MAPVK_VSC_TO_VK_EX);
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

        [[nodiscard]] int32_t unpackCoordX(LPARAM l_param) noexcept {
            return static_cast<int32_t>(static_cast<int16_t>(LOWORD(l_param)));
        }

        [[nodiscard]] int32_t unpackCoordY(LPARAM l_param) noexcept {
            return static_cast<int32_t>(static_cast<int16_t>(HIWORD(l_param)));
        }
    }

    Window::Window(uint32_t id_value, void* instance_handle, std::string title_value, WindowExtent extent_value, bool is_visible, Context* context_ptr, std::vector<Event>* sink) noexcept
        : window_id{id_value},
          native_instance{instance_handle},
          window_title{std::move(title_value)},
          client_extent{extent_value},
          visible{is_visible},
          owner_context{context_ptr},
          event_sink{sink} {}

    Window::~Window() noexcept {
        if (native_handle != nullptr) {
            auto hwnd = static_cast<HWND>(native_handle);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            DestroyWindow(hwnd);
            native_handle = nullptr;
        }
        if (native_icon != nullptr) {
            DestroyIcon(static_cast<HICON>(native_icon));
            native_icon = nullptr;
        }
        if (owner_context != nullptr) {
            ContextInternal::detachWindow(*owner_context, this);
            owner_context = nullptr;
        }
        event_sink = nullptr;
    }

    uint32_t Window::id() const noexcept {
        return window_id;
    }

    std::string_view Window::title() const noexcept {
        return window_title;
    }

    aru::base::Result<void> Window::setTitle(std::string_view new_title) {
        if (native_handle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Window native handle is not initialized");
        }

        const auto wide_title = win32::utf8ToWide(new_title);
        if (!wide_title.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window title is not valid UTF-8");
        }

        if (SetWindowTextW(static_cast<HWND>(native_handle), wide_title->c_str()) == 0) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to update window title", static_cast<int64_t>(error_code));
        }

        window_title.assign(new_title);
        return {};
    }

    aru::base::Result<void> Window::setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8_pixels) {
        if (native_handle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Window native handle is not initialized");
        }
        if (width == 0u || height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window icon dimensions must be non-zero");
        }

        const auto total_bytes = static_cast<uint64_t>(rgba8_pixels.size());
        const auto pixel_count = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
        if ((total_bytes % 4ull) != 0ull || pixel_count != (total_bytes / 4ull)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window icon pixel buffer size does not match width * height * 4");
        }

        constexpr auto max_icon_extent = uint32_t{64u};
        auto           dst_width       = width;
        auto           dst_height      = height;
        if (width > max_icon_extent || height > max_icon_extent) {
            if (width >= height) {
                dst_width  = max_icon_extent;
                dst_height = std::clamp(
                    static_cast<uint32_t>((static_cast<uint64_t>(height) * max_icon_extent + (static_cast<uint64_t>(width) / 2ull)) / static_cast<uint64_t>(width)),
                    1u,
                    max_icon_extent);
            }
            else {
                dst_height = max_icon_extent;
                dst_width  = std::clamp(
                    static_cast<uint32_t>((static_cast<uint64_t>(width) * max_icon_extent + (static_cast<uint64_t>(height) / 2ull)) / static_cast<uint64_t>(height)),
                    1u,
                    max_icon_extent);
            }
        }

        auto        downsampled = std::vector<uint8_t>{};
        const auto* src_pixels  = reinterpret_cast<const uint8_t*>(rgba8_pixels.data());
        auto        src_width   = width;
        auto        src_height  = height;

        if (dst_width != width || dst_height != height) {
            downsampled.resize(static_cast<size_t>(dst_width) * static_cast<size_t>(dst_height) * 4u);
            for (auto dy = uint32_t{0u}; dy < dst_height; ++dy) {
                const auto y0 = static_cast<uint32_t>((static_cast<uint64_t>(dy) * static_cast<uint64_t>(height)) / static_cast<uint64_t>(dst_height));
                auto       y1 = static_cast<uint32_t>((static_cast<uint64_t>(dy + 1u) * static_cast<uint64_t>(height)) / static_cast<uint64_t>(dst_height));
                if (y1 <= y0) {
                    y1 = std::min(y0 + 1u, height);
                }

                for (auto dx = uint32_t{0u}; dx < dst_width; ++dx) {
                    const auto x0 = static_cast<uint32_t>((static_cast<uint64_t>(dx) * static_cast<uint64_t>(width)) / static_cast<uint64_t>(dst_width));
                    auto       x1 = static_cast<uint32_t>((static_cast<uint64_t>(dx + 1u) * static_cast<uint64_t>(width)) / static_cast<uint64_t>(dst_width));
                    if (x1 <= x0) {
                        x1 = std::min(x0 + 1u, width);
                    }

                    auto sum_r = uint64_t{0ull};
                    auto sum_g = uint64_t{0ull};
                    auto sum_b = uint64_t{0ull};
                    auto sum_a = uint64_t{0ull};
                    auto count = uint64_t{0ull};

                    for (auto sy = y0; sy < y1; ++sy) {
                        for (auto sx = x0; sx < x1; ++sx) {
                            const auto src_offset = (static_cast<size_t>(sy) * static_cast<size_t>(width) + static_cast<size_t>(sx)) * 4u;
                            const auto alpha      = static_cast<uint64_t>(src_pixels[src_offset + 3u]);
                            sum_r += static_cast<uint64_t>(src_pixels[src_offset + 0u]) * alpha;
                            sum_g += static_cast<uint64_t>(src_pixels[src_offset + 1u]) * alpha;
                            sum_b += static_cast<uint64_t>(src_pixels[src_offset + 2u]) * alpha;
                            sum_a += alpha;
                            ++count;
                        }
                    }

                    const auto dst_offset = (static_cast<size_t>(dy) * static_cast<size_t>(dst_width) + static_cast<size_t>(dx)) * 4u;
                    if (sum_a > 0ull) {
                        downsampled[dst_offset + 0u] = static_cast<uint8_t>((sum_r + (sum_a / 2ull)) / sum_a);
                        downsampled[dst_offset + 1u] = static_cast<uint8_t>((sum_g + (sum_a / 2ull)) / sum_a);
                        downsampled[dst_offset + 2u] = static_cast<uint8_t>((sum_b + (sum_a / 2ull)) / sum_a);
                        downsampled[dst_offset + 3u] = static_cast<uint8_t>((sum_a + (count / 2ull)) / count);
                    }
                    else {
                        downsampled[dst_offset + 0u] = 0u;
                        downsampled[dst_offset + 1u] = 0u;
                        downsampled[dst_offset + 2u] = 0u;
                        downsampled[dst_offset + 3u] = 0u;
                    }
                }
            }

            src_pixels = downsampled.data();
            src_width  = dst_width;
            src_height = dst_height;
        }

        auto bi           = BITMAPV5HEADER{};
        bi.bV5Size        = static_cast<DWORD>(sizeof(BITMAPV5HEADER));
        bi.bV5Width       = static_cast<LONG>(dst_width);
        bi.bV5Height      = -static_cast<LONG>(dst_height);
        bi.bV5Planes      = static_cast<WORD>(1u);
        bi.bV5BitCount    = static_cast<WORD>(32u);
        bi.bV5Compression = BI_BITFIELDS;
        bi.bV5RedMask     = 0x00FF0000u;
        bi.bV5GreenMask   = 0x0000FF00u;
        bi.bV5BlueMask    = 0x000000FFu;
        bi.bV5AlphaMask   = 0xFF000000u;

        auto hdc = GetDC(nullptr);
        if (hdc == nullptr) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to acquire screen DC for window icon", static_cast<int64_t>(error_code));
        }

        auto*      bits      = static_cast<void*>(nullptr);
        auto       h_color   = CreateDIBSection(hdc, reinterpret_cast<const BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0u);
        const auto dib_error = (h_color == nullptr) ? GetLastError() : DWORD{0u};
        ReleaseDC(nullptr, hdc);

        if (h_color == nullptr || bits == nullptr) {
            if (h_color != nullptr) {
                DeleteObject(h_color);
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create DIB section for window icon", static_cast<int64_t>(dib_error));
        }

        auto*      dst_pixels  = static_cast<uint8_t*>(bits);
        const auto pixel_total = static_cast<size_t>(src_width) * static_cast<size_t>(src_height);
        for (auto i = size_t{0u}; i < pixel_total; ++i) {
            const auto offset       = i * 4u;
            dst_pixels[offset + 0u] = src_pixels[offset + 2u];
            dst_pixels[offset + 1u] = src_pixels[offset + 1u];
            dst_pixels[offset + 2u] = src_pixels[offset + 0u];
            dst_pixels[offset + 3u] = src_pixels[offset + 3u];
        }

        const auto mask_stride = ((static_cast<size_t>(dst_width) + 15u) / 16u) * 2u;
        auto       mask_bits   = std::vector<uint8_t>(mask_stride * static_cast<size_t>(dst_height), 0u);
        auto       h_mask      = CreateBitmap(static_cast<int>(dst_width), static_cast<int>(dst_height), 1u, 1u, mask_bits.data());
        if (h_mask == nullptr) {
            const auto error_code = GetLastError();
            DeleteObject(h_color);
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create mask bitmap for window icon", static_cast<int64_t>(error_code));
        }

        auto icon_info     = ICONINFO{};
        icon_info.fIcon    = TRUE;
        icon_info.xHotspot = 0u;
        icon_info.yHotspot = 0u;
        icon_info.hbmMask  = h_mask;
        icon_info.hbmColor = h_color;

        auto       h_icon     = CreateIconIndirect(&icon_info);
        const auto icon_error = (h_icon == nullptr) ? GetLastError() : DWORD{0u};

        DeleteObject(h_mask);
        DeleteObject(h_color);

        if (h_icon == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create window icon", static_cast<int64_t>(icon_error));
        }

        auto hwnd = static_cast<HWND>(native_handle);
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(h_icon));
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(h_icon));

        if (native_icon != nullptr) {
            DestroyIcon(static_cast<HICON>(native_icon));
        }
        native_icon = static_cast<void*>(h_icon);
        return {};
    }

    WindowExtent Window::extent() const noexcept {
        return client_extent;
    }

    bool Window::shouldClose() const noexcept {
        return close_requested;
    }

    void Window::requestClose() noexcept {
        close_requested = true;
    }

    bool Window::isMinimized() const noexcept {
        return minimized;
    }

    bool Window::isFocused() const noexcept {
        return focused;
    }

    bool Window::isVisible() const noexcept {
        return visible;
    }

    void Window::show() noexcept {
        if (native_handle != nullptr) {
            ShowWindow(static_cast<HWND>(native_handle), SW_SHOW);
            visible = true;
        }
    }

    void Window::hide() noexcept {
        if (native_handle != nullptr) {
            ShowWindow(static_cast<HWND>(native_handle), SW_HIDE);
            visible = false;
        }
    }

    const InputState& Window::input() const noexcept {
        return input_state;
    }

    NativeSurfaceHandle Window::nativeSurfaceHandle() const noexcept {
        return NativeSurfaceHandle{
            .platform            = aru::base::currentPlatform(),
            .display_or_instance = native_instance,
            .window_or_surface   = native_handle
        };
    }
}

extern "C" LRESULT CALLBACK aruWin32WindowProc(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param) {
    using aru::windowing::Event;
    using aru::windowing::EventType;
    using aru::windowing::KeyCode;
    using aru::windowing::MouseButton;
    using aru::windowing::Window;
    using aru::windowing::WindowInternal;

    if (msg == WM_NCCREATE) {
        const auto* create_struct = reinterpret_cast<const CREATESTRUCTW*>(l_param);
        auto*       window        = static_cast<Window*>(create_struct->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        if (window != nullptr) {
            WindowInternal::setNativeHandle(*window, static_cast<void*>(hwnd));
        }
        return DefWindowProcW(hwnd, msg, w_param, l_param);
    }

    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (window == nullptr) {
        return DefWindowProcW(hwnd, msg, w_param, l_param);
    }

    switch (msg) {
        case WM_NCDESTROY: {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            WindowInternal::setNativeHandle(*window, nullptr);
            return DefWindowProcW(hwnd, msg, w_param, l_param);
        }
        case WM_CLOSE: {
            WindowInternal::handleClose(*window);
            return 0;
        }
        case WM_SIZE: {
            const auto width        = static_cast<uint32_t>(LOWORD(l_param));
            const auto height       = static_cast<uint32_t>(HIWORD(l_param));
            const auto is_minimized = (w_param == SIZE_MINIMIZED) || (width == 0u) || (height == 0u);
            WindowInternal::handleSize(*window, width, height, is_minimized);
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
            const auto key = aru::windowing::mapVirtualKey(w_param, l_param);
            if (key != KeyCode::Unknown) {
                const auto repeated = (l_param & (static_cast<LPARAM>(1) << 30)) != 0;
                WindowInternal::pushEvent(*window, Event{
                    .type      = EventType::KeyDown,
                    .key       = key,
                    .modifiers = aru::windowing::queryModifiers(),
                    .repeated  = repeated
                });
            }
            return (msg == WM_SYSKEYDOWN) ? DefWindowProcW(hwnd, msg, w_param, l_param) : 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            const auto key = aru::windowing::mapVirtualKey(w_param, l_param);
            if (key != KeyCode::Unknown) {
                WindowInternal::pushEvent(*window, Event{
                    .type      = EventType::KeyUp,
                    .key       = key,
                    .modifiers = aru::windowing::queryModifiers()
                });
            }
            return (msg == WM_SYSKEYUP) ? DefWindowProcW(hwnd, msg, w_param, l_param) : 0;
        }
        case WM_CHAR: {
            const auto unit = static_cast<uint16_t>(w_param);
            WindowInternal::handleChar(*window, unit, aru::windowing::queryModifiers());
            return 0;
        }
        case WM_MOUSEMOVE: {
            WindowInternal::pushEvent(*window, Event{
                .type      = EventType::MouseMoved,
                .modifiers = aru::windowing::queryModifiers(),
                .mouse_x   = aru::windowing::unpackCoordX(l_param),
                .mouse_y   = aru::windowing::unpackCoordY(l_param)
            });
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type         = (msg == WM_LBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouse_button = MouseButton::Left,
                .mouse_x      = aru::windowing::unpackCoordX(l_param),
                .mouse_y      = aru::windowing::unpackCoordY(l_param)
            });
            return 0;
        }
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type         = (msg == WM_RBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouse_button = MouseButton::Right,
                .mouse_x      = aru::windowing::unpackCoordX(l_param),
                .mouse_y      = aru::windowing::unpackCoordY(l_param)
            });
            return 0;
        }
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP: {
            WindowInternal::pushEvent(*window, Event{
                .type         = (msg == WM_MBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouse_button = MouseButton::Middle,
                .mouse_x      = aru::windowing::unpackCoordX(l_param),
                .mouse_y      = aru::windowing::unpackCoordY(l_param)
            });
            return 0;
        }
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP: {
            const auto x_button = GET_XBUTTON_WPARAM(w_param);
            const auto button   = (x_button == XBUTTON2) ? MouseButton::Extra2 : MouseButton::Extra1;
            WindowInternal::pushEvent(*window, Event{
                .type         = (msg == WM_XBUTTONDOWN) ? EventType::MouseButtonDown : EventType::MouseButtonUp,
                .modifiers    = aru::windowing::queryModifiers(),
                .mouse_button = button,
                .mouse_x      = aru::windowing::unpackCoordX(l_param),
                .mouse_y      = aru::windowing::unpackCoordY(l_param)
            });
            return TRUE;
        }
        case WM_MOUSEWHEEL: {
            auto cursor_pos = POINT{
                .x = static_cast<LONG>(aru::windowing::unpackCoordX(l_param)),
                .y = static_cast<LONG>(aru::windowing::unpackCoordY(l_param))
            };
            ScreenToClient(hwnd, &cursor_pos);
            const auto scroll_y = static_cast<float>(GET_WHEEL_DELTA_WPARAM(w_param)) / 120.0f;
            WindowInternal::pushEvent(*window, Event{
                .type           = EventType::MouseScrolled,
                .modifiers      = aru::windowing::queryModifiers(),
                .mouse_x        = static_cast<int32_t>(cursor_pos.x),
                .mouse_y        = static_cast<int32_t>(cursor_pos.y),
                .scroll_delta_y = scroll_y
            });
            return 0;
        }
        case WM_MOUSEHWHEEL: {
            auto cursor_pos = POINT{
                .x = static_cast<LONG>(aru::windowing::unpackCoordX(l_param)),
                .y = static_cast<LONG>(aru::windowing::unpackCoordY(l_param))
            };
            ScreenToClient(hwnd, &cursor_pos);
            const auto scroll_x = static_cast<float>(GET_WHEEL_DELTA_WPARAM(w_param)) / 120.0f;
            WindowInternal::pushEvent(*window, Event{
                .type           = EventType::MouseScrolled,
                .modifiers      = aru::windowing::queryModifiers(),
                .mouse_x        = static_cast<int32_t>(cursor_pos.x),
                .mouse_y        = static_cast<int32_t>(cursor_pos.y),
                .scroll_delta_x = scroll_x
            });
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, w_param, l_param);
    }
}
