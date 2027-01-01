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
#include <vector>

module aru.core;

import :base.Handle;
import :base.Error;
import :windowing.Event;
import :windowing.Window;
import :windowing.Context;

namespace aru::windowing {
    namespace {
        auto g_window_class_counter    = std::atomic<uint64_t>{1u};
        auto g_dpi_awareness_attempted = std::atomic<bool>{false};

        void enablePerMonitorDpiAwarenessOnce() noexcept {
            if (g_dpi_awareness_attempted.exchange(true, std::memory_order_acq_rel)) {
                return;
            }

            auto user32_module = GetModuleHandleW(L"user32.dll");
            if (user32_module == nullptr) {
                return;
            }

            const auto raw_proc = GetProcAddress(user32_module, "SetProcessDpiAwarenessContext");
            if (raw_proc == nullptr) {
                return;
            }

            using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(void*);
            const auto set_dpi_awareness          = std::bit_cast<SetProcessDpiAwarenessContextFn>(raw_proc);
            auto*      per_monitor_aware_v2       = reinterpret_cast<void*>(static_cast<intptr_t>(-4));
            static_cast<void>(set_dpi_awareness(per_monitor_aware_v2));
        }
    }

    void ContextInternal::detachWindow(Context& context, Window* window) noexcept {
        std::erase(context.windows, window);
    }

    Context::Context(void* instance_handle, std::string class_name) noexcept
        : native_instance{instance_handle},
          window_class_name{std::move(class_name)} {}

    Context::~Context() noexcept {
        // Defensively detach and destroy native handles if any WindowHandle outlives Context.
        for (auto* win : windows) {
            if (win == nullptr) {
                continue;
            }
            if (win->native_handle != nullptr) {
                auto hwnd = static_cast<HWND>(win->native_handle);
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                DestroyWindow(hwnd);
                win->native_handle = nullptr;
            }
            win->owner_context = nullptr;
            win->event_sink    = nullptr;
        }
        windows.clear();

        if (native_instance != nullptr && !window_class_name.empty()) {
            const auto wide_class_name = win32::utf8ToWide(window_class_name);
            if (wide_class_name.has_value()) {
                UnregisterClassW(wide_class_name->c_str(), static_cast<HINSTANCE>(native_instance));
            }
        }

        native_instance = nullptr;
        window_class_name.clear();
    }

    aru::base::Result<ContextHandle> createContext() {
        auto instance = GetModuleHandleW(nullptr);
        if (instance == nullptr) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to retrieve Win32 module instance handle", static_cast<int64_t>(error_code));
        }

        const auto class_id        = g_window_class_counter.fetch_add(1u, std::memory_order_relaxed);
        auto       class_name      = std::string{"ArunimestaWindowClass_" + std::to_string(class_id)};
        const auto wide_class_name = win32::utf8ToWide(class_name);
        if (!wide_class_name.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to encode Win32 window class name");
        }

        auto window_class          = WNDCLASSEXW{};
        window_class.cbSize        = sizeof(WNDCLASSEXW);
        window_class.style         = CS_HREDRAW | CS_VREDRAW;
        window_class.lpfnWndProc   = aruWin32WindowProc;
        window_class.hInstance     = instance;
        window_class.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
        window_class.hbrBackground = nullptr;
        window_class.lpszClassName = wide_class_name->c_str();

        if (RegisterClassExW(&window_class) == 0) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to register Win32 window class", static_cast<int64_t>(error_code));
        }

        return aru::base::adoptHandle(new Context(static_cast<void*>(instance), std::move(class_name)));
    }

    aru::base::Result<WindowHandle> Context::createWindow(const WindowDesc& desc) {
        if (desc.extent.width == 0u || desc.extent.height == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window extent width and height must be greater than zero");
        }

        constexpr auto max_dimension = static_cast<uint32_t>(std::numeric_limits<int>::max());
        if (desc.extent.width > max_dimension || desc.extent.height > max_dimension) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window extent exceeds platform integer range");
        }

        const auto wide_title = win32::utf8ToWide(desc.title);
        if (!wide_title.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Window title is not valid UTF-8");
        }

        const auto wide_class_name = win32::utf8ToWide(window_class_name);
        if (!wide_class_name.has_value() || native_instance == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Windowing context is not initialized");
        }

        if (desc.flags.has(WindowFlag::HighDpi)) {
            enablePerMonitorDpiAwarenessOnce();
        }

        auto style = DWORD{WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX};
        if (desc.flags.has(WindowFlag::Resizable)) {
            style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
        }
        const auto ex_style = DWORD{WS_EX_APPWINDOW};

        auto outer_rect = RECT{
            .left   = 0,
            .top    = 0,
            .right  = static_cast<LONG>(desc.extent.width),
            .bottom = static_cast<LONG>(desc.extent.height)
        };
        if (AdjustWindowRectEx(&outer_rect, style, FALSE, ex_style) == 0) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to adjust Win32 window rectangle", static_cast<int64_t>(error_code));
        }

        const auto outer_width  = static_cast<int>(outer_rect.right - outer_rect.left);
        const auto outer_height = static_cast<int>(outer_rect.bottom - outer_rect.top);
        auto       pos_x        = int{CW_USEDEFAULT};
        auto       pos_y        = int{CW_USEDEFAULT};

        if (desc.flags.has(WindowFlag::Centered)) {
            const auto screen_width  = GetSystemMetrics(SM_CXSCREEN);
            const auto screen_height = GetSystemMetrics(SM_CYSCREEN);
            pos_x                    = (screen_width > outer_width) ? ((screen_width - outer_width) / 2) : 0;
            pos_y                    = (screen_height > outer_height) ? ((screen_height - outer_height) / 2) : 0;
        }

        const auto id_value = next_window_id;
        auto       window   = aru::base::adoptHandle(new Window(
            id_value,
            native_instance,
            desc.title,
            desc.extent,
            false,
            nullptr,
            nullptr
        ));

        auto hwnd = CreateWindowExW(
            ex_style,
            wide_class_name->c_str(),
            wide_title->c_str(),
            style,
            pos_x,
            pos_y,
            outer_width,
            outer_height,
            nullptr,
            nullptr,
            static_cast<HINSTANCE>(native_instance),
            window.get()
        );
        if (hwnd == nullptr) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::PlatformFailure, "Failed to create Win32 window", static_cast<int64_t>(error_code));
        }

        window->native_handle = static_cast<void*>(hwnd);

        auto client_rect = RECT{};
        if (GetClientRect(hwnd, &client_rect) != 0) {
            const auto client_width  = std::max<LONG>(0, client_rect.right - client_rect.left);
            const auto client_height = std::max<LONG>(0, client_rect.bottom - client_rect.top);
            window->client_extent    = WindowExtent{
                .width  = static_cast<uint32_t>(client_width),
                .height = static_cast<uint32_t>(client_height)
            };
        }

        if (desc.flags.has(WindowFlag::Visible)) {
            ShowWindow(hwnd, SW_SHOW);
            UpdateWindow(hwnd);
            window->visible = true;
            window->focused = (GetFocus() == hwnd);
        }

        window->owner_context = this;
        window->event_sink    = &frame_events;
        ++next_window_id;
        windows.push_back(window.get());

        return window;
    }

    void Context::pollEvents() noexcept {
        for (auto* win : windows) {
            win->input_state.beginFrame();
        }

        frame_events.clear();

        auto msg = MSG{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        for (const auto& event : frame_events) {
            for (auto* win : windows) {
                if (win->window_id == event.window_id) {
                    win->input_state.applyEvent(event);
                    break;
                }
            }
        }
    }

    void Context::waitEvents(uint32_t timeout_ms) noexcept {
        static_assert(infinite_wait_ms == static_cast<uint32_t>(INFINITE));

        auto msg = MSG{};
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE) == 0) {
            static_cast<void>(MsgWaitForMultipleObjects(0u, nullptr, FALSE, static_cast<DWORD>(timeout_ms), QS_ALLINPUT));
        }

        pollEvents();
    }

    std::span<const Event> Context::events() const noexcept {
        return frame_events;
    }

    size_t Context::windowCount() const noexcept {
        return windows.size();
    }
}
