module;

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <vulkan/vulkan.hpp>

module renaru;

import :instance;
import :surface;
import :adapter;
import :device;

static void destroyDeviceState(
    vk::Device& device,
    const vk::detail::DispatchLoaderDynamic& dispatcher
) noexcept
{
    if (device && dispatcher.vkDestroyDevice != nullptr) {
        device.destroy(nullptr, dispatcher);
        device = VK_NULL_HANDLE;
    }
}

namespace renaru
{
    Device::Device() = default;

    Device::~Device()
    {
        destroyDeviceState(_device, _dispatcher);
        _adapter             = nullptr;
        _dispatcher          = {};
        _graphicsQueueFamily = VK_QUEUE_FAMILY_IGNORED;
        _presentQueueFamily  = VK_QUEUE_FAMILY_IGNORED;
    }

    Device::Device(Device&& other) noexcept
    {
        _adapter             = other._adapter;
        _device              = other._device;
        _dispatcher          = other._dispatcher;
        _graphicsQueueFamily = other._graphicsQueueFamily;
        _presentQueueFamily  = other._presentQueueFamily;

        other._adapter             = nullptr;
        other._device              = VK_NULL_HANDLE;
        other._dispatcher          = {};
        other._graphicsQueueFamily = VK_QUEUE_FAMILY_IGNORED;
        other._presentQueueFamily  = VK_QUEUE_FAMILY_IGNORED;
    }

    Device& Device::operator=(Device&& other) noexcept
    {
        if (this != &other) {
            destroyDeviceState(_device, _dispatcher);

            _adapter             = other._adapter;
            _device              = other._device;
            _dispatcher          = other._dispatcher;
            _graphicsQueueFamily = other._graphicsQueueFamily;
            _presentQueueFamily  = other._presentQueueFamily;

            other._adapter             = nullptr;
            other._device              = VK_NULL_HANDLE;
            other._dispatcher          = {};
            other._graphicsQueueFamily = VK_QUEUE_FAMILY_IGNORED;
            other._presentQueueFamily  = VK_QUEUE_FAMILY_IGNORED;
        }
        return *this;
    }

    vk::Device Device::native() const noexcept
    {
        return _device;
    }

    const vk::detail::DispatchLoaderDynamic& Device::dispatcher() const noexcept
    {
        return _dispatcher;
    }

    Adapter::Result<Device> Adapter::createDevice()
    {
        const auto validate = [&]() -> std::expected<void, Error> {
            if (_instance == nullptr || !_instance->_instance) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "Vulkan instance handle is null.",
                });
            }
            if (!_physicalDevice) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "Vulkan physical device handle is null.",
                });
            }
            if (_queueFamilyProperties.empty()) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "Physical device has no queue families.",
                });
            }
            if (_instance->_dispatcher.vkCreateDevice == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "vkCreateDevice function pointer is not loaded.",
                });
            }
            if (_supportSurface && (_surface == nullptr || !_surface->_surface)) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "Surface handle is null for surface-enabled adapter.",
                });
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        const auto& instanceDispatcher = _instance->_dispatcher;

        struct SelectedQueueFamilies
        {
            std::uint32_t              graphics      = VK_QUEUE_FAMILY_IGNORED;
            std::uint32_t              present       = VK_QUEUE_FAMILY_IGNORED;
            std::vector<std::uint32_t> uniqueIndices = {};
        };

        const auto selectQueueFamilyIndices = [&]() -> std::expected<SelectedQueueFamilies, Error> {
            std::optional<std::uint32_t> graphicsIndex;
            std::optional<std::uint32_t> presentIndex;

            for (std::uint32_t index = 0;
                 index < static_cast<std::uint32_t>(_queueFamilyProperties.size());
                 ++index) {
                const auto& family = _queueFamilyProperties[index];
                if (family.queueCount == 0) {
                    continue;
                }

                const bool supportsGraphics =
                    static_cast<bool>(family.queueFlags & vk::QueueFlagBits::eGraphics);
                bool supportsPresent = false;

                if (_supportSurface && _surface != nullptr) {
                    auto [presentResult, supported] = _physicalDevice.getSurfaceSupportKHR(
                        index,
                        _surface->_surface,
                        instanceDispatcher
                    );
                    if (presentResult == vk::Result::eSuccess && supported == VK_TRUE) {
                        supportsPresent = true;
                    }
                }

                if (supportsGraphics && (!_supportSurface || supportsPresent)) {
                    return SelectedQueueFamilies{
                        .graphics      = index,
                        .present       = _supportSurface ? index : VK_QUEUE_FAMILY_IGNORED,
                        .uniqueIndices = { index },
                    };
                }

                if (supportsGraphics && !graphicsIndex.has_value()) {
                    graphicsIndex = index;
                }
                if (supportsPresent && !presentIndex.has_value()) {
                    presentIndex = index;
                }
            }

            if (!graphicsIndex.has_value()) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = "No graphics queue family available on adapter.",
                });
            }

            if (_supportSurface) {
                if (!presentIndex.has_value()) {
                    return std::unexpected(Error{
                        .code = Error::Code::eDeviceCreationFailed,
                        .message = "No present queue family available on adapter.",
                    });
                }
                if (*graphicsIndex != *presentIndex) {
                    return SelectedQueueFamilies{
                        .graphics      = *graphicsIndex,
                        .present       = *presentIndex,
                        .uniqueIndices = { *graphicsIndex, *presentIndex },
                    };
                }
                return SelectedQueueFamilies{
                    .graphics      = *graphicsIndex,
                    .present       = *presentIndex,
                    .uniqueIndices = { *graphicsIndex },
                };
            }

            return SelectedQueueFamilies{
                .graphics      = *graphicsIndex,
                .present       = VK_QUEUE_FAMILY_IGNORED,
                .uniqueIndices = { *graphicsIndex },
            };
        };

        auto queueFamiliesResult = selectQueueFamilyIndices();
        if (!queueFamiliesResult) {
            return std::unexpected(std::move(queueFamiliesResult.error()));
        }

        const float queuePriority = 1.0f;
        std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
        queueCreateInfos.reserve(queueFamiliesResult->uniqueIndices.size());
        for (const std::uint32_t familyIndex : queueFamiliesResult->uniqueIndices) {
            queueCreateInfos.push_back(vk::DeviceQueueCreateInfo(
                {},
                familyIndex,
                1,
                &queuePriority,
                nullptr
            ));
        }

        auto [extResult, availableExtensions] =
            _physicalDevice.enumerateDeviceExtensionProperties(nullptr, instanceDispatcher);
        if (extResult != vk::Result::eSuccess) {
            return std::unexpected(Error{
                .code = Error::Code::eDeviceCreationFailed,
                .message = std::format(
                    "vk::PhysicalDevice::enumerateDeviceExtensionProperties failed: {}",
                    vk::to_string(extResult)
                ),
            });
        }

        const auto isExtensionAvailable = [&](const std::string_view required) noexcept {
            return std::ranges::any_of(availableExtensions, [&](const vk::ExtensionProperties& ext) {
                return std::string_view(ext.extensionName.data()) == required;
            });
        };

        std::vector<const char*> requiredExtensions;
        if (_supportSurface) {
            requiredExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        }

        std::vector<const char*> enabledExtensions;
        enabledExtensions.reserve(requiredExtensions.size());
        for (const char* required : requiredExtensions) {
            if (!isExtensionAvailable(required)) {
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = std::format("Required Vulkan device extension not available: {}", required),
                });
            }
            enabledExtensions.push_back(required);
        }

        auto deviceFeatures = vk::PhysicalDeviceFeatures();

        auto createInfo = vk::DeviceCreateInfo(
            {},
            queueCreateInfos,
            {},
            enabledExtensions,
            &deviceFeatures,
            nullptr
        );

        auto [createResult, vkDevice] =
            _physicalDevice.createDevice(createInfo, nullptr, instanceDispatcher);
        if (createResult != vk::Result::eSuccess || !vkDevice) {
            return std::unexpected(Error{
                .code = Error::Code::eDeviceCreationFailed,
                .message = std::format(
                    "vk::PhysicalDevice::createDevice failed: {}",
                    vk::to_string(createResult)
                ),
            });
        }

        vk::detail::DispatchLoaderDynamic deviceDispatcher = instanceDispatcher;
        deviceDispatcher.init(vkDevice);

#ifndef NDEBUG
        const auto& debugDispatcher =
            (deviceDispatcher.vkSetDebugUtilsObjectNameEXT != nullptr)
                ? deviceDispatcher
                : instanceDispatcher;
        if (debugDispatcher.vkSetDebugUtilsObjectNameEXT != nullptr) {
            auto nameInfo = vk::DebugUtilsObjectNameInfoEXT(
                vk::ObjectType::eDevice,
                reinterpret_cast<std::uint64_t>(static_cast<VkDevice>(vkDevice)),
                "Main Device",
                nullptr
            );
            const vk::Result nameResult =
                vkDevice.setDebugUtilsObjectNameEXT(nameInfo, debugDispatcher);
            if (nameResult != vk::Result::eSuccess) {
                vkDevice.destroy(nullptr, deviceDispatcher);
                return std::unexpected(Error{
                    .code = Error::Code::eDeviceCreationFailed,
                    .message = std::format(
                        "vk::Device::setDebugUtilsObjectNameEXT failed: {}",
                        vk::to_string(nameResult)
                    ),
                });
            }
        }
#endif

        auto device = Device();
        device._adapter             = this;
        device._device              = vkDevice;
        device._dispatcher          = deviceDispatcher;
        device._graphicsQueueFamily = queueFamiliesResult->graphics;
        device._presentQueueFamily  = queueFamiliesResult->present;

        return std::make_unique<Device>(std::move(device));
    }
}
