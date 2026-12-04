module;

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vulkan/vulkan.hpp>

module renaru;

import :instance;

static std::expected<PFN_vkGetInstanceProcAddr, renaru::Error> loadGetInstanceProcAddr()
{
    static vk::detail::DynamicLoader loader{};
    if (!loader.success()) {
        return std::unexpected(renaru::Error{
            .code = renaru::Error::Code::eDynamicLoaderFailed,
            .message = "Failed to load vulkan-1.dll.",
        });
    }

    const auto procAddr =
        loader.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
    if (procAddr == nullptr) {
        return std::unexpected(renaru::Error{
            .code = renaru::Error::Code::eDynamicLoaderFailed,
            .message = "Failed to resolve vkGetInstanceProcAddr.",
        });
    }

    return procAddr;
}

#ifndef NDEBUG
static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
    vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
    vk::DebugUtilsMessageTypeFlagsEXT types,
    const vk::DebugUtilsMessengerCallbackDataEXT* pData,
    void* pUserData
)
{
    (void)severity;
    (void)types;
    (void)pUserData;
    if (pData != nullptr && pData->pMessage != nullptr) {
        std::println("Renaru [Vulkan]: {}", pData->pMessage);
    }
    return VK_FALSE;
}
#endif

static void destroyInstanceState(
    vk::Instance& instance,
    const vk::detail::DispatchLoaderDynamic& dispatcher
#ifndef NDEBUG
    , vk::DebugUtilsMessengerEXT& messenger
#endif
) noexcept
{
#ifndef NDEBUG
    if (messenger && instance) {
        instance.destroyDebugUtilsMessengerEXT(messenger, nullptr, dispatcher);
        messenger = VK_NULL_HANDLE;
    }
#endif
    if (instance) {
        instance.destroy(nullptr, dispatcher);
        instance = VK_NULL_HANDLE;
    }
}

namespace renaru
{
    Instance::Instance() = default;

    Instance::~Instance()
    {
        destroyInstanceState(
            _instance,
            _dispatcher
#ifndef NDEBUG
            , _messenger
#endif
        );
    }

    Instance::Instance(Instance&& other) noexcept
    {
        _instance   = other._instance;
        _dispatcher = other._dispatcher;
        _apiVersion = other._apiVersion;
#ifndef NDEBUG
        _messenger  = other._messenger;
        other._messenger = VK_NULL_HANDLE;
#endif
        other._instance   = VK_NULL_HANDLE;
        other._dispatcher = {};
        other._apiVersion = VK_API_VERSION_1_0;
    }

    Instance& Instance::operator=(Instance&& other) noexcept
    {
        if (this != &other) {
            destroyInstanceState(
                _instance,
                _dispatcher
#ifndef NDEBUG
                , _messenger
#endif
            );

            _instance   = other._instance;
            _dispatcher = other._dispatcher;
            _apiVersion = other._apiVersion;
#ifndef NDEBUG
            _messenger  = other._messenger;
            other._messenger = VK_NULL_HANDLE;
#endif
            other._instance   = VK_NULL_HANDLE;
            other._dispatcher = {};
            other._apiVersion = VK_API_VERSION_1_0;
        }
        return *this;
    }

    Instance::Result<Instance> Instance::create(std::string_view name, std::uint32_t version)
    {
        const auto validate = [&]() -> std::expected<void, Error> {
            if (name.empty()) {
                return std::unexpected(Error{
                    .code = Error::Code::eInstanceCreationFailed,
                    .message = "Application name must not be empty.",
                });
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        auto procAddrResult = loadGetInstanceProcAddr();
        if (!procAddrResult) {
            return std::unexpected(std::move(procAddrResult.error()));
        }

        vk::detail::DispatchLoaderDynamic dispatcher{};
        dispatcher.init(*procAddrResult);

        std::uint32_t apiVersion = VK_API_VERSION_1_0;
        if (dispatcher.vkEnumerateInstanceVersion != nullptr) {
            const vk::Result versionResult = vk::enumerateInstanceVersion(&apiVersion, dispatcher);
            if (versionResult != vk::Result::eSuccess) {
                return std::unexpected(Error{
                    .code = Error::Code::eApiVersionQueryFailed,
                    .message = std::format(
                        "vk::enumerateInstanceVersion failed: {}",
                        vk::to_string(versionResult)
                    ),
                });
            }
        }

        auto [extResult, availableExtensions] =
            vk::enumerateInstanceExtensionProperties(nullptr, dispatcher);
        if (extResult != vk::Result::eSuccess) {
            return std::unexpected(Error{
                .code = Error::Code::eInstanceCreationFailed,
                .message = std::format(
                    "vk::enumerateInstanceExtensionProperties failed: {}",
                    vk::to_string(extResult)
                ),
            });
        }

        auto [layerResult, availableLayers] =
            vk::enumerateInstanceLayerProperties(dispatcher);
        if (layerResult != vk::Result::eSuccess) {
            return std::unexpected(Error{
                .code = Error::Code::eInstanceCreationFailed,
                .message = std::format(
                    "vk::enumerateInstanceLayerProperties failed: {}",
                    vk::to_string(layerResult)
                ),
            });
        }

        const auto isExtensionAvailable = [&](std::string_view required) noexcept {
            return std::ranges::any_of(availableExtensions, [&](const vk::ExtensionProperties& ext) {
                return std::string_view(ext.extensionName.data()) == required;
            });
        };

        const auto isLayerAvailable = [&](std::string_view required) noexcept {
            return std::ranges::any_of(availableLayers, [&](const vk::LayerProperties& layer) {
                return std::string_view(layer.layerName.data()) == required;
            });
        };

        const std::vector<const char*> requiredExtensions = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
        };

        std::vector<const char*> enabledExtensions;
        enabledExtensions.reserve(requiredExtensions.size() + 1);
        for (const char* required : requiredExtensions) {
            if (!isExtensionAvailable(required)) {
                return std::unexpected(Error{
                    .code = Error::Code::eInstanceCreationFailed,
                    .message = std::format("Required Vulkan extension not available: {}", required),
                });
            }
            enabledExtensions.push_back(required);
        }

        std::vector<const char*> enabledLayers;
#ifndef NDEBUG
        constexpr auto kDebugUtilsExtension = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;

        const bool debugUtilsEnabled = isExtensionAvailable(kDebugUtilsExtension);
        if (debugUtilsEnabled) {
            enabledExtensions.push_back(kDebugUtilsExtension);
        }

        if (constexpr auto kValidationLayer     = "VK_LAYER_KHRONOS_validation"; isLayerAvailable(kValidationLayer)) {
            enabledLayers.push_back(kValidationLayer);
        }
#else
        (void)isLayerAvailable;
#endif

        const std::string appName(name);
        auto appInfo = vk::ApplicationInfo(
            appName.c_str(),
            version,
            ARUNIMESTA_NAME,
            VK_MAKE_API_VERSION(
                0,
                ARUNIMESTA_VERSION_MAJOR,
                ARUNIMESTA_VERSION_MINOR,
                ARUNIMESTA_VERSION_PATCH
            ),
            apiVersion,
            nullptr
        );

#ifndef NDEBUG
        auto debugInfo = vk::DebugUtilsMessengerCreateInfoEXT(
            {},
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                vk::DebugUtilsMessageSeverityFlagBitsEXT::eError,
            vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
                vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
                vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
            &debugCallback,
            nullptr,
            nullptr
        );
#endif

        auto createInfo = vk::InstanceCreateInfo(
            {},
            &appInfo,
            enabledLayers,
            enabledExtensions,
#ifndef NDEBUG
            debugUtilsEnabled ? static_cast<const void*>(&debugInfo) : nullptr
#else
            nullptr
#endif
        );

        auto [createResult, vkInstance] =
            vk::createInstance(createInfo, nullptr, dispatcher);
        if (createResult != vk::Result::eSuccess) {
            return std::unexpected(Error{
                .code = Error::Code::eInstanceCreationFailed,
                .message = std::format(
                    "vk::createInstance failed: {}",
                    vk::to_string(createResult)
                ),
            });
        }

        dispatcher.init(vkInstance);

#ifndef NDEBUG
        vk::DebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
        if (debugUtilsEnabled) {
            auto [debugResult, createdMessenger] =
                vkInstance.createDebugUtilsMessengerEXT(debugInfo, nullptr, dispatcher);
            if (debugResult != vk::Result::eSuccess) {
                vkInstance.destroy(nullptr, dispatcher);
                return std::unexpected(Error{
                    .code = Error::Code::eInstanceCreationFailed,
                    .message = std::format(
                        "vk::Instance::createDebugUtilsMessengerEXT failed: {}",
                        vk::to_string(debugResult)
                    ),
                });
            }
            messenger = createdMessenger;
        }
#endif

        auto instance = Instance();
        instance._instance   = vkInstance;
        instance._dispatcher = dispatcher;
        instance._apiVersion = apiVersion;
#ifndef NDEBUG
        instance._messenger  = messenger;
#endif

        return std::make_unique<Instance>(std::move(instance));
    }

    vk::Instance Instance::native() const noexcept
    {
        return _instance;
    }

    const vk::detail::DispatchLoaderDynamic& Instance::dispatcher() const noexcept
    {
        return _dispatcher;
    }

    std::uint32_t Instance::apiVersion() const noexcept
    {
        return _apiVersion;
    }
}
