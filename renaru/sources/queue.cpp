module;
#include <print>
#include <vulkan/vulkan.hpp>
#include <expected>
module renaru;

namespace renaru {
	Queue::Queue(const Device& baseDevice, const vk::Queue queue, const std::string_view label, const uint32_t familyIndex, const uint32_t index, const vk::QueueFlags flags, const bool surfaceSupport)
		: baseDevice_(baseDevice), queue_(queue), label_(std::string{label}), familyIndex_(familyIndex), index_(index), flags_(flags), surfaceSupport_(surfaceSupport)
	{
#ifndef NDEBUG
		std::println(stdout, "Queue requested successfully!!. label: {}, family: {}, index: {}", label_, familyIndex_, index_);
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
				auto labelString = (counter < labels.size()) ? std::string{labels[i]} : std::string{""};

				auto deviceQueueInfo = vk::DeviceQueueInfo2{
					{},
					index_,
					i,
					nullptr
				};
				auto vkQueue = vk::Queue{};
				device_.getQueue2(&deviceQueueInfo, &vkQueue, dispatcher_);

#ifndef NDEBUG
				auto debugObjectName = vk::DebugUtilsObjectNameInfoEXT{
					vk::ObjectType::eQueue,
					reinterpret_cast<uint64_t>(static_cast<VkQueue>(vkQueue)),
					labelString.data(),
					nullptr
				};
				if (device_.setDebugUtilsObjectNameEXT(&debugObjectName, dispatcher_) != vk::Result::eSuccess) {
					return std::unexpected(Error{ .code = Error::Code::DebugFunctionFailed });
				}
#endif
				queues.emplace_back(std::unique_ptr<Queue>(new Queue(*this, vkQueue, labelString, index_, i, flags_, surfaceSupport_)));
				counter++;
			}
		}
		return queues;
	}
	bool Queue::isGraphics() const {
		return static_cast<bool>((static_cast<uint32_t>(flags_) & static_cast<uint32_t>(vk::QueueFlagBits::eGraphics)));
	}
	bool Queue::isCompute() const {
		return static_cast<bool>((static_cast<uint32_t>(flags_) & static_cast<uint32_t>(vk::QueueFlagBits::eCompute)));
	}
	bool Queue::isTransfer() const {
		return static_cast<bool>((static_cast<uint32_t>(flags_) & static_cast<uint32_t>(vk::QueueFlagBits::eTransfer)));
	}
	bool Queue::isPresentSupported() const {
		return surfaceSupport_;
	}
}
