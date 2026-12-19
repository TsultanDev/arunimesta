module;
#include <vulkan/vulkan.hpp>
#include <expected>

export module renaru.Surface;
import renaru.Instance;
import renaru.Error;
import winaru.Window;

export namespace renaru {
	class Surface {
		const Instance& baseInstance_	  ;
		vk::SurfaceKHR surface_			{};

		Surface(const Instance& baseInstance, vk::SurfaceKHR surface);
		using ResultSurface = std::expected<Surface, Error>;
		friend ResultSurface Instance::createSurface(winaru::Window* pWindow) const;

	public:
		~Surface() noexcept;

		Surface(const Surface&)				= delete;
		Surface& operator=(const Surface&)	= delete;

		Surface(Surface&& other)			noexcept;
		Surface& operator=(Surface&& other) noexcept;
		
	};
}