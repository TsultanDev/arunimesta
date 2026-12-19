module;
#define VK_USE_PLATFORM_WIN32_KHR
#define VULKAN_HPP_NO_EXCEPTIONS
#include <vulkan/vulkan.hpp>
#include <expected>
#include <print>

module renaru;
import winaru;

namespace renaru {
	Surface::Surface(const vk::SurfaceKHR surface)
		: surface_(surface)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan surface created successfully!!");
#endif
	}
	ResultSurface Instance::createSurface(const winaru::Window* pWindow) const {

		vk::Win32SurfaceCreateInfoKHR createInfo{};
		createInfo.hwnd = pWindow->hwnd_;
		createInfo.hinstance = pWindow->hInstance_;
		vk::SurfaceKHR surface{};

		if (instance_.createWin32SurfaceKHR(&createInfo, nullptr, &surface, dispatcher_) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::SurfaceCreateFailed } };
		}
		
		return Surface(surface);
	}
	void Instance::destroySurface(Surface& surface) const {
		if (surface)
	}
}