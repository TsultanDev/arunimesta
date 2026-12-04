module;

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vulkan/vulkan.hpp>

module renaru;

import :instance;
import :surface;
import :adapter;

static std::uint32_t scorePhysicalDeviceType(const vk::PhysicalDeviceType type) noexcept
{
    switch (type) {
    case vk::PhysicalDeviceType::eDiscreteGpu:
        return 400;
    case vk::PhysicalDeviceType::eIntegratedGpu:
        return 300;
    case vk::PhysicalDeviceType::eVirtualGpu:
        return 200;
    case vk::PhysicalDeviceType::eCpu:
        return 100;
    default:
        return 10;
    }
}

static bool hasDeviceExtension(
    const std::vector<vk::ExtensionProperties>& extensions,
    const std::string_view required
) noexcept
{
    return std::ranges::any_of(extensions, [&](const vk::ExtensionProperties& ext) {
        return std::string_view(ext.extensionName.data()) == required;
    });
}

namespace renaru
{
    Adapter::Adapter() = default;

    Adapter::~Adapter()
    {
        _instance       = nullptr;
        _surface        = nullptr;
        _physicalDevice = VK_NULL_HANDLE;
        _deviceVersion  = 0;
        _supportSurface = false;
    }

    Adapter::Adapter(Adapter&& other) noexcept
    {
        _instance              = other._instance;
        _surface               = other._surface;
        _physicalDevice        = other._physicalDevice;
        _deviceName            = std::move(other._deviceName);
        _deviceVersion         = other._deviceVersion;
        _queueFamilyProperties = std::move(other._queueFamilyProperties);
        _supportSurface        = other._supportSurface;

        other._instance       = nullptr;
        other._surface        = nullptr;
        other._physicalDevice = VK_NULL_HANDLE;
        other._deviceVersion  = 0;
        other._supportSurface = false;
    }

    Adapter& Adapter::operator=(Adapter&& other) noexcept
    {
        if (this != &other) {
            _instance              = other._instance;
            _surface               = other._surface;
            _physicalDevice        = other._physicalDevice;
            _deviceName            = std::move(other._deviceName);
            _deviceVersion         = other._deviceVersion;
            _queueFamilyProperties = std::move(other._queueFamilyProperties);
            _supportSurface        = other._supportSurface;

            other._instance       = nullptr;
            other._surface        = nullptr;
            other._physicalDevice = VK_NULL_HANDLE;
            other._deviceVersion  = 0;
            other._supportSurface = false;
        }
        return *this;
    }

    vk::PhysicalDevice Adapter::native() const noexcept
    {
        return _physicalDevice;
    }

    const std::string& Adapter::deviceName() const noexcept
    {
        return _deviceName;
    }

    std::uint32_t Adapter::deviceVersion() const noexcept
    {
        return _deviceVersion;
    }

    const std::vector<vk::QueueFamilyProperties>& Adapter::queueFamilyProperties() const noexcept
    {
        return _queueFamilyProperties;
    }

    bool Adapter::supportSurface() const noexcept
    {
        return _supportSurface;
    }

    Instance::Result<Adapter> Instance::requestAdapter(const Handle<Surface>* pSurface)
    {
        Surface* surfacePtr = (pSurface != nullptr) ? pSurface->get() : nullptr;

        const auto validate = [&]() -> std::expected<void, Error> {
            if (!_instance) {
                return std::unexpected(Error{
                    .code = Error::Code::eAdapterNotFound,
                    .message = "Vulkan instance handle is null.",
                });
            }
            if (_dispatcher.vkEnumeratePhysicalDevices == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eAdapterNotFound,
                    .message = "vkEnumeratePhysicalDevices function pointer is not loaded.",
                });
            }
            if (pSurface != nullptr) {
                if (surfacePtr == nullptr || !surfacePtr->_surface) {
                    return std::unexpected(Error{
                        .code = Error::Code::eAdapterNotFound,
                        .message = "Provided Vulkan surface handle is null.",
                    });
                }
                if (_dispatcher.vkGetPhysicalDeviceSurfaceSupportKHR == nullptr ||
                    _dispatcher.vkGetPhysicalDeviceSurfaceFormatsKHR == nullptr ||
                    _dispatcher.vkGetPhysicalDeviceSurfacePresentModesKHR == nullptr) {
                    return std::unexpected(Error{
                        .code = Error::Code::eAdapterNotFound,
                        .message = "Vulkan surface query function pointers are not loaded.",
                    });
                }
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        auto [enumResult, physicalDevices] = _instance.enumeratePhysicalDevices(_dispatcher);
        if (enumResult != vk::Result::eSuccess) {
            return std::unexpected(Error{
                .code = Error::Code::eAdapterNotFound,
                .message = std::format(
                    "vk::Instance::enumeratePhysicalDevices failed: {}",
                    vk::to_string(enumResult)
                ),
            });
        }

        if (physicalDevices.empty()) {
            return std::unexpected(Error{
                .code = Error::Code::eAdapterNotFound,
                .message = "No Vulkan physical devices found.",
            });
        }

        const auto checkSurfaceSupport =
            [&](const vk::PhysicalDevice device,
                const std::vector<vk::QueueFamilyProperties>& families) -> bool {
                if (surfacePtr == nullptr) {
                    return false;
                }

                auto [extResult, extensions] =
                    device.enumerateDeviceExtensionProperties(nullptr, _dispatcher);
                if (extResult != vk::Result::eSuccess ||
                    !hasDeviceExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
                    return false;
                }

                auto [formatResult, formats] =
                    device.getSurfaceFormatsKHR(surfacePtr->_surface, _dispatcher);
                if (formatResult != vk::Result::eSuccess || formats.empty()) {
                    return false;
                }

                auto [modeResult, presentModes] =
                    device.getSurfacePresentModesKHR(surfacePtr->_surface, _dispatcher);
                if (modeResult != vk::Result::eSuccess || presentModes.empty()) {
                    return false;
                }

                for (std::uint32_t index = 0; index < static_cast<std::uint32_t>(families.size()); ++index) {
                    if (families[index].queueCount == 0) {
                        continue;
                    }
                    auto [presentResult, supported] =
                        device.getSurfaceSupportKHR(index, surfacePtr->_surface, _dispatcher);
                    if (presentResult == vk::Result::eSuccess && supported == VK_TRUE) {
                        return true;
                    }
                }

                return false;
            };

        const auto hasGraphicsQueue =
            [](const std::vector<vk::QueueFamilyProperties>& families) noexcept -> bool {
                return std::ranges::any_of(families, [](const vk::QueueFamilyProperties& family) {
                    return family.queueCount > 0 &&
                        static_cast<bool>(family.queueFlags & vk::QueueFlagBits::eGraphics);
                });
            };

        struct Candidate
        {
            vk::PhysicalDevice                     device              = VK_NULL_HANDLE;
            std::vector<vk::QueueFamilyProperties> queueFamilyProps    = {};
            bool                                   supportSurface      = false;
            std::uint32_t                          score               = 0;
        };

        std::optional<Candidate> bestCandidate;

        for (const vk::PhysicalDevice device : physicalDevices) {
            auto families = device.getQueueFamilyProperties(_dispatcher);
            if (!hasGraphicsQueue(families)) {
                continue;
            }

            const bool supportsSurface = checkSurfaceSupport(device, families);
            if (surfacePtr != nullptr && !supportsSurface) {
                continue;
            }

            const auto properties = device.getProperties(_dispatcher);
            const std::uint32_t score = scorePhysicalDeviceType(properties.deviceType);

            if (!bestCandidate.has_value() || score > bestCandidate->score) {
                bestCandidate = Candidate{
                    .device           = device,
                    .queueFamilyProps = std::move(families),
                    .supportSurface   = supportsSurface,
                    .score            = score,
                };
            }
        }

        if (!bestCandidate.has_value()) {
            return std::unexpected(Error{
                .code = Error::Code::eAdapterNotFound,
                .message = "No suitable Vulkan physical device found.",
            });
        }

        const auto properties = bestCandidate->device.getProperties(_dispatcher);

        auto adapter = Adapter();
        adapter._instance              = this;
        adapter._surface               = surfacePtr;
        adapter._physicalDevice        = bestCandidate->device;
        adapter._deviceName            = properties.deviceName.data();
        adapter._deviceVersion         = properties.apiVersion;
        adapter._queueFamilyProperties = std::move(bestCandidate->queueFamilyProps);
        adapter._supportSurface        = bestCandidate->supportSurface;

        return std::make_unique<Adapter>(std::move(adapter));
    }
}
