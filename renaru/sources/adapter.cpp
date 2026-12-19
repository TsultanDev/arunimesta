module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <print>

module renaru;

namespace renaru {
	Adapter::Adapter(const Instance& baseInstance, vk::PhysicalDevice physicalDevice, std::string_view name, uint32_t version, vk::PhysicalDeviceType type)
		: baseInstance_(baseInstance), physicalDevice_(physicalDevice), deviceName_(std::string{name}), deviceApiVersion_(version), deviceType_(type)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan adapter requested!!. name: {}, version: {}.", deviceName_, deviceApiVersion_);
#endif
	}
	Adapter::~Adapter() {
#ifndef NDEBUG
		std::println(stdout, "Vulkan adapter clear!!. name: {}.", deviceName_);
#endif
	}
	std::expected<Handle<class Adapter>, Error> Instance::requestAdapter(const AdapterRequestProperties& props) const {
		//
	}
}
