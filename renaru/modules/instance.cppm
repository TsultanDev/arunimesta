module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <string_view>

export module renaru:instance;
import :error;
import winaru;

export namespace renaru {
	class Surface;
	using ResultSurface = std::expected<Surface, Error>;

	class Instance {
		vk::Instance						instance_		{};
		vk::DebugUtilsMessengerEXT			debugMessenger_	{};
		vk::detail::DispatchLoaderDynamic	dispatcher_		{};

		Instance(vk::Instance, vk::DebugUtilsMessengerEXT, vk::detail::DispatchLoaderDynamic);
		using ResultInstance = std::expected<Instance, Error>;
		friend ResultInstance createInstance(std::string_view, uint32_t);

	public:
		~Instance() noexcept;

		Instance(const Instance&)				= delete;
		Instance& operator=(const Instance&)	= delete;

		Instance(Instance&& other)				noexcept;
		Instance& operator=(Instance&& other)	noexcept;

		ResultSurface createSurface(winaru::Window* pWindow) const;

	};

	uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
	using ResultInstance = std::expected<Instance, Error>;
	ResultInstance createInstance(std::string_view name, uint32_t version);
}
