module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <string_view>

export module renaru:instance;
import :error;

namespace renaru {
	export class Instance {
		vk::detail::DispatchLoaderDynamic	dispatcher_		{};
		vk::Instance						instance_		{};
		vk::DebugUtilsMessengerEXT			debugMessenger_	{};

		Instance(vk::Instance instance, vk::DebugUtilsMessengerEXT debugMessenger, vk::detail::DispatchLoaderDynamic dispatcher);
		using ResultInstance = std::expected<Instance, Error>;
		friend ResultInstance createInstance(std::string_view name, uint32_t version);

	public:
		~Instance() noexcept;

		Instance(const Instance&)				= delete;
		Instance& operator=(const Instance&)	= delete;

		Instance(Instance&& other) noexcept;
		Instance& operator=(Instance&& other) noexcept;

	};

	export uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
	export using ResultInstance = std::expected<Instance, Error>;
	export ResultInstance createInstance(std::string_view name, uint32_t version);
}