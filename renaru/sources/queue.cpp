module;
#include <print>
#include <vulkan/vulkan.hpp>
#include <expected>
module renaru;

namespace renaru {
	Queue::Queue(const Device& baseDevice, const vk::Queue queue, const std::string_view label, const vk::QueueFlags flags, const bool surfaceSupport)
		: baseDevice_(baseDevice), queue_(queue), label_(std::string{label}), flags_(flags), surfaceSupport_(surfaceSupport)
	{
#ifndef NDEBUG
		std::println(stdout, "Queue requested successfully!!. label: {}", label_);
#endif
	}
	Queue::~Queue() noexcept {
#ifndef NDEBUG
		std::println(stdout, "Queue released successfully!!");
#endif
	}
	std::expected<std::vector<Handle<Queue>>, Error> Device::requestQueues(const std::vector<std::string_view>& labels) const {
		auto counter = uint32_t{0};
		auto queues = std::vector<Handle<Queue>>{};

		for (const auto& [index_, flags_, queueCount_, surfaceSupport_] : baseAdapter_.queueFamilies_) {
			for (auto i = uint32_t{0}; i < queueCount_; ++i) {
				if (counter >= labels.size()) {
					return std::unexpected(Error{ .code = Error::Code::Unknown });
				}

				auto deviceQueueInfo = vk::DeviceQueueInfo2{
					{},
					index_,
					i,
					nullptr
				};
				auto vkQueue = vk::Queue{};
				device_.getQueue2(&deviceQueueInfo, &vkQueue, dispatcher_);

#ifndef NDEBUG
				std::string labelStr{labels[counter]};
				auto debugObjectName = vk::DebugUtilsObjectNameInfoEXT{
					vk::ObjectType::eQueue,
					reinterpret_cast<uint64_t>(static_cast<VkQueue>(vkQueue)),
					"",
					nullptr
				};
				if (device_.setDebugUtilsObjectNameEXT(&debugObjectName, dispatcher_) != vk::Result::eSuccess) {
					return std::unexpected(Error{ .code = Error::Code::DebugFunctionFailed });
				}
#endif
				queues.emplace_back(std::unique_ptr<Queue>(new Queue(*this, vkQueue, labels[counter], flags_, surfaceSupport_)));
				counter++;
			}
		}
		return queues;
	}
}
