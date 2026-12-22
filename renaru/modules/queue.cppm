module;
#include <memory>
#include <vulkan/vulkan.hpp>
#include <expected>
export module renaru:queue;
import :device;

export namespace renaru {
	template <typename T> using Handle = std::unique_ptr<T>;
	class Queue {
		const Device&	baseDevice_				;
		vk::Queue		queue_				{}	;
		std::string		label_				{}	;
		uint32_t		familyIndex_		{}	;
		uint32_t		index_				{}	;
		vk::QueueFlags	flags_					;
		bool			surfaceSupport_			;

		Queue(const Device&, vk::Queue, std::string_view, uint32_t, uint32_t, vk::QueueFlags, bool);
		friend std::expected<std::vector<Handle<Queue>>, Error> Device::requestQueues(const std::vector<std::string_view>&) const;

		public:
		~Queue() noexcept;

		Queue(const Queue&)				= delete;
		Queue& operator=(const Queue&)	= delete;

		Queue(Queue&&)			noexcept = delete;
		Queue& operator=(Queue&&) noexcept = delete;

		[[nodiscard]] bool isGraphics() const;
		[[nodiscard]] bool isCompute() const;
		[[nodiscard]] bool isTransfer() const;
		[[nodiscard]] bool isPresentSupported() const;
	};
}