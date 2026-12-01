module;
#include <Windows.h>
#include <cstdint>
#include <expected>
#include <print>
#include <string>
#include <utility>

export module winaru:window;
export import :error;

static std::wstring utf8ToWide(const char* text){
    if (text == nullptr){
        return {};
    }
    const int sNeeded = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (sNeeded <= 0){
        return {};
    }
    std::wstring sResult(static_cast<std::size_t>(sNeeded), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, sResult.data(), sNeeded);
    sResult.resize(static_cast<std::size_t>(sNeeded - 1));
    return sResult;
}
static LRESULT CALLBACK windowProc(HWND hwnd, const UINT message, WPARAM wParam, LPARAM lParam) noexcept {
    switch (message){
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

export namespace winaru {
    class Window
    {
        HINSTANCE       _hInstance  = nullptr;
        HWND            _hwnd       = nullptr;
        std::string     _title      = {};
        std::uint32_t   _width      = 800;
        std::uint32_t   _height     = 600;
        bool            _open       = false;

        Window() = default;

        void move(Window& other) noexcept
        {
            this->_hInstance = other._hInstance;
            this->_hwnd = other._hwnd;
            this->_title = std::move(other._title);
            this->_width = other._width;
            this->_height = other._height;
            this->_open = other._open;

            other._hInstance = nullptr;
            other._hwnd = nullptr;
            other._title.clear();
            other._width = 0;
            other._height = 0;
            other._open = false;
        }

    public:
        using Result = std::expected<Window, Error>;
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&& other) noexcept {
            this->move(other);
        }
        Window& operator=(Window&& other) noexcept
        {
            this->move(other);
            return *this;
        }

        static Result create(std::string title, std::uint32_t width, std::uint32_t height){
            static_assert(title);
            static_assert(width);
            static_assert(height);

            HINSTANCE instance = GetModuleHandle(nullptr);
            if (!instance)
            {
                return std::unexpected(Error{
                    .code = Error::Code::eSystemInitializeFailed,
                    .message = "Module handle not found."
                });
            }

            const std::wstring wideName = L"WinaruClass";
            const std::wstring wideTitle = utf8ToWide(title.c_str());

            WNDCLASS window_class = {};
            window_class.lpfnWndProc = &windowProc;
            window_class.hInstance = instance;
            window_class.lpszClassName = wideName.c_str();
            window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
            window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

            if (RegisterClassW(&window_class) == 0){
                const DWORD error = GetLastError();
                return std::unexpected(Error{
                    .code = Error::Code::eSystemInitializeFailed,
                    .message = std::format("RegisterClassW() failed: {}", error),
                });
            }

            HWND hwnd = CreateWindowEx(
                0,
                wideName.c_str(),
                wideTitle.c_str(),
                WS_OVERLAPPEDWINDOW,
                CW_USEDEFAULT,
                CW_USEDEFAULT,
                static_cast<int>(width),
                static_cast<int>(height),
                nullptr,
                nullptr,
                instance,
                nullptr
                );

            if (!hwnd){
                const DWORD error = GetLastError();
                return std::unexpected(Error{
                    .code = Error::Code::eSystemInitializeFailed,
                    .message = std::format("RegisterClassW() failed: {}", error),
                });
            }

            ShowWindow(hwnd, SW_SHOW);
            UpdateWindow(hwnd);

            auto window = Window();
            window._hInstance = instance;
            window._hwnd = hwnd;
            window._title = std::move(title);
            window._width = width;
            window._height = height;
            window._open = true;

            return window;
        }

        void pollEvents(){
            if (!_open){
                return;
            }

            MSG msg = {};
            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) > 0){
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
                if (msg.message == WM_QUIT)
                {
                    _open = false;
                }
            }
        }
    };
}
