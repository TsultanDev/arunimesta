module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <print>
#include <string>
#include <string_view>
#include <vector>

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
		if (device_) {
			device_.destroy(nullptr, baseAdapter_.baseInstance_.dispatcher_);
		}
#ifndef NDEBUG
		std::println(stdout, "Vulkan device destroyed successfully!!, Label: {}", label_);
#endif
	}
	std::expected<Handle<Device>, Error> Adapter::createDevice(const std::string_view label) const {
		const auto queueFamilies = physicalDevice_.getQueueFamilyProperties(baseInstance_.dispatcher_);
		uint32_t graphicsQueueFamilyIndex = UINT32_MAX;
		for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilies.size()); ++i) {
			if (queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics) {
				graphicsQueueFamilyIndex = i;
				break;
			}
		}
		if (graphicsQueueFamilyIndex == UINT32_MAX) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed } };
		}

		const auto extensions = physicalDevice_.enumerateDeviceExtensionProperties(nullptr, baseInstance_.dispatcher_);
		if (extensions.result != vk::Result::eSuccess) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed } };
		}

		auto enableExtensions = std::vector<const char*>{};
		for (const auto& extension : extensions.value) {
			if (std::strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
				enableExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
			}
		}

		constexpr float queuePriority = 1.0f;
		const vk::DeviceQueueCreateInfo queueCreateInfo{
			{},
			graphicsQueueFamilyIndex,
			1,
			&queuePriority,
			nullptr
		};

		const vk::PhysicalDeviceFeatures deviceFeatures{};
		const vk::DeviceCreateInfo createInfo{
			{},
			queueCreateInfo,
			{},
			enableExtensions,
			&deviceFeatures,
			nullptr
		};

		vk::Device device{};
		if (physicalDevice_.createDevice(&createInfo, nullptr, &device, baseInstance_.dispatcher_) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed } };
		}

#ifndef NDEBUG
		if (!label.empty() && baseInstance_.dispatcher_.vkSetDebugUtilsObjectNameEXT != nullptr) {
			const std::string labelStr{ label };
			const vk::DebugUtilsObjectNameInfoEXT nameInfo{
				vk::ObjectType::eDevice,
				reinterpret_cast<uint64_t>(static_cast<VkDevice>(device)),
				labelStr.c_str()
			};
			(void)device.setDebugUtilsObjectNameEXT(nameInfo, baseInstance_.dispatcher_);
		}
#endif

		return std::unique_ptr<Device>(new Device{ *this, device, label });
	}
}
