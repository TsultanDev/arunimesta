module;
#include "win32_internal.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>

module aru.core;

import :base.Owner;
import :base.Error;
import :windowing.Event;
import :windowing.Window;
import :windowing.Context;

namespace aru::windowing {
    namespace {
        std::atomic<uint64_t> gWindowClassCounter{1u};
        std::atomic<bool>     gDpiAwarenessAttempted{false};

        void enablePerMonitorDpiAwarenessOnce() noexcept {
            if (gDpiAwarenessAttempted.exchange(true, std::memory_order_acq_rel)) {
                return;
            }

            HMODULE user32Module = GetModuleHandleW(L"user32.dll");
            if (user32Module == nullptr) {
                return;
            }

            const FARPROC rawProc = GetProcAddress(user32Module, "SetProcessDpiAwarenessContext");
            if (rawProc == nullptr) {
                return;
            }

            using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(void*);
            const auto setDpiAwareness            = std::bit_cast<SetProcessDpiAwarenessContextFn>(rawProc);
            void*      perMonitorAwareV2          = reinterpret_cast<void*>(static_cast<intptr_t>(-4));
            static_cast<void>(setDpiAwareness(perMonitorAwareV2));
        }
    }

    Context::Context(void* instanceHandle, std::string className) noexcept
        : nativeInstance{instanceHandle},
          windowClassName{std::move(className)} {}

    Context::~Context() noexcept {
        while (!windows.empty()) {
            windows.pop_back();
        }

        if (nativeInstance != nullptr && !windowClassName.empty()) {
            const std::optional<std::wstring> wideClassName = win32::utf8ToWide(windowClassName);
            if (wideClassName.has_value()) {
                UnregisterClassW(wideClassName->c_str(), static_cast<HINSTANCE>(nativeInstance));
            }
        }

        nativeInstance = nullptr;
        windowClassName.clear();
    }

    aru::base::Result<ContextOwner> createContext() {
        HINSTANCE instance = GetModuleHandleW(nullptr);
        if (instance == nullptr) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to retrieve Win32 module instance handle", static_cast<int64_t>(errorCode));
        }

        const uint64_t                    classId       = gWindowClassCounter.fetch_add(1u, std::memory_order_relaxed);
        std::string                       className     = "ArunimestaWindowClass_" + std::to_string(classId);
        const std::optional<std::wstring> wideClassName = win32::utf8ToWide(className);
        if (!wideClassName.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to encode Win32 window class name");
        }

        WNDCLASSEXW windowClass{};
        windowClass.cbSize        = sizeof(WNDCLASSEXW);
        windowClass.style         = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc   = aruWin32WindowProc;
        windowClass.hInstance     = instance;
        windowClass.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = nullptr;
        windowClass.lpszClassName = wideClassName->c_str();

