module;
#include <print>
#include <string>
#include <string_view>
#include <cassert>
#include <Windows.h>
#include <utility>

module winaru;

static constexpr char WINDOW_CLASS[] = "Arunimesta";
static LRESULT CALLBACK WndProc(HWND hWnd, const UINT message, const WPARAM wParam, const LPARAM lParam) {
	switch (message) {
		case WM_DESTROY:
			PostQuitMessage(0);
			break;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return DefWindowProc(hWnd, message, wParam, lParam);
}

namespace winaru {
	namespace handle {
		std::expected<Handle<Window>, Error> createWindow(std::string_view title, const uint32_t width, const uint32_t height) {
			assert(title.empty() == false && "Window title cannot be empty");
			assert(width != 0 && "Window width cannot be zero");
			assert(height != 0 && "Window height cannot be zero");

			auto handle = static_cast<Handle<Window>>(std::malloc(sizeof(Window)));
			if (!handle) {
				return std::unexpected( Error{ .code = Error::Code::MemoryAllocationFailed});
			}

			const auto hInstance = GetModuleHandle(nullptr);
			if (hInstance == nullptr) {
				std::free(handle);
				return std::unexpected( Error{ .code = Error::Code::WindowSystemInitializationFailed});
			}

			WNDCLASSEX window_class{};
			window_class.cbSize = sizeof(WNDCLASSEX);
			window_class.style = CS_HREDRAW | CS_VREDRAW;
			window_class.lpfnWndProc = WndProc;
			window_class.cbClsExtra = 0;
			window_class.cbWndExtra = 0;
			window_class.hInstance = hInstance;
			window_class.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
			window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
			window_class.hbrBackground = nullptr;
			window_class.lpszClassName = WINDOW_CLASS;
			window_class.lpszMenuName = nullptr;

			if (const ATOM atom = RegisterClassEx(&window_class); atom == 0) {
				std::free(handle);
				return std::unexpected( Error{ .code = Error::Code::WindowSystemInitializationFailed});
			}

			HWND hwnd = CreateWindowEx(
				0,
				WINDOW_CLASS,
				title.data(),
				WS_OVERLAPPEDWINDOW,
				CW_USEDEFAULT,
				CW_USEDEFAULT,
				static_cast<int>(width),
				static_cast<int>(height),
				nullptr,
				nullptr,
				hInstance,
				nullptr
			);
			if (hwnd == nullptr) {
				std::free(handle);
				return std::unexpected( Error{ .code = Error::Code::WindowCreationFailed});
			}
			ShowWindow(hwnd, SW_SHOW);
			UpdateWindow(hwnd);

			handle->hInstance_ = hInstance;
			handle->hwnd_ = hwnd;
			handle->width_ = width;
			handle->height_ = height;
			handle->isOpen_ = true;

#ifndef NDEBUG
			std::println(stdout, "Window created: {} ({}x{})", handle->title_, handle->width_, handle->height_);
#endif

			return handle;
		}
		void destroyWindow(Handle<Window> window) noexcept {
			if (!window) return;
			if (window->hwnd_) DestroyWindow(window->hwnd_);
			window = nullptr;
#ifndef NDEBUG
			std::println(stdout, "Window destroyed: {}", window->title_);
#endif
			std::free(window);
		}
		[[nodiscard]] bool windowIsOpen(const Handle<Window> window) noexcept {
			return window->isOpen_;
		}
		void windowPollEvents(const Handle<Window> pWindow) noexcept {
			MSG msg{};
			while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
				TranslateMessage(&msg);
				DispatchMessage(&msg);
				if (msg.message == WM_QUIT) {
					pWindow->isOpen_ = false;
				}
			}
		}
	}

	std::expected<Window, Error> createWindow(const std::string_view title, const uint32_t width, const uint32_t height){
		auto handle = handle::createWindow(title, width, height);
		if (!handle) {
			return std::unexpected(handle.error());
		}
		return Window{ handle.value() };
	}
	Window::Window(const Handle<handle::Window> handle) : handle_(handle) {

	}
	Window::~Window() noexcept {
		handle::destroyWindow(handle_);
	}
	Window::Window(Window&& other) noexcept {
		handle_ = std::exchange(other.handle_, nullptr);
	}
	Window& Window::operator=(Window&& other) noexcept {
		handle_ = std::exchange(other.handle_, nullptr);
		return *this;
	}
	bool Window::isOpen() const noexcept {
		return handle::windowIsOpen(handle_);
	}
	void Window::pollEvents() const noexcept {
		return handle::windowPollEvents(handle_);
	}
}