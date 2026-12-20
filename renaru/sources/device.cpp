module;
#include <print>
#include <vulkan/vulkan.hpp>
#include <string_view>
module renaru;

namespace renaru {
	Device::Device(const Adapter& adapter, const vk::Device device, const std::string_view label)
		: baseAdapter_(adapter), device_(device), label_(label)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan device created successfully!!, Label: {}", label_);
#endif
	}
	Device::~Device() noexcept {
		if (device_) device_.destroy();
#ifndef NDEBUG
		std::println(stdout, "Vulkan device destroyed successfully!!, Label: {}", label_);
#endif
	}
	std::expected<Handle<Device>, Error> Adapter::createDevice(std::string_view) const {
		//
	}
}