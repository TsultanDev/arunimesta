module;
#include <vulkan/vulkan.hpp>
#include <expected>
#include <memory>
#include <cassert>
#include <print>

module renaru;
import winaru;

namespace renaru {
	Surface::Surface(const Instance& baseInstance, const vk::SurfaceKHR surface)
		: baseInstance_(baseInstance), surface_(surface)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan surface created successfully!!");
#endif
	}
	Surface::~Surface() noexcept {
		if (surface_) baseInstance_.instance_.destroySurfaceKHR(surface_, nullptr, baseInstance_.dispatcher_);
#ifndef NDEBUG
		std::println(stdout, "Vulkan surface destroyed successfully!!");
#endif
	}
	std::expected<Handle<Surface>, Error> Instance::createSurface(const Handle<winaru::Window>& window) const {
		auto [hInstance, hwnd] = window->getPointer();

		vk::Win32SurfaceCreateInfoKHR createInfo{
			{},
			static_cast<HINSTANCE>(hInstance),
			static_cast<HWND>(hwnd),
			nullptr
		};
		vk::SurfaceKHR surface{};

		if (instance_.createWin32SurfaceKHR(&createInfo, nullptr, &surface, dispatcher_) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ Error::Code::SurfaceCreateFailed } };
		}
		
		return std::unique_ptr<Surface>(new Surface{ *this, surface });
	}
}