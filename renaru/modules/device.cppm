module;
#include <vulkan/vulkan.hpp>
#include <string>
#include <string_view>
#include <vector>
#include <expected>
#include <memory>
export module renaru:device;
import :adapter;
import :error;

export namespace renaru {
	template <typename T> using Handle = std::unique_ptr<T>;

	class Queue;

	class Device {
		const Adapter&						baseAdapter_	;
		vk::Device							device_		{}	;
		std::string							label_		{}	;
		vk::detail::DispatchLoaderDynamic	dispatcher_	{}	;

		Device(const Adapter&, vk::Device, std::string_view, vk::detail::DispatchLoaderDynamic);
		friend std::expected<Handle<Device>, Error> Adapter::createDevice(std::string_view) const;

		public:
		~Device() noexcept;

		Device(const Device&)				= delete;
		Device& operator=(const Device&)	= delete;

		Device(Device&&)			noexcept = delete;
		Device& operator=(Device&&) noexcept = delete;

		[[nodiscard]] std::expected<std::vector<Handle<Queue>>, Error> requestQueues(const std::vector<std::string_view>&) const;

	};
}
