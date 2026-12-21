module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <print>
#include <queue>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

module renaru;

namespace {
	template <class... Ts>
	struct overloaded : Ts... {
		using Ts::operator()...;
	};

	constexpr vk::PhysicalDeviceType toVkDeviceType(const renaru::AdapterType type) noexcept {
		switch (type) {
		case renaru::AdapterType::Discrete:
			return vk::PhysicalDeviceType::eDiscreteGpu;
		case renaru::AdapterType::Integrated:
			return vk::PhysicalDeviceType::eIntegratedGpu;
		case renaru::AdapterType::CPU:
			return vk::PhysicalDeviceType::eCpu;
		case renaru::AdapterType::Virtual:
			return vk::PhysicalDeviceType::eVirtualGpu;
		}
		return vk::PhysicalDeviceType::eOther;
	}
}

namespace renaru {
	Adapter::Adapter(
		const Instance& baseInstance,
		const vk::PhysicalDevice physicalDevice,
		const std::string_view name,
		const vk::PhysicalDeviceType type,
		std::vector<QueueFamily> queueFamilies
	)
		: baseInstance_(baseInstance)
		, physicalDevice_(physicalDevice)
		, deviceName_(std::string{name})
		, deviceType_(type)
		, queueFamilies_(std::move(queueFamilies))
	{
#ifndef NDEBUG
		std::println(
			stdout,
			"Vulkan adapter requested!!. name: {}, type: {}, queue families: {}.",
			deviceName_,
			vk::to_string(deviceType_),
			queueFamilies_.size()
		);
#endif
	}

	Adapter::~Adapter() noexcept {
#ifndef NDEBUG
		std::println(stdout, "Vulkan adapter clear!!. name: {}.", deviceName_);
#endif
	}

	std::expected<Handle<Adapter>, Error> Instance::requestAdapter(std::queue<AdapterPriority> priorities) const {
		auto [deviceResult, devices] = instance_.enumeratePhysicalDevices(dispatcher_);
		if (deviceResult != vk::Result::eSuccess || devices.empty()) {
			return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
		}

		auto buildQueueFamilies = [this](const vk::PhysicalDevice device, const vk::SurfaceKHR surface) {
			const auto queueFamilyProps = device.getQueueFamilyProperties(dispatcher_);
			std::vector<Adapter::QueueFamily> families{};
			families.reserve(queueFamilyProps.size());

			for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilyProps.size()); ++i) {
				const auto& qfProps = queueFamilyProps[i];
				bool surfaceSupport = false;
				if (surface) {
					vk::Bool32 supported{ vk::False };
					if (device.getSurfaceSupportKHR(i, surface, &supported, dispatcher_) == vk::Result::eSuccess) {
						surfaceSupport = (supported == vk::True);
					}
				}
				families.push_back(Adapter::QueueFamily{
					.flags_ = qfProps.queueFlags,
					.surfaceSupport_ = surfaceSupport,
					.adapterQueues_ = std::vector<Adapter::QueueFamily::AdapterQueue>(qfProps.queueCount)
				});
			}
			return families;
		};

		if (priorities.empty()) {
			std::println(stderr, "[Warning] : Priorities are empty!!. if you don't need sort GPU, it will return first GPU that got first!!");
			const auto selectedDevice = devices.front();
			const auto props = selectedDevice.getProperties(dispatcher_);
			return std::unique_ptr<Adapter>(new Adapter{
				*this,
				selectedDevice,
				props.deviceName.data(),
				props.deviceType,
				buildQueueFamilies(selectedDevice, vk::SurfaceKHR{})
			});
		}

		vk::SurfaceKHR targetSurface{};

		while (!priorities.empty()) {
			auto priority = priorities.front();
			priorities.pop();

			const auto stepResult = std::visit(overloaded{
				[this, &devices, &targetSurface](const Handle<Surface>* surface) -> std::expected<void, Error> {
					if (surface == nullptr || !(*surface) || !(*surface)->surface_) {
						std::println(stderr, "[Error] : None of the surfaces provided or the surface is invalid!!");
						return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
					}

					const vk::SurfaceKHR vkSurface = (*surface)->surface_;
					targetSurface = vkSurface;

					std::vector<vk::PhysicalDevice> matching{};
					for (const auto& device : devices) {
						const auto queueFamilyProps = device.getQueueFamilyProperties(dispatcher_);
						bool supportsPresent = false;
						for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilyProps.size()); ++i) {
							vk::Bool32 supported{ vk::False };
							if (device.getSurfaceSupportKHR(i, vkSurface, &supported, dispatcher_) == vk::Result::eSuccess && supported == vk::True) {
								supportsPresent = true;
								break;
							}
						}
						if (supportsPresent) {
							matching.push_back(device);
						}
					}

					if (matching.empty()) {
						return std::unexpected{ Error{ .code = Error::Code::AdapterRequestFailed } };
					}

					devices = std::move(matching);
					return {};
				},
				[this, &devices](const AdapterType type) -> std::expected<void, Error> {
					if (devices.size() <= 1) {
						return {};
					}

					const auto expectedType = toVkDeviceType(type);
					std::vector<vk::PhysicalDevice> matching{};
					for (const auto& device : devices) {
						const auto props = device.getProperties(dispatcher_);
#ifndef NDEBUG
						std::println(stdout, "Adapter name: {}", props.deviceName.data());
						std::println(stdout, "Adapter type: {}", vk::to_string(props.deviceType));
#endif
						if (props.deviceType == expectedType) {
							matching.push_back(device);
						}
					}

					if (!matching.empty()) {
						devices = std::move(matching);
					}
					return {};
				}
			}, priority);

			if (!stepResult) {
				return std::unexpected{ stepResult.error() };
			}
		}

		const auto selectedDevice = devices.front();
		const auto props = selectedDevice.getProperties(dispatcher_);

#ifndef NDEBUG
		std::println(stdout, "Selected adapter name: {}", props.deviceName.data());
		std::println(stdout, "Selected adapter type: {}", vk::to_string(props.deviceType));
#endif

		return std::unique_ptr<Adapter>(new Adapter{
			*this,
			selectedDevice,
			props.deviceName.data(),
			props.deviceType,
			buildQueueFamilies(selectedDevice, targetSurface)
		});
	}
}
