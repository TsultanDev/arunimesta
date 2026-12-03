module;

#include <cstdint>
#include <expected>
#include <memory>
#include <string>

export module winaru:window;
export import :error;

namespace winaru {
    struct WindowImpl;
    struct WindowImplDeleter
    {
        void operator()(WindowImpl* ptr) const noexcept;
    };
}

export namespace winaru {
    template <typename T>
    using Handle = std::unique_ptr<T>;

    class Window
    {
        std::unique_ptr<WindowImpl, WindowImplDeleter> _impl   = nullptr;
        std::string                                    _title  = "";
        std::uint32_t                                  _width  = 800;
        std::uint32_t                                  _height = 600;
        bool                                           _open   = false;

        Window();

    public:
        using Result = std::expected<Handle<Window>, Error>;

        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&& other) noexcept;
        Window& operator=(Window&& other) noexcept;

        static Result create(std::string title, std::uint32_t width, std::uint32_t height);

        void pollEvents();

        [[nodiscard]] bool isOpen() const noexcept {
            return _open;
        }

        [[nodiscard]] std::uint32_t width() const noexcept {
            return _width;
        }

        [[nodiscard]] std::uint32_t height() const noexcept {
            return _height;
        }

        [[nodiscard]] const std::string& title() const noexcept {
            return _title;
        }
    };
}
