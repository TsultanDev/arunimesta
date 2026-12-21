module;
#include <vulkan/vulkan.hpp>
#include <string>
#include <string_view>
#include <cstdint>
#include <expected>
#include <memory>
#include <queue>
#include <variant>
#include <vector>
export module renaru:adapter;
import :instance;
import :error;
import winaru;

export namespace renaru {
	template <typename T> using Handle = std::unique_ptr<T>;

	class Device;

	class Adapter {
		struct QueueFamily {
			struct AdapterQueue {
				bool alreadyRequested_{false};
			};
			vk::QueueFlags				flags_			{};
			std::vector<AdapterQueue>	adapterQueues_	{};
			bool						surfaceSupport_	{};
		};

		const Instance&				baseInstance_		;
		vk::PhysicalDevice			physicalDevice_	{}	;
		const std::string			deviceName_		{}	;
		vk::PhysicalDeviceType		deviceType_		{}	;
		std::vector<QueueFamily>	queueFamilies_	{}	;

		Adapter(const Instance& baseInstance, vk::PhysicalDevice physicalDevice, std::string_view, vk::PhysicalDeviceType, std::vector<QueueFamily>);
		friend std::expected<Handle<Adapter>, Error> Instance::requestAdapter(std::queue<AdapterPriority>) const;
		friend Device;

		public:

		~Adapter() noexcept;

		Adapter(const Adapter&)				= delete;
		Adapter& operator=(const Adapter&)	= delete;

		Adapter(Adapter&&)				noexcept = delete;
		Adapter& operator=(Adapter&&)	noexcept = delete;

		[[nodiscard]] std::expected<Handle<Device>, Error> createDevice(std::string_view) const;

	};
}
