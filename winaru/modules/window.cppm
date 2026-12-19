module;
#include <string_view>
#include <cstdint>
#include <expected>
#include <string>
#include <Windows.h>
export module winaru:window;
import :error;

export namespace winaru {
	using ResultWindow = std::expected<class Window, Error>;

	class Window {
		HINSTANCE	hInstance_	{};
		HWND		hwnd_		{};
		std::string title_		{};
		uint32_t	width_		{};
		uint32_t	height_		{};
		bool		isOpen_		{};
	
		Window(HINSTANCE, HWND, std::string, uint32_t, uint32_t, bool);

		friend ResultWindow createWindow(std::string_view title, uint32_t width, uint32_t height);

	public:
		~Window() noexcept;

		Window(const Window&)				= delete;
		Window& operator=(const Window&)	= delete;

		Window(Window&&)				noexcept;
		Window& operator=(Window&&)		noexcept;

		[[nodiscard]] bool isOpen() const noexcept;
		void pollEvents();

	};
	
	ResultWindow createWindow(std::string_view title, uint32_t width, uint32_t height);
}