module;
#include <print>
#include <SDL3/SDL.h>
#include <string>
#include <string_view>
#include <utility>

module winaru;
import :window;
import :error;

namespace winaru {
	Window::Window(SDL_Window* window, std::string_view title, uint32_t width, uint32_t height) 
		: window_(window), title_(title), width_(width), height_(height), isOpen_(true) 
	{
		#ifndef NDEBUG
		std::println(stdout, "Window created: {} ({}x{})", title_, width_, height_);
		#endif
	}
	Window::~Window() noexcept {
		if (window_) {
			SDL_DestroyWindow(window_);
			#ifndef NDEBUG
			std::println(stdout, "Window destroyed: {} ({}x{})", title_, width_, height_);
			#endif
		}
	}
	Window::Window(Window&& other) noexcept
		: window_(other.window_), title_(std::move(other.title_)), width_(other.width_), height_(other.height_), isOpen_(other.isOpen_) {
		other.window_ = nullptr;
		other.isOpen_ = false;
		#ifndef NDEBUG
		std::println(stdout, "Window moved: {} ({}x{})", title_, width_, height_);
		#endif
	}
	bool Window::isOpen() const noexcept {
		return isOpen_;
	}
	void Window::pollEvents(){
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT) {
				isOpen_ = false;
			}
		}
	}

	Window& Window::operator=(Window&& other) noexcept {
		if (this != &other) {
			if (window_) {
				SDL_DestroyWindow(window_);
			}
			window_ = other.window_;
			title_ = std::move(other.title_);
			width_ = other.width_;
			height_ = other.height_;
			isOpen_ = other.isOpen_;
			other.window_ = nullptr;
			other.isOpen_ = false;
			#ifndef NDEBUG
			std::println(stdout, "Window assigned: {} ({}x{})", title_, width_, height_);
			#endif
		}
		return *this;
	}
	ResultValue createWindow(std::string_view title, uint32_t width, uint32_t height) {
		if (!SDL_Init(SDL_INIT_VIDEO)) {
			return std::unexpected{ Error{ Error::Code::WindowSystemInitializationFailed } };
		}

		const std::string windowTitle{ title };
		SDL_Window* window = SDL_CreateWindow(
			windowTitle.c_str(),
			static_cast<int>(width),
			static_cast<int>(height),
			0
		);
		if (!window) {
			SDL_Quit();
			return std::unexpected{ Error{ Error::Code::WindowCreationFailed } };
		}
		return Window{ window, title, width, height };
	}
}