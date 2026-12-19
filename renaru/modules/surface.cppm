module;
#include <vulkan/vulkan.hpp>
#include <expected>

export module renaru:surface;
import :instance;
import :error;
import winaru;

export namespace renaru {
	class Surface {
		vk::SurfaceKHR surface_			{};

		explicit Surface(vk::SurfaceKHR surface);
		using ResultSurface = std::expected<Surface, Error>;
		friend ResultSurface Instance::createSurface(const winaru::Window* pWindow) const;
	};
}