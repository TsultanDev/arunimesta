module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <print>

module renaru;

namespace renaru {
	Adapter::Adapter(const Instance& baseInstance, vk::PhysicalDevice physicalDevice, std::string_view name, uint32_t version, vk::PhysicalDeviceType type)
		: baseInstance_(baseInstance), physicalDevice_(physicalDevice), deviceName_(std::string{name}), deviceApiVersion_(version), deviceType_(type)
	{
#ifndef NDEBUG
		std::println(stdout, "Vulkan adapter requested!!. name: {}, version: {}.{}.{} .", deviceName_, VK_VERSION_MAJOR(deviceApiVersion_), VK_VERSION_MINOR(deviceApiVersion_), VK_VERSION_PATCH(deviceApiVersion_));
#endif
	}
	Adapter::~Adapter() noexcept {
#ifndef NDEBUG
		std::println(stdout, "Vulkan adapter clear!!. name: {}.", deviceName_);
#endif
	}
	std::expected<Handle<Adapter>, Error> Instance::requestAdapter(const AdapterRequestProperties& props) const {
		const auto devices = instance_.enumeratePhysicalDevices(dispatcher_);
		if (devices.result != vk::Result::eSuccess || devices.value.empty()) {
			return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
		}

		const vk::SurfaceKHR targetSurface =
			(props.targetSurface != nullptr && *props.targetSurface != nullptr)
				? (*props.targetSurface)->surface_
				: vk::SurfaceKHR{};

		vk::PhysicalDevice selectedDevice{};
		vk::PhysicalDeviceProperties selectedProps{};
		bool found = false;

		for (const auto& device : devices.value) {
			const auto deviceProps = device.getProperties(dispatcher_);

			if (props.isDiscreteGpu && deviceProps.deviceType != vk::PhysicalDeviceType::eDiscreteGpu) {
				continue;
			}

			if (targetSurface) {
				const auto queueFamilies = device.getQueueFamilyProperties(dispatcher_);
				bool supportsPresent = false;
				for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilies.size()); ++i) {
					const auto presentSupport = device.getSurfaceSupportKHR(i, targetSurface, dispatcher_);
					if (presentSupport.result == vk::Result::eSuccess && presentSupport.value == VK_TRUE) {
						supportsPresent = true;
						break;
					}
				}
				if (!supportsPresent) {
					continue;
				}
			}

			if (!found) {
				selectedDevice = device;
				selectedProps = deviceProps;
				found = true;
				if (!props.isLatestVersion) {
					break;
				}
			} else if (props.isLatestVersion && deviceProps.apiVersion > selectedProps.apiVersion) {
				selectedDevice = device;
				selectedProps = deviceProps;
			}
		}

		if (!found) {
			return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
		}

		return std::unique_ptr<Adapter>(new Adapter{
			*this,
			selectedDevice,
			selectedProps.deviceName.data(),
			selectedProps.apiVersion,
			selectedProps.deviceType
		});
	}
}
