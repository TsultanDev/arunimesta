module;
#include <string_view>
#include <cstdint>
#include <expected>
#include <string>
#include <Windows.h>
#include <memory>
export module winaru:window;
import :error;


export namespace winaru {
	template <typename T> using Handle = std::unique_ptr<T>;

	std::expected<Handle<class Window>, Error> createWindow(std::string_view title, uint32_t width, uint32_t height);
	class Window {
		HINSTANCE	hInstance_	{};
		HWND		hwnd_		{};
		std::string title_		{};
		uint32_t	width_		{};
		uint32_t	height_		{};
		bool		isOpen_		{};

		Window(HINSTANCE hInstance, HWND hwnd, std::string_view title, uint32_t width, uint32_t height, bool isOpen);

		friend std::expected<Handle<Window>, Error> createWindow(std::string_view, uint32_t, uint32_t);

	public:
		~Window() noexcept;

		Window(const Window&)				= delete;
		Window& operator=(const Window&)	= delete;

		Window(Window&&)			noexcept = delete;
		Window& operator=(Window&&) noexcept = delete;

		[[nodiscard]] bool isOpen() const noexcept;
		void pollEvents();
		[[nodiscard]] std::pair<void*, void*> getPointer() const;
	};
}