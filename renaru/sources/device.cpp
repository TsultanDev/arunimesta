module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <print>
#include <set>
#include <string>
#include <string_view>
#include <vector>

module renaru;

namespace renaru {
	Device::Device(const Adapter& adapter, const vk::Device device, const std::string_view label, vk::detail::DispatchLoaderDynamic dispatcher)
		: baseAdapter_(adapter), device_(device), label_(label), dispatcher_(dispatcher)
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
		std::optional<uint32_t> graphicsFamilyIndex = std::nullopt;
		std::optional<uint32_t> presentFamilyIndex = std::nullopt;

		const auto it = std::ranges::find_if(queueFamilies_, [](const QueueFamily& queueFamily) {
			return ((queueFamily.flags_ & vk::QueueFlagBits::eGraphics) == vk::QueueFlagBits::eGraphics) && queueFamily.surfaceSupport_;
		});
		if (it != queueFamilies_.end()) {
			const auto index = static_cast<uint32_t>(std::distance(queueFamilies_.begin(), it));
			graphicsFamilyIndex = index;
			presentFamilyIndex = index;
		}
		else {
			const auto graphics_it = std::ranges::find_if(queueFamilies_, [](const QueueFamily& queueFamily) {
				return ((queueFamily.flags_ & vk::QueueFlagBits::eGraphics) == vk::QueueFlagBits::eGraphics);
			});
			if (graphics_it != queueFamilies_.end()) {
				const auto index = static_cast<uint32_t>(std::distance(queueFamilies_.begin(), graphics_it));
				graphicsFamilyIndex = index;

			}
			const auto present_it = std::ranges::find_if(queueFamilies_, [](const QueueFamily& queueFamily) {
				return queueFamily.surfaceSupport_;
			});
			if (present_it != queueFamilies_.end()) {
				const auto index = static_cast<uint32_t>(std::distance(queueFamilies_.begin(), present_it));
				presentFamilyIndex = index;
			}
		}
		if (!graphicsFamilyIndex || !presentFamilyIndex) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed}};
		}
		const auto deviceQueueFamilyIndices = std::set<uint32_t>{graphicsFamilyIndex, presentFamilyIndex};
		auto deviceQueueInfos = std::vector<vk::DeviceQueueCreateInfo>{};

		constexpr auto queuePriorities = float{1.0f};
		for (const auto index : deviceQueueFamilyIndices) {
			deviceQueueInfos.emplace_back(vk::DeviceQueueCreateInfo{
				{},
				index,
				1,
				&queuePriorities,
				nullptr
			});
		}

		const auto layers = std::vector<const char*>{};
		const auto extensions = std::vector<const char*>{VK_KHR_SWAPCHAIN_EXTENSION_NAME};
		constexpr auto features = vk::PhysicalDeviceFeatures{};

		auto deviceInfo = vk::DeviceCreateInfo{
			{},
			deviceQueueInfos,
			layers,
			extensions,
			&features,
			nullptr
		};

		vk::Device device = VK_NULL_HANDLE;
		if (physicalDevice_.createDevice(&deviceInfo, nullptr, &device, baseInstance_.dispatcher_) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed}};
		}
		auto dispatcher = baseInstance_.dispatcher_;
		dispatcher.init(device);

#ifndef NDEBUG
		auto DeviceDebugInfo = vk::DebugUtilsObjectNameInfoEXT{
			vk::ObjectType::eDevice,
			reinterpret_cast<uint64_t>(static_cast<VkDevice>(device)),
			label.data(),
			nullptr
		};
		if (device.setDebugUtilsObjectNameEXT(&DeviceDebugInfo, dispatcher) != vk::Result::eSuccess) {
			return std::unexpected{ Error{ .code = Error::Code::DeviceCreateFailed }};
		}
#endif

		return std::unique_ptr<Device>(new Device{ *this, device, label, dispatcher});
	}
}
