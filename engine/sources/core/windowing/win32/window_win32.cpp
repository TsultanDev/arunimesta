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
        if (nativeIcon != nullptr) {
            DestroyIcon(static_cast<HICON>(nativeIcon));
            nativeIcon = nullptr;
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

    aru::base::Result<void> handle::Window::setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8Pixels) {
        if (baseWindow.nativeHandle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Window native handle is not initialized");
        }
        if (width == 0u || height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window icon dimensions must be non-zero");
        }

        const uint64_t totalBytes = static_cast<uint64_t>(rgba8Pixels.size());
        const uint64_t pixelCount = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
        if ((totalBytes % 4ull) != 0ull || pixelCount != (totalBytes / 4ull)) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window icon pixel buffer size does not match width * height * 4");
        }

        constexpr uint32_t maxIconExtent = 64u;
        uint32_t           dstWidth      = width;
        uint32_t           dstHeight     = height;
        if (width > maxIconExtent || height > maxIconExtent) {
            if (width >= height) {
                dstWidth  = maxIconExtent;
                dstHeight = std::clamp(
                    static_cast<uint32_t>((static_cast<uint64_t>(height) * maxIconExtent + (static_cast<uint64_t>(width) / 2ull)) / static_cast<uint64_t>(width)),
                    1u,
                    maxIconExtent);
            }
            else {
                dstHeight = maxIconExtent;
                dstWidth  = std::clamp(
                    static_cast<uint32_t>((static_cast<uint64_t>(width) * maxIconExtent + (static_cast<uint64_t>(height) / 2ull)) / static_cast<uint64_t>(height)),
                    1u,
                    maxIconExtent);
            }
        }

        std::vector<uint8_t> downsampled{};
        const uint8_t*       srcPixels = reinterpret_cast<const uint8_t*>(rgba8Pixels.data());
        uint32_t             srcWidth  = width;
        uint32_t             srcHeight = height;

        if (dstWidth != width || dstHeight != height) {
            downsampled.resize(static_cast<size_t>(dstWidth) * static_cast<size_t>(dstHeight) * 4u);
            for (uint32_t dy = 0u; dy < dstHeight; ++dy) {
                const uint32_t y0 = static_cast<uint32_t>((static_cast<uint64_t>(dy) * static_cast<uint64_t>(height)) / static_cast<uint64_t>(dstHeight));
                uint32_t       y1 = static_cast<uint32_t>((static_cast<uint64_t>(dy + 1u) * static_cast<uint64_t>(height)) / static_cast<uint64_t>(dstHeight));
                if (y1 <= y0) {
                    y1 = std::min(y0 + 1u, height);
                }

                for (uint32_t dx = 0u; dx < dstWidth; ++dx) {
                    const uint32_t x0 = static_cast<uint32_t>((static_cast<uint64_t>(dx) * static_cast<uint64_t>(width)) / static_cast<uint64_t>(dstWidth));
                    uint32_t       x1 = static_cast<uint32_t>((static_cast<uint64_t>(dx + 1u) * static_cast<uint64_t>(width)) / static_cast<uint64_t>(dstWidth));
                    if (x1 <= x0) {
                        x1 = std::min(x0 + 1u, width);
                    }

                    uint64_t sumR  = 0ull;
                    uint64_t sumG  = 0ull;
                    uint64_t sumB  = 0ull;
                    uint64_t sumA  = 0ull;
                    uint64_t count = 0ull;

                    for (uint32_t sy = y0; sy < y1; ++sy) {
                        for (uint32_t sx = x0; sx < x1; ++sx) {
                            const size_t   srcOffset = (static_cast<size_t>(sy) * static_cast<size_t>(width) + static_cast<size_t>(sx)) * 4u;
                            const uint64_t alpha     = static_cast<uint64_t>(srcPixels[srcOffset + 3u]);
                            sumR += static_cast<uint64_t>(srcPixels[srcOffset + 0u]) * alpha;
                            sumG += static_cast<uint64_t>(srcPixels[srcOffset + 1u]) * alpha;
                            sumB += static_cast<uint64_t>(srcPixels[srcOffset + 2u]) * alpha;
                            sumA += alpha;
                            ++count;
                        }
                    }

                    const size_t dstOffset = (static_cast<size_t>(dy) * static_cast<size_t>(dstWidth) + static_cast<size_t>(dx)) * 4u;
                    if (sumA > 0ull) {
                        downsampled[dstOffset + 0u] = static_cast<uint8_t>((sumR + (sumA / 2ull)) / sumA);
                        downsampled[dstOffset + 1u] = static_cast<uint8_t>((sumG + (sumA / 2ull)) / sumA);
                        downsampled[dstOffset + 2u] = static_cast<uint8_t>((sumB + (sumA / 2ull)) / sumA);
                        downsampled[dstOffset + 3u] = static_cast<uint8_t>((sumA + (count / 2ull)) / count);
                    }
                    else {
                        downsampled[dstOffset + 0u] = 0u;
                        downsampled[dstOffset + 1u] = 0u;
                        downsampled[dstOffset + 2u] = 0u;
                        downsampled[dstOffset + 3u] = 0u;
                    }
                }
            }

            srcPixels = downsampled.data();
            srcWidth  = dstWidth;
            srcHeight = dstHeight;
        }

        BITMAPV5HEADER bi{};
        bi.bV5Size        = static_cast<DWORD>(sizeof(BITMAPV5HEADER));
        bi.bV5Width       = static_cast<LONG>(dstWidth);
        bi.bV5Height      = -static_cast<LONG>(dstHeight);
        bi.bV5Planes      = static_cast<WORD>(1u);
        bi.bV5BitCount    = static_cast<WORD>(32u);
        bi.bV5Compression = BI_BITFIELDS;
        bi.bV5RedMask     = 0x00FF0000u;
        bi.bV5GreenMask   = 0x0000FF00u;
        bi.bV5BlueMask    = 0x000000FFu;
        bi.bV5AlphaMask   = 0xFF000000u;

        HDC hdc = GetDC(nullptr);
        if (hdc == nullptr) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to acquire screen DC for window icon", static_cast<int64_t>(errorCode));
        }

        void*       bits     = nullptr;
        HBITMAP     hColor   = CreateDIBSection(hdc, reinterpret_cast<const BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0u);
        const DWORD dibError = (hColor == nullptr) ? GetLastError() : 0u;
        ReleaseDC(nullptr, hdc);

        if (hColor == nullptr || bits == nullptr) {
            if (hColor != nullptr) {
                DeleteObject(hColor);
            }
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create DIB section for window icon", static_cast<int64_t>(dibError));
        }

        auto*        dstPixels  = static_cast<uint8_t*>(bits);
        const size_t pixelTotal = static_cast<size_t>(srcWidth) * static_cast<size_t>(srcHeight);
        for (size_t i = 0u; i < pixelTotal; ++i) {
            const size_t offset    = i * 4u;
            dstPixels[offset + 0u] = srcPixels[offset + 2u];
            dstPixels[offset + 1u] = srcPixels[offset + 1u];
            dstPixels[offset + 2u] = srcPixels[offset + 0u];
            dstPixels[offset + 3u] = srcPixels[offset + 3u];
        }

        const size_t         maskStride = ((static_cast<size_t>(dstWidth) + 15u) / 16u) * 2u;
        std::vector<uint8_t> maskBits(maskStride * static_cast<size_t>(dstHeight), 0u);
        HBITMAP              hMask = CreateBitmap(static_cast<int>(dstWidth), static_cast<int>(dstHeight), 1u, 1u, maskBits.data());
        if (hMask == nullptr) {
            const DWORD errorCode = GetLastError();
            DeleteObject(hColor);
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create mask bitmap for window icon", static_cast<int64_t>(errorCode));
        }

        ICONINFO iconInfo{};
        iconInfo.fIcon    = TRUE;
        iconInfo.xHotspot = 0u;
        iconInfo.yHotspot = 0u;
        iconInfo.hbmMask  = hMask;
        iconInfo.hbmColor = hColor;

        HICON       hIcon     = CreateIconIndirect(&iconInfo);
        const DWORD iconError = (hIcon == nullptr) ? GetLastError() : 0u;

        DeleteObject(hMask);
        DeleteObject(hColor);

        if (hIcon == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create window icon", static_cast<int64_t>(iconError));
        }

        HWND hwnd = static_cast<HWND>(baseWindow.nativeHandle);
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIcon));
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIcon));

        if (baseWindow.nativeIcon != nullptr) {
            DestroyIcon(static_cast<HICON>(baseWindow.nativeIcon));
        }
        baseWindow.nativeIcon = static_cast<void*>(hIcon);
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
