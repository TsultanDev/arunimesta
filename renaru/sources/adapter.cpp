module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <print>
#include <variant>

module renaru;

template<class... Ts>
struct overloaded : Ts... { using Ts::operator()...; };

namespace renaru {
	Adapter::Adapter(const Instance& baseInstance, const vk::PhysicalDevice physicalDevice, const std::string_view name, const vk::PhysicalDeviceType type)
		: baseInstance_(baseInstance), physicalDevice_(physicalDevice), deviceName_(std::string{name}), deviceType_(type)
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
	std::expected<Handle<Adapter>, Error> Instance::requestAdapter(const std::queue<std::variant<std::optional<Handle<Surface>&>, AdapterType>>& priorities) const {
		auto [deviceResult, devices] = instance_.enumeratePhysicalDevices(dispatcher_);
		if (deviceResult != vk::Result::eSuccess || devices.empty()) {
			return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
		}

		if (priorities.empty()) {
			std::println(stderr, "[Warning] : Priorities are empty!!. if you don't need sort GPU, it will return first GPU that got first!!");
			const auto props = devices.front().getProperties(dispatcher_);
			return std::unique_ptr<Adapter>(new Adapter{*this, devices.front(), props.deviceName.data(), props.deviceType});
		}

		auto queueDevice = std::queue{std::from_range, devices};
		while (queueDevice.size() != 1) {
			auto device = queueDevice.front();
			queueDevice.pop();

			for (const auto& priority : priorities) {
				std::visit(overloaded {
					[this, queueDevice, device](const std::optional<Handle<Surface>&>& surface) {
						if (!surface.has_value() || !surface.value().get()->surface_) {
							std::println(stderr, "[Error] : None of the surfaces provided or the surface is invalid!!");
						}
						auto props = device.getProperties(dispatcher_);
#ifndef NDEBUG
						std::println(stdout, "Adapter name: {}", props.deviceName.data());
						std::println(stdout, "Adapter type: {}", vk::to_string(props.deviceType));
#endif
						auto queueFamilyProperties = device.getQueueFamilyProperties(dispatcher_);
						for (auto j = 0; j < queueFamilyProperties.size(); ++j) {
							vk::Bool32 supported{vk::False};
							if (device.getSurfaceSupportKHR(j, surface.value().get()->surface_, &supported, dispatcher_) != vk::Result::eSuccess) {
								return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
							}
							if (!supported) continue;

						}
					},
					[](const AdapterType& type) {

					},
				}, priority);
			}
		}


		for (const auto& device : devices.value) {
			const auto deviceProps = device.getProperties(dispatcher_);
#ifndef NDEBUG
			std::println("Adapter name: {}", deviceProps.deviceName.data());
			std::println("API version: {}", deviceProps.apiVersion);
			std::println("Device type: {}", deviceProps.deviceType);
#endif
		}



	}
}
