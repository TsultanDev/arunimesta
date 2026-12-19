module;
#include <string_view>
#include <cstdint>
#include <expected>
#include <string>
#include <Windows.h>
#include <memory>
#include <cassert>
#include <print>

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
	std::expected<Handle<Window>, Error> createWindow(std::string_view title, uint32_t width, uint32_t height){
		assert(title.empty() == false && "Window title cannot be empty");
		assert(width != 0 && "Window width cannot be zero");
		assert(height != 0 && "Window height cannot be zero");


		const auto hInstance = GetModuleHandle(nullptr);
		if (hInstance == nullptr) {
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
			return std::unexpected( Error{ .code = Error::Code::WindowCreationFailed});
		}
		ShowWindow(hwnd, SW_SHOW);
		UpdateWindow(hwnd);

		return std::unique_ptr<Window>(new Window(hInstance, hwnd, title, width, height, true));
	}
	Window::Window(const HINSTANCE hinstance, const HWND hwnd, const std::string_view title, const uint32_t width, const uint32_t height, const bool isOpen)
		: hInstance_(hinstance), hwnd_(hwnd), title_(std::string{title}), width_(width), height_(height), isOpen_(isOpen)
	{
#ifndef NDEBUG
		std::println(stdout, "Window created: {} ({}x{})", title_, width_, height_);
#endif
	}
	Window::~Window() noexcept {
		if (hwnd_) DestroyWindow(hwnd_);
#ifndef NDEBUG
		std::println(stdout, "Window destroyed: {}", title_);
#endif
	}
	bool Window::isOpen() const noexcept {
		return isOpen_;
	}
	void Window::pollEvents(){
		MSG msg{};
		while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			if (msg.message == WM_QUIT) {
				isOpen_ = false;
			}
		}
	}
	std::pair<void*, void*> Window::getPointer() const {
		return {hInstance_, hwnd_} ;
	}
}