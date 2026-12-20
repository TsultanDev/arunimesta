module;
#include <vulkan/vulkan.hpp>
#include <string>
#include <string_view>
#include <cstdint>
#include <expected>
#include <memory>
export module renaru:adapter;
import :instance;
import :error;
import winaru;

export namespace renaru {
	template <typename T> using Handle = std::unique_ptr<T>;

	class Device;

	class Adapter {
		const Instance&								baseInstance_			;
		vk::PhysicalDevice							physicalDevice_		{}	;
		const std::string							deviceName_			{}	;
		uint32_t									deviceApiVersion_	{}	;
		vk::PhysicalDeviceType						deviceType_			{}	;
		std::vector<struct AdapterQueueProperties>	queueProperties_	{}	;
		struct AdapterQueueProperties {
			uint32_t		queueFamilyIndex{}	;
			vk::QueueFlags	queueFlags		{}	;
			bool			supported		{}	;
			uint32_t		queueCount		{}	;
		};

		Adapter(const Instance& baseInstance, vk::PhysicalDevice physicalDevice, std::string_view, uint32_t, vk::PhysicalDeviceType);
		friend std::expected<Handle<Adapter>, Error> Instance::requestAdapter(const AdapterRequestProperties&) const;
		friend Device;

		public:

		~Adapter() noexcept;

		Adapter(const Adapter&)				= delete;
		Adapter& operator=(const Adapter&)	= delete;

		Adapter(Adapter&&)				noexcept = delete;
		Adapter& operator=(Adapter&&)	noexcept = delete;

		std::expected<Handle<Device>, Error> createDevice(std::string_view) const;

	};
}
