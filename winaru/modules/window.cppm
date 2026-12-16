module;
#include <SDL3/SDL.h>
#include <string_view>
#include <cstdint>
#include <expected>
#include <string>
export module winaru.Window;
import winaru.Error;

export namespace renaru {
	class Instance;
	class Surface;
	struct Error;
	using ResultSurface = std::expected<Surface, Error>;
};

export namespace winaru {
	class Window {
		SDL_Window* window_	{};
		std::string title_	{};
		uint32_t	width_	{};
		uint32_t	height_	{};
		bool		isOpen_	{};
	
		Window(SDL_Window* window, std::string_view title, uint32_t width, uint32_t height);

		using ResultWindow = std::expected<Window, Error>;
		friend ResultWindow createWindow(std::string_view title, uint32_t width, uint32_t height);
		friend ResultSurface renaru::Instance::createSurface(winaru::Window* pWindow) const;

	public:
		~Window() noexcept;

		Window(const Window&)				= delete;
		Window& operator=(const Window&)	= delete;

		Window(Window&& other)				noexcept;
		Window& operator=(Window&& other)	noexcept;

		bool isOpen() const noexcept;
		void pollEvents();

	};
	
	ResultWindow createWindow(std::string_view title, uint32_t width, uint32_t height);
}