module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <print>
#include <variant>

module renaru;

namespace {
	template <class... Ts>
	struct overloaded : Ts... {
		using Ts::operator()...;
	};
}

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
	std::expected<Handle<Adapter>, Error> Instance::requestAdapter(std::queue<std::variant<std::optional<Handle<Surface>&>, AdapterType>> priorities) const {
		auto [deviceResult, devices] = instance_.enumeratePhysicalDevices(dispatcher_);
		if (deviceResult != vk::Result::eSuccess || devices.empty()) {
			return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
		}

		if (priorities.empty()) {
			std::println(stderr, "[Warning] : Priorities are empty!!. if you don't need sort GPU, it will return first GPU that got first!!");
			const auto props = devices.front().getProperties(dispatcher_);
			return std::unique_ptr<Adapter>(new Adapter{*this, devices.front(), props.deviceName.data(), props.deviceType});
		}

		auto adapter = Adapter(*this, VK_NULL_HANDLE, "", vk::PhysicalDeviceType::eOther, std::vector<Adapter::QueueFamily>{});

		while(priorities.size() > 0	) {
			auto priority = priorities.front();
			priorities.pop();

			std::expected<vk::SurfaceKHR, Error> value = std::visit(overloaded {
				[this, devices](const std::optional<Handle<Surface>&>& surface)->std::expected<vk::SurfaceKHR, Error> {
					const auto device = devices.front();

					if (!surface.has_value() || !surface.value().get()->surface_) {
						std::println(stderr, "[Error] : None of the surfaces provided or the surface is invalid!!");
					}
					auto props = device.getProperties(dispatcher_);
#ifndef NDEBUG
					std::println(stdout, "Adapter name: {}", props.deviceName.data());
					std::println(stdout, "Adapter type: {}", vk::to_string(props.deviceType));
#endif
					const auto queueFamilyProperties = device.getQueueFamilyProperties(dispatcher_);
					for (auto j = 0; j < queueFamilyProperties.size();) {
						vk::Bool32 supported{vk::False};
						if (device.getSurfaceSupportKHR(j, surface.value().get()->surface_, &supported, dispatcher_) != vk::Result::eSuccess) {
							return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
						}
						if (!supported) { return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } }; }
						break;
					}

					return surface.value().get()->surface_;
				},
				[this, devices](const AdapterType& type) -> std::expected<vk::SurfaceKHR, Error> {
					const auto device = devices.front();
					const auto props = device.getProperties(dispatcher_);
#ifndef NDEBUG
					std::println(stdout, "Adapter name: {}", props.deviceName.data());
					std::println(stdout, "Adapter type: {}", vk::to_string(props.deviceType));
#endif
					switch (type) {
					case AdapterType::Discrete:
						if (props.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
							return ;
						}
						break;
					case AdapterType::Integrated:
						if (props.deviceType == vk::PhysicalDeviceType::eIntegratedGpu) {
							return true;
						}
						break;
					case AdapterType::CPU:
						if (props.deviceType == vk::PhysicalDeviceType::eCpu) {
							return true;
						}
						break;
					case AdapterType::Virtual:
						if (props.deviceType == vk::PhysicalDeviceType::eVirtualGpu) {
							return true;
						}
						break;
					}
					return false;
				},
			}, priority);
			std::visit([](const auto&) {

			}, value);
			if (value.has_value()) {
				return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
			}
			if (value.value() == true) {
				break;
			}
			devices.erase(devices.begin());

			if (devices.size() == 1) {
				break;
			}
		}

		const auto selectedDevice = devices.front();
		auto props = selectedDevice.getProperties(dispatcher_);

#ifndef NDEBUG
		std::println(stdout, "Adapter name: {}", props.deviceName.data());
#endif
		const auto queueFamilyProperties = selectedDevice.getQueueFamilyProperties(dispatcher_);
		for (auto j = 0; j < queueFamilyProperties.size(); ++j) {
			vk::Bool32 supported{vk::False};
			if (selectedDevice.getSurfaceSupportKHR(j, , dispatcher_) != vk::Result::eSuccess) {}
		}

	}
}
