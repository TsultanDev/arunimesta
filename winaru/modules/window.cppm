module;
#include <string_view>
#include <cstdint>
#include <expected>
#include <string>
#include <Windows.h>
#include <memory>
export module winaru:window;
import :error;

namespace renaru {
	class Instance;
}


export namespace winaru {
	template <typename T> using Handle = T*;

	namespace handle {
		class Window {
			HINSTANCE	hInstance_	{};
			HWND		hwnd_		{};
			std::string title_		{};
			uint32_t	width_		{};
			uint32_t	height_		{};
			bool		isOpen_		{};

			friend std::expected<Handle<Window>, Error> createWindow(std::string_view title, uint32_t width, uint32_t height);
			friend void destroyWindow(Handle<Window>) noexcept;
			friend bool windowIsOpen(Handle<Window>) noexcept;
			friend void windowPollEvents(Handle<Window>) noexcept;
		};

		std::expected<Handle<Window>, Error> createWindow(std::string_view title, uint32_t width, uint32_t height);
		void destroyWindow(Handle<Window>) noexcept;
		[[nodiscard]] bool windowIsOpen(Handle<Window>) noexcept;
		void windowPollEvents(Handle<Window>) noexcept;
	}

	std::expected<class Window, Error> createWindow(std::string_view title, uint32_t width, uint32_t height);
	class Window {
		Handle<handle::Window> handle_ {nullptr};

		Window(Handle<handle::Window> handle);

		friend std::expected<Window, Error> createWindow(std::string_view, uint32_t, uint32_t);
		friend renaru::Instance;

	public:
		~Window() noexcept;

		Window(const Window&)				= delete;
		Window& operator=(const Window&)	= delete;

		Window(Window&&)			noexcept;
		Window& operator=(Window&&) noexcept;

		[[nodiscard]] bool isOpen() const noexcept;
		void pollEvents() const;

	};
}