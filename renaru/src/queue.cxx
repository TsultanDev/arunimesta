module;

#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <utility>

#include <vulkan/vulkan.hpp>

module renaru;

import :instance;
import :adapter;
import :device;
import :queue;

#ifndef NDEBUG
static const char* queueTypeLabel(const renaru::QueueType type) noexcept
{
    switch (type) {
    case renaru::QueueType::eSwapchain:
        return "Swapchain Queue";
    default:
        return "Unknown Queue";
    }
}
#endif

namespace renaru
{
    Queue::Queue() = default;

    Queue::~Queue()
    {
        _device      = nullptr;
        _queue       = VK_NULL_HANDLE;
        _type        = QueueType::eNone;
        _familyIndex = VK_QUEUE_FAMILY_IGNORED;
    }

    Queue::Queue(Queue&& other) noexcept
    {
        _device      = other._device;
        _queue       = other._queue;
        _type        = other._type;
        _familyIndex = other._familyIndex;

        other._device      = nullptr;
        other._queue       = VK_NULL_HANDLE;
        other._type        = QueueType::eNone;
        other._familyIndex = VK_QUEUE_FAMILY_IGNORED;
    }

    Queue& Queue::operator=(Queue&& other) noexcept
    {
        if (this != &other) {
            _device      = other._device;
            _queue       = other._queue;
            _type        = other._type;
            _familyIndex = other._familyIndex;

            other._device      = nullptr;
            other._queue       = VK_NULL_HANDLE;
            other._type        = QueueType::eNone;
            other._familyIndex = VK_QUEUE_FAMILY_IGNORED;
        }
        return *this;
    }

    vk::Queue Queue::native() const noexcept
    {
        return _queue;
    }

    QueueType Queue::type() const noexcept
    {
        return _type;
    }

    std::uint32_t Queue::familyIndex() const noexcept
    {
        return _familyIndex;
    }

    Device::Result<Queue> Device::requestQueue(const QueueType type)
    {
        const auto validate = [&]() -> std::expected<void, Error> {
            if (!_device) {
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = "Vulkan device handle is null.",
                });
            }
            if (_adapter == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = "Vulkan adapter handle is null.",
                });
            }
            if (_dispatcher.vkGetDeviceQueue == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = "vkGetDeviceQueue function pointer is not loaded.",
                });
            }
            if (type == QueueType::eNone) {
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = "QueueType must not be eNone.",
                });
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        const auto resolveFamilyIndex = [&]() -> std::expected<std::uint32_t, Error> {
            switch (type) {
            case QueueType::eSwapchain:
                if (!_adapter->_supportSurface) {
                    return std::unexpected(Error{
                        .code = Error::Code::eQueueRequestFailed,
                        .message = "Swapchain queue requested on an adapter without surface support.",
                    });
                }
                if (_presentQueueFamily == VK_QUEUE_FAMILY_IGNORED) {
                    return std::unexpected(Error{
                        .code = Error::Code::eQueueRequestFailed,
                        .message = "No swapchain/present queue family available on device.",
                    });
                }
                return _presentQueueFamily;
            default:
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = std::format(
                        "Unsupported QueueType value: {}",
                        static_cast<std::uint32_t>(type)
                    ),
                });
            }
        };

        auto familyResult = resolveFamilyIndex();
        if (!familyResult) {
            return std::unexpected(std::move(familyResult.error()));
        }

        const std::uint32_t familyIndex = *familyResult;
        const vk::Queue vkQueue = _device.getQueue(familyIndex, 0, _dispatcher);
        if (!vkQueue) {
            return std::unexpected(Error{
                .code = Error::Code::eQueueRequestFailed,
                .message = std::format(
                    "vk::Device::getQueue returned null handle for family {}.",
                    familyIndex
                ),
            });
        }

#ifndef NDEBUG
        const auto& debugDispatcher =
            (_dispatcher.vkSetDebugUtilsObjectNameEXT != nullptr)
                ? _dispatcher
                : _adapter->_instance->dispatcher();
        if (debugDispatcher.vkSetDebugUtilsObjectNameEXT != nullptr) {
            auto nameInfo = vk::DebugUtilsObjectNameInfoEXT(
                vk::ObjectType::eQueue,
                reinterpret_cast<std::uint64_t>(static_cast<VkQueue>(vkQueue)),
                queueTypeLabel(type),
                nullptr
            );
            const vk::Result nameResult =
                _device.setDebugUtilsObjectNameEXT(nameInfo, debugDispatcher);
            if (nameResult != vk::Result::eSuccess) {
                return std::unexpected(Error{
                    .code = Error::Code::eQueueRequestFailed,
                    .message = std::format(
                        "vk::Device::setDebugUtilsObjectNameEXT failed for queue: {}",
                        vk::to_string(nameResult)
                    ),
                });
            }
        }
#endif

        auto queue = Queue();
        queue._device      = this;
        queue._queue       = vkQueue;
        queue._type        = type;
        queue._familyIndex = familyIndex;

        return std::make_unique<Queue>(std::move(queue));
    }
}
