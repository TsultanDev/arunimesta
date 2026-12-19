module;
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.hpp>
#include <expected>
#include <print>

module renaru.Surface;
import renaru.Instance;
import winaru.Window;
import renaru.Error;

namespace renaru {
	Surface::Surface(const Instance& baseInstance, vk::SurfaceKHR surface)
		: baseInstance_(baseInstance), surface_(surface) \
	{
#ifndef NDEBUG
		std::println(stout, "Vulkan surface created successfully!!");
#endif
	}
	Surface::~Surface() noexcept {
		if (surface_) {
			baseInstance_.instance_.destroySurfaceKHR(surface_, nullptr, baseInstance_.dispatcher_);
#ifndef NDEBUG
			std::println(stout, "Vulkan surface destroyed successfully!!");
#endif
		}
	}
	Surface::Surface(Surface&& other) noexcept
		: baseInstance_(other.baseInstance_), surface_(std::exchange(other.surface_, {})) {}
	Surface& Surface::operator=(Surface&& other) noexcept {
		if (this != &other) {
			if (surface_) {
				baseInstance_.instance_.destroySurfaceKHR(surface_, nullptr, baseInstance_.dispatcher_);
			}
			surface_ = std::exchange(other.surface_, {});
		}
		return *this;
	}

	ResultSurface Instance::createSurface(winaru::Window* pWindow) const {
		SDL_PropertiesID props = SDL_GetWindowProperties(pWindow->window_);
		if (props == nullptr) {
			return std::unexpected{ Error{ Error::Code::SurfaceCreateFailed } };
		}

		HINSTANCE hInstance = SDL_GetPointerProperty(props, SDL_WINDOW_PROPERTY_HINSTANCE, nullptr);
		HWND hwnd = SDL_GetPointerProperty(props, SDL_WINDOW_PROPERTY_HWND, nullptr);

		vk::Win32SurfaceCreateInfoKHR createInfo{};
		createInfo.hwnd = hwnd;
		createInfo.hinstance = hInstance;
		vk::SurfaceKHR surface{};

		if (instance_.createWin32SurfaceKHR(createInfo, nullptr, &surface, .dispatcher_) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::SurfaceCreateFailed } };
		}
		
		return Surface(*this, surface);
	}
}