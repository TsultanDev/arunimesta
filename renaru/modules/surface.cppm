module;
#include <vulkan/vulkan.hpp>
#include <expected>
#include <memory>

export module renaru:surface;
import :instance;
import :error;
import winaru;

export namespace renaru {
	template< typename T> using Handle = std::unique_ptr<T>;

	class Surface {
		const Instance& baseInstance_			;
		vk::SurfaceKHR	surface_			{}	;

		Surface(const Instance&, vk::SurfaceKHR);
		using ResultSurface = std::expected<Surface, Error>;
		friend std::expected<Handle<Surface>, Error> Instance::createSurface(const Handle<winaru::Window>& window) const;
		friend std::expected<Handle<Adapter>, Error> Instance::requestAdapter(const std::queue<std::variant<std::optional<Handle<Surface>&>, AdapterType>>&) const;

		public:
		~Surface() noexcept;

		Surface(const Surface&)				= delete;
		Surface& operator=(const Surface&)	= delete;

		Surface(Surface&&)				noexcept = delete;
		Surface& operator=(Surface&&)	noexcept = delete;
	};
}