module;

#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

module winaru;

import :window;

static std::size_t activeWindowCount = 0;

static std::expected<void, winaru::Error> acquireVideoSubsystem()
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return std::unexpected(winaru::Error{
            .code = winaru::Error::Code::eWindowCreationFailed,
            .message = std::format("SDL video init failed: {}", SDL_GetError()),
        });
    }

    ++activeWindowCount;
    return {};
}

static void releaseVideoSubsystem() noexcept
{
    if (activeWindowCount == 0) {
        return;
    }

    --activeWindowCount;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);

    if (activeWindowCount == 0) {
        SDL_Quit();
    }
}

namespace winaru
{
    Window::Window() = default;

    Window::~Window()
    {
        if (_window != nullptr) {
            SDL_DestroyWindow(_window);
            _window = nullptr;
            releaseVideoSubsystem();
        }
        _opened = false;
    }

    Window::Window(Window&& other) noexcept
    {
        _window = other._window;
        _title  = std::move(other._title);
        _width  = other._width;
        _height = other._height;
        _opened = other._opened;

        other._window = nullptr;
        other._width  = 0;
        other._height = 0;
        other._opened = false;
    }

    Window& Window::operator=(Window&& other) noexcept
    {
        if (this != &other) {
            if (_window != nullptr) {
                SDL_DestroyWindow(_window);
                _window = nullptr;
                releaseVideoSubsystem();
            }

            _window = other._window;
            _title  = std::move(other._title);
            _width  = other._width;
            _height = other._height;
            _opened = other._opened;

            other._window = nullptr;
            other._width  = 0;
            other._height = 0;
            other._opened = false;
        }
        return *this;
    }

    // NOLINTNEXTLINE(readability-convert-member-functions-to-static)
    Window::Result Window::create(std::string title, const std::uint32_t width, const std::uint32_t height)
    {
        const auto validate = [&]() -> std::expected<void, Error> {
            if (title.empty()) {
                return std::unexpected(Error{
                    .code = Error::Code::eWindowCreationFailed,
                    .message = "Window title must not be empty.",
                });
            }
            if (width == 0 || height == 0) {
                return std::unexpected(Error{
                    .code = Error::Code::eWindowCreationFailed,
                    .message = "Window dimensions must be greater than zero.",
                });
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        if (auto initResult = acquireVideoSubsystem(); !initResult) {
            return std::unexpected(std::move(initResult.error()));
        }

        SDL_Window* sdlWindow = SDL_CreateWindow(
            title.c_str(),
            static_cast<int>(width),
            static_cast<int>(height),
            SDL_WINDOW_RESIZABLE
        );

        if (sdlWindow == nullptr) {
            const std::string sdlErr = SDL_GetError();
            releaseVideoSubsystem();
            return std::unexpected(Error{
                .code = Error::Code::eWindowCreationFailed,
                .message = std::format("SDL_CreateWindow failed: {}", sdlErr),
            });
        }

        auto window = Window();
        window._window = sdlWindow;
        window._title  = std::move(title);
        window._width  = width;
        window._height = height;
        window._opened = true;

        return std::make_unique<Window>(std::move(window));
    }

    void Window::pollEvent() noexcept
    {
        if (!_opened || _window == nullptr) {
            return;
        }

        const SDL_WindowID windowId = SDL_GetWindowID(_window);
        const auto handleEvent = [this, windowId](const SDL_Event& event) noexcept {
            switch (event.type) {
            case SDL_EVENT_QUIT:
                _opened = false;
                break;
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                if (event.window.windowID == windowId) {
                    _opened = false;
                }
                break;
            case SDL_EVENT_WINDOW_RESIZED:
                if (event.window.windowID == windowId) {
                    _width  = static_cast<std::uint32_t>(event.window.data1);
                    _height = static_cast<std::uint32_t>(event.window.data2);
                }
                break;
            default:
                break;
            }
        };

        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            handleEvent(event);
        }
    }

    bool Window::isOpen() const noexcept
    {
        return _opened;
    }

    std::uint32_t Window::width() const noexcept
    {
        return _width;
    }

    std::uint32_t Window::height() const noexcept
    {
        return _height;
    }

    const std::string& Window::title() const noexcept
    {
        return _title;
    }

    void* Window::nativeHandle() const noexcept
    {
        if (_window == nullptr) {
            return nullptr;
        }
        const SDL_PropertiesID props = SDL_GetWindowProperties(_window);
        if (props == 0) {
            return nullptr;
        }
        return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    }

    void* Window::nativeInstance() const noexcept
    {
        if (_window == nullptr) {
            return nullptr;
        }
        const SDL_PropertiesID props = SDL_GetWindowProperties(_window);
        if (props == 0) {
            return nullptr;
        }
        return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
    }
}
