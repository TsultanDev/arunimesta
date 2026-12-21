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
		const Instance&								baseInstance_				;
		vk::PhysicalDevice							physicalDevice_			{}	;
		const std::string							deviceName_				{}	;
		vk::PhysicalDeviceType						deviceType_				{}	;
		std::vector<struct QueueFamily>				queueFamilies_			{}  ;
		struct QueueFamily {
			vk::QueueFlags						flags_			{};
			bool								surfaceSupport_	{};
			std::vector<struct AdapterQueue>	adapterQueues_	{};
			struct AdapterQueue {
				bool alreadyRequested_{false};
			};
		};

		Adapter(const Instance& baseInstance, vk::PhysicalDevice physicalDevice, std::string_view, vk::PhysicalDeviceType, std::vector<QueueFamily>);
		friend std::expected<Handle<Adapter>, Error> Instance::requestAdapter(std::queue<std::variant<std::optional<Handle<Surface>&>, AdapterType>>) const;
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
