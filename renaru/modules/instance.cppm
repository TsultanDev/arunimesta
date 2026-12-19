module;
#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <expected>
#include <string_view>

export module renaru:instance;
import :error;
import winaru;

export namespace renaru {
	namespace handle {
		class Surface;
		class Instance {
			vk::Instance						instance_		{};
			vk::DebugUtilsMessengerEXT			debugMessenger_	{};
			vk::detail::DispatchLoaderDynamic	dispatcher_		{};

			friend std::expected<Instance*, Error> createInstance(std::string_view, uint32_t);
			friend void destroyInstance(Instance*);
			friend std::expected<Surface*, Error> instanceCreateSurface(Instance*, winaru::handle::Window*);
			friend void instanceDestroySurface(Surface*);
		};

		std::expected<Instance*, Error> createInstance(std::string_view, uint32_t);
		void destroyInstance(Instance*);
		std::expected<Surface*, Error> instanceCreateSurface(Instance*, winaru::handle::Window*);
		void instanceDestroySurface(Surface*);
	}

	class Surface;

	uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
	std::expected<class Instance, Error> createInstance(std::string_view name, uint32_t version);
	class Instance {
		handle::Instance* handle_{nullptr};

		Instance(handle::Instance* instance);

		friend std::expected<Instance, Error> createInstance(std::string_view, uint32_t);

	public:
		void destroy() noexcept;

		std::expected<Surface, Error> createSurface(const winaru::Window* pWindow) const;
		void destroySurface(Surface& surface) noexcept;
	};
}
