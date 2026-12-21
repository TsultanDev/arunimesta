module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <memory>
#include <queue>
#include <string_view>
#include <variant>

export module renaru:instance;
import :error;
import winaru;

export namespace renaru {
	template <typename T> using Handle = std::unique_ptr<T>;
	class Surface;
	class Adapter;
	class Device;

	enum class AdapterType : uint32_t {
		Discrete	= 0x10000000,
		Integrated	= 0x10000001,
		CPU			= 0x10000002,
		Virtual		= 0x10000003,
	};

	using AdapterPriority = std::variant<const Handle<Surface>*, AdapterType>;

	uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
	std::expected<Handle<class Instance>, Error> createInstance(std::string_view name, uint32_t version);
	class Instance {
		vk::detail::DispatchLoaderDynamic	dispatcher_		{};
		vk::Instance						instance_		{};
		vk::DebugUtilsMessengerEXT			debugMessenger_	{};

		Instance(vk::Instance, vk::DebugUtilsMessengerEXT, vk::detail::DispatchLoaderDynamic);

		friend std::expected<Handle<Instance>, Error> createInstance(std::string_view, uint32_t);

		friend Surface;
		friend Adapter;
		friend Device;

	public:
		~Instance() noexcept;

		Instance(const Instance&)				= delete;
		Instance& operator=(const Instance&)	= delete;

		Instance(Instance&&)			noexcept = delete;
		Instance& operator=(Instance&&) noexcept = delete;

		[[nodiscard]] std::expected<Handle<Surface>, Error> createSurface(const Handle<winaru::Window>& window) const;
		[[nodiscard]] std::expected<Handle<Adapter>, Error> requestAdapter(std::queue<AdapterPriority>) const;
	};
}