        if (RegisterClassExW(&windowClass) == 0) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to register Win32 window class", static_cast<int64_t>(errorCode));
        }

        return aru::base::adoptOwner(new Context(static_cast<void*>(instance), std::move(className)));
    }

    handle::Context::Context(aru::windowing::Context& target) noexcept
        : baseContext{target} {}

    aru::base::Result<handle::Window> handle::Context::createWindow(const WindowDesc& desc) {
        if (desc.extent.width == 0u || desc.extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window extent width and height must be greater than zero");
        }

        constexpr uint32_t maxDimension = static_cast<uint32_t>(std::numeric_limits<int>::max());
        if (desc.extent.width > maxDimension || desc.extent.height > maxDimension) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window extent exceeds platform integer range");
        }

        const std::optional<std::wstring> wideTitle = win32::utf8ToWide(desc.title);
        if (!wideTitle.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window title is not valid UTF-8");
        }

        const std::optional<std::wstring> wideClassName = win32::utf8ToWide(baseContext.windowClassName);
        if (!wideClassName.has_value() || baseContext.nativeInstance == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Windowing context is not initialized");
        }

        if (desc.flags.has(WindowFlag::HighDpi)) {
            enablePerMonitorDpiAwarenessOnce();
        }

        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        if (desc.flags.has(WindowFlag::Resizable)) {
            style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
        }
        const DWORD exStyle = WS_EX_APPWINDOW;

        RECT outerRect{
            .left   = 0,
            .top    = 0,
            .right  = static_cast<LONG>(desc.extent.width),
            .bottom = static_cast<LONG>(desc.extent.height)
        };
        if (AdjustWindowRectEx(&outerRect, style, FALSE, exStyle) == 0) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to adjust Win32 window rectangle", static_cast<int64_t>(errorCode));
        }

        const int outerWidth  = static_cast<int>(outerRect.right - outerRect.left);
        const int outerHeight = static_cast<int>(outerRect.bottom - outerRect.top);
        int       posX        = CW_USEDEFAULT;
        int       posY        = CW_USEDEFAULT;

        if (desc.flags.has(WindowFlag::Centered)) {
            const int screenWidth  = GetSystemMetrics(SM_CXSCREEN);
            const int screenHeight = GetSystemMetrics(SM_CYSCREEN);
            posX                   = (screenWidth > outerWidth) ? ((screenWidth - outerWidth) / 2) : 0;
            posY                   = (screenHeight > outerHeight) ? ((screenHeight - outerHeight) / 2) : 0;
        }

        const uint32_t windowId    = baseContext.nextWindowId;
        WindowOwner    windowOwner = aru::base::adoptOwner(new aru::windowing::Window(
            windowId,
            baseContext.nativeInstance,
            desc.title,
            desc.extent,
            false,
            nullptr
        ));

        HWND hwnd = CreateWindowExW(
            exStyle,
            wideClassName->c_str(),
            wideTitle->c_str(),
            style,
            posX,
            posY,
            outerWidth,
            outerHeight,
            nullptr,
            nullptr,
            static_cast<HINSTANCE>(baseContext.nativeInstance),
            windowOwner.get()
        );
        if (hwnd == nullptr) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create Win32 window", static_cast<int64_t>(errorCode));
        }

        windowOwner->nativeHandle = static_cast<void*>(hwnd);

        RECT clientRect{};
        if (GetClientRect(hwnd, &clientRect) != 0) {
            const LONG clientWidth    = std::max<LONG>(0, clientRect.right - clientRect.left);
            const LONG clientHeight   = std::max<LONG>(0, clientRect.bottom - clientRect.top);
            windowOwner->clientExtent = WindowExtent{
                .width  = static_cast<uint32_t>(clientWidth),
                .height = static_cast<uint32_t>(clientHeight)
            };
        }

        if (desc.flags.has(WindowFlag::Visible)) {
            ShowWindow(hwnd, SW_SHOW);
            UpdateWindow(hwnd);
            windowOwner->visible = true;
            windowOwner->focused = (GetFocus() == hwnd);
        }

        windowOwner->eventSink = &baseContext.frameEvents;
        ++baseContext.nextWindowId;
        baseContext.windows.push_back(std::move(windowOwner));

        return handle::Window{*baseContext.windows.back()};
    }

    bool handle::Context::destroyWindow(uint32_t windowId) noexcept {
        for (size_t i = 0u; i < baseContext.windows.size(); ++i) {
            if (baseContext.windows[i]->id == windowId) {
                baseContext.windows.erase(baseContext.windows.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    void handle::Context::pollEvents() noexcept {
        for (WindowOwner& windowOwner : baseContext.windows) {
            windowOwner->input.beginFrame();
        }

        baseContext.frameEvents.clear();

        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        for (const Event& event : baseContext.frameEvents) {
            for (WindowOwner& windowOwner : baseContext.windows) {
                if (windowOwner->id == event.windowId) {
                    windowOwner->input.applyEvent(event);
                    break;
                }
            }
        }
    }

    void handle::Context::waitEvents(uint32_t timeoutMs) noexcept {
        static_assert(infiniteWaitMs == static_cast<uint32_t>(INFINITE));

        MSG msg{};
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE) == 0) {
            static_cast<void>(MsgWaitForMultipleObjects(0u, nullptr, FALSE, static_cast<DWORD>(timeoutMs), QS_ALLINPUT));
        }

        pollEvents();
    }

    std::span<const Event> handle::Context::events() const noexcept {
        return baseContext.frameEvents;
    }

    size_t handle::Context::windowCount() const noexcept {
        return baseContext.windows.size();
    }
}
