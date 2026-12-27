module;
#include "vulkan_internal.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module aru.core;

import :base.Types;
import :base.Owner;
import :base.Error;
import :base.Flags;
import :base.Log;
import :graphics.Types;
import :graphics.Loader;
import :graphics.Adapter;
import :graphics.Instance;

namespace aru::graphics {
    namespace {
        constexpr std::string_view validationLayerName = "VK_LAYER_KHRONOS_validation";

        struct InstanceStateGuard {
            detail::InstanceNativeState* state{nullptr};

            explicit InstanceStateGuard(detail::InstanceNativeState* rawState) noexcept
                : state{rawState} {}

            ~InstanceStateGuard() noexcept {
                if (state != nullptr) {
                    if (state->debugMessenger != VK_NULL_HANDLE && state->instance != VK_NULL_HANDLE && state->dispatch.destroyDebugUtilsMessengerExt != nullptr) {
                        state->dispatch.destroyDebugUtilsMessengerExt(state->instance, state->debugMessenger, nullptr);
                        state->debugMessenger = VK_NULL_HANDLE;
                    }
                    if (state->instance != VK_NULL_HANDLE && state->dispatch.destroyInstance != nullptr) {
                        state->dispatch.destroyInstance(state->instance, nullptr);
                        state->instance = VK_NULL_HANDLE;
                    }
                    delete state;
                    state = nullptr;
                }
            }

            InstanceStateGuard(const InstanceStateGuard&)            = delete;
            InstanceStateGuard& operator=(const InstanceStateGuard&) = delete;
            InstanceStateGuard(InstanceStateGuard&&)                 = delete;
            InstanceStateGuard& operator=(InstanceStateGuard&&)      = delete;

            void release() noexcept {
                state = nullptr;
            }
        };

        [[nodiscard]] bool hasExtension(const std::vector<VkExtensionProperties>& extensions, std::string_view name) noexcept {
            for (const VkExtensionProperties& ext : extensions) {
                if (std::string_view{ext.extensionName} == name) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool hasLayer(const std::vector<VkLayerProperties>& layers, std::string_view name) noexcept {
            for (const VkLayerProperties& layer : layers) {
                if (std::string_view{layer.layerName} == name) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] AdapterType mapAdapterType(VkPhysicalDeviceType deviceType) noexcept {
            switch (deviceType) {
                case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
                    return AdapterType::Discrete;
                case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
                    return AdapterType::Integrated;
                case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
                    return AdapterType::Virtual;
                case VK_PHYSICAL_DEVICE_TYPE_CPU:
                    return AdapterType::Cpu;
                case VK_PHYSICAL_DEVICE_TYPE_OTHER:
                default:
                    return AdapterType::Unknown;
            }
        }

        [[nodiscard]] aru::base::Flags<QueueFlag> mapQueueFlags(VkQueueFlags vkFlags) noexcept {
            aru::base::Flags<QueueFlag> flags{};
            if ((vkFlags & VK_QUEUE_GRAPHICS_BIT) != 0u) {
                flags.set(QueueFlag::Graphics);
            }
            if ((vkFlags & VK_QUEUE_COMPUTE_BIT) != 0u) {
                flags.set(QueueFlag::Compute);
            }
            if ((vkFlags & VK_QUEUE_TRANSFER_BIT) != 0u) {
                flags.set(QueueFlag::Transfer);
            }
            return flags;
        }

        VKAPI_ATTR VkBool32 VKAPI_CALL debugMessengerCallback(
            VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
            VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
            const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
            void*                                       userData
        ) noexcept {
            static_cast<void>(messageTypes);

            auto*            state   = static_cast<detail::InstanceNativeState*>(userData);
            std::string_view message = (callbackData != nullptr && callbackData->pMessage != nullptr) ? std::string_view{callbackData->pMessage} : std::string_view{"(no message)"};

            if ((messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
                if (state != nullptr) {
                    state->validationErrorCount.fetch_add(1u, std::memory_order_relaxed);
                }
                aru::base::logMessage(aru::base::LogLevel::Error, "VulkanValidation", message);
            }
            else if ((messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
                if (state != nullptr) {
                    state->validationWarningCount.fetch_add(1u, std::memory_order_relaxed);
                }
                aru::base::logMessage(aru::base::LogLevel::Warn, "VulkanValidation", message);
            }
            else if ((messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) != 0) {
                aru::base::logMessage(aru::base::LogLevel::Info, "VulkanValidation", message);
            }
            else {
                aru::base::logMessage(aru::base::LogLevel::Debug, "VulkanValidation", message);
            }

            return VK_FALSE;
        }

        [[nodiscard]] bool shouldEnableValidation(ValidationMode mode) noexcept {
            switch (mode) {
                case ValidationMode::Enabled:
                    return true;
                case ValidationMode::Disabled:
                    return false;
                case ValidationMode::Auto:
                default:
#if defined(ARU_DEBUG) && ARU_DEBUG
                    return true;
#else
                    return false;
#endif
            }
        }
    }

    Instance::Instance(LoaderOwner loadedRuntime, void* state, ApiVersion apiVersion, bool isValidationActive) noexcept
        : loader{std::move(loadedRuntime)},
          nativeState{state},
          negotiatedApiVersion{apiVersion},
          validationActive{isValidationActive} {}

    Instance::~Instance() noexcept {
        while (!devices.empty()) {
            devices.pop_back();
        }
        while (!surfaces.empty()) {
            surfaces.pop_back();
        }
        while (!adapters.empty()) {
            adapters.pop_back();
        }

        if (nativeState != nullptr) {
            auto* state = static_cast<detail::InstanceNativeState*>(nativeState);
            if (state->debugMessenger != VK_NULL_HANDLE && state->instance != VK_NULL_HANDLE && state->dispatch.destroyDebugUtilsMessengerExt != nullptr) {
                state->dispatch.destroyDebugUtilsMessengerExt(state->instance, state->debugMessenger, nullptr);
                state->debugMessenger = VK_NULL_HANDLE;
            }
            if (state->instance != VK_NULL_HANDLE && state->dispatch.destroyInstance != nullptr) {
                state->dispatch.destroyInstance(state->instance, nullptr);
                state->instance = VK_NULL_HANDLE;
            }
            delete state;
            nativeState = nullptr;
        }

        loader.reset();
    }

    aru::base::Result<InstanceOwner> Instance::create(const InstanceDesc& desc) {
        aru::base::Result<LoaderOwner> loaderResult = createLoader(desc.overrideLibraryPath);
        if (!loaderResult.has_value()) {
            return std::unexpected(loaderResult.error());
        }

        LoaderOwner loaderOwner = std::move(loaderResult.value());
        if (loaderOwner->nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan loader native state is null");
        }

        auto*            loaderState   = static_cast<detail::LoaderNativeState*>(loaderOwner->nativeState);
        const ApiVersion loaderVersion = loaderOwner->runtimeApiVersion;
        if (!loaderVersion.isAtLeast(1u, 3u)) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotSupported,
                std::string{"Vulkan runtime API version "} + loaderVersion.format() + " is below required minimum 1.3.0"
            );
        }

        const bool     useApi14           = loaderVersion.isAtLeast(1u, 4u);
        const uint32_t targetApiVersion   = useApi14 ? detail::vulkanApiVersion14 : detail::vulkanApiVersion13;
        const ApiVersion negotiatedVersion{
            .major = 1u,
            .minor = useApi14 ? 4u : 3u,
            .patch = 0u
        };

        uint32_t       extCount  = 0u;
        VkResult       extResult = loaderState->dispatch.enumerateInstanceExtensionProperties(nullptr, &extCount, nullptr);
        if (extResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumerateInstanceExtensionProperties (count) failed: "} + std::string{detail::vkResultName(extResult)},
                static_cast<int64_t>(extResult)
            );
        }

        std::vector<VkExtensionProperties> availableExtensions(extCount);
        if (extCount > 0u) {
            extResult = loaderState->dispatch.enumerateInstanceExtensionProperties(nullptr, &extCount, availableExtensions.data());
            if (extResult != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceExtensionProperties failed: "} + std::string{detail::vkResultName(extResult)},
                    static_cast<int64_t>(extResult)
                );
            }
            availableExtensions.resize(extCount);
        }

        uint32_t layerCount  = 0u;
        VkResult layerResult = loaderState->dispatch.enumerateInstanceLayerProperties(&layerCount, nullptr);
        if (layerResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumerateInstanceLayerProperties (count) failed: "} + std::string{detail::vkResultName(layerResult)},
                static_cast<int64_t>(layerResult)
            );
        }

        std::vector<VkLayerProperties> availableLayers(layerCount);
        if (layerCount > 0u) {
            layerResult = loaderState->dispatch.enumerateInstanceLayerProperties(&layerCount, availableLayers.data());
            if (layerResult != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceLayerProperties failed: "} + std::string{detail::vkResultName(layerResult)},
                    static_cast<int64_t>(layerResult)
                );
            }
            availableLayers.resize(layerCount);
        }

        std::vector<const char*> enabledExtensions{};
        std::vector<const char*> enabledLayers{};

        if (desc.enableSurfaceExtensions) {
            if (!hasExtension(availableExtensions, VK_KHR_SURFACE_EXTENSION_NAME)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Required instance extension VK_KHR_surface is not available");
            }
            enabledExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);

#if defined(_WIN32)
            if (!hasExtension(availableExtensions, VK_KHR_WIN32_SURFACE_EXTENSION_NAME)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Required instance extension VK_KHR_win32_surface is not available");
            }
            enabledExtensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif
        }

        const bool wantValidation = shouldEnableValidation(desc.validation);
        bool       enableVal      = false;
        if (wantValidation) {
            const bool layerFound = hasLayer(availableLayers, validationLayerName);
            const bool extFound   = hasExtension(availableExtensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            if (layerFound && extFound) {
                enabledLayers.push_back(validationLayerName.data());
                enabledExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
                enableVal = true;
            }
            else if (desc.requireValidation) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Vulkan validation layer or VK_EXT_debug_utils extension is not available");
            }
            else {
                aru::base::logWarn("Graphics", "Vulkan validation requested but unavailable (layer={}, debugUtils={}); continuing without validation", layerFound, extFound);
            }
        }

        InstanceStateGuard stateGuard{new detail::InstanceNativeState{}};

        VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
        debugCreateInfo.sType           = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        debugCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        debugCreateInfo.messageType     = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debugCreateInfo.pfnUserCallback = debugMessengerCallback;
        debugCreateInfo.pUserData       = stateGuard.state;

        VkApplicationInfo appInfo{};
        appInfo.sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName   = desc.applicationName.c_str();
        appInfo.applicationVersion = VK_MAKE_API_VERSION(0u, desc.applicationVersion.major, desc.applicationVersion.minor, desc.applicationVersion.patch);
        appInfo.pEngineName        = "Arunimesta";
        appInfo.engineVersion      = VK_MAKE_API_VERSION(0u, 0u, 1u, 0u);
        appInfo.apiVersion         = targetApiVersion;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pNext                   = enableVal ? static_cast<const void*>(&debugCreateInfo) : nullptr;
        createInfo.pApplicationInfo        = &appInfo;
        createInfo.enabledLayerCount       = static_cast<uint32_t>(enabledLayers.size());
        createInfo.ppEnabledLayerNames     = enabledLayers.empty() ? nullptr : enabledLayers.data();
        createInfo.enabledExtensionCount   = static_cast<uint32_t>(enabledExtensions.size());
        createInfo.ppEnabledExtensionNames = enabledExtensions.empty() ? nullptr : enabledExtensions.data();

        VkInstance     vkInstance   = VK_NULL_HANDLE;
        const VkResult createResult = loaderState->dispatch.createInstance(&createInfo, nullptr, &vkInstance);
        if (createResult != VK_SUCCESS || vkInstance == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateInstance failed: "} + std::string{detail::vkResultName(createResult)},
                static_cast<int64_t>(createResult)
            );
        }

        stateGuard.state->instance = vkInstance;

        detail::InstanceDispatch& dispatch    = stateGuard.state->dispatch;
        const auto                getProcAddr = loaderState->dispatch.getInstanceProcAddr;

        dispatch.getInstanceProcAddr                     = getProcAddr;
        dispatch.destroyInstance                         = detail::loadInstanceProc<PFN_vkDestroyInstance>(getProcAddr, vkInstance, "vkDestroyInstance");
        dispatch.createDebugUtilsMessengerExt            = detail::loadInstanceProc<PFN_vkCreateDebugUtilsMessengerEXT>(getProcAddr, vkInstance, "vkCreateDebugUtilsMessengerEXT");
        dispatch.destroyDebugUtilsMessengerExt           = detail::loadInstanceProc<PFN_vkDestroyDebugUtilsMessengerEXT>(getProcAddr, vkInstance, "vkDestroyDebugUtilsMessengerEXT");
        dispatch.destroySurfaceKhr                       = detail::loadInstanceProc<PFN_vkDestroySurfaceKHR>(getProcAddr, vkInstance, "vkDestroySurfaceKHR");
#if defined(_WIN32)
        dispatch.createWin32SurfaceKhr                   = detail::loadInstanceProc<PFN_vkCreateWin32SurfaceKHR>(getProcAddr, vkInstance, "vkCreateWin32SurfaceKHR");
#endif
        dispatch.enumeratePhysicalDevices                = detail::loadInstanceProc<PFN_vkEnumeratePhysicalDevices>(getProcAddr, vkInstance, "vkEnumeratePhysicalDevices");
        dispatch.getPhysicalDeviceProperties             = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceProperties>(getProcAddr, vkInstance, "vkGetPhysicalDeviceProperties");
        dispatch.getPhysicalDeviceProperties2            = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceProperties2>(getProcAddr, vkInstance, "vkGetPhysicalDeviceProperties2");
        dispatch.getPhysicalDeviceFeatures2              = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceFeatures2>(getProcAddr, vkInstance, "vkGetPhysicalDeviceFeatures2");
        dispatch.getPhysicalDeviceMemoryProperties       = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceMemoryProperties>(getProcAddr, vkInstance, "vkGetPhysicalDeviceMemoryProperties");
        dispatch.getPhysicalDeviceMemoryProperties2      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceMemoryProperties2>(getProcAddr, vkInstance, "vkGetPhysicalDeviceMemoryProperties2");
        dispatch.getPhysicalDeviceQueueFamilyProperties  = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(getProcAddr, vkInstance, "vkGetPhysicalDeviceQueueFamilyProperties");
        dispatch.getPhysicalDeviceExtensionProperties    = detail::loadInstanceProc<PFN_vkEnumerateDeviceExtensionProperties>(getProcAddr, vkInstance, "vkEnumerateDeviceExtensionProperties");
        dispatch.getPhysicalDeviceSurfaceSupportKhr      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(getProcAddr, vkInstance, "vkGetPhysicalDeviceSurfaceSupportKHR");
        dispatch.getPhysicalDeviceSurfaceCapabilitiesKhr = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR>(getProcAddr, vkInstance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        dispatch.getPhysicalDeviceSurfaceFormatsKhr      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceFormatsKHR>(getProcAddr, vkInstance, "vkGetPhysicalDeviceSurfaceFormatsKHR");
        dispatch.getPhysicalDeviceSurfacePresentModesKhr = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfacePresentModesKHR>(getProcAddr, vkInstance, "vkGetPhysicalDeviceSurfacePresentModesKHR");
        dispatch.createDevice                            = detail::loadInstanceProc<PFN_vkCreateDevice>(getProcAddr, vkInstance, "vkCreateDevice");
        dispatch.getDeviceProcAddr                       = detail::loadInstanceProc<PFN_vkGetDeviceProcAddr>(getProcAddr, vkInstance, "vkGetDeviceProcAddr");

        if (dispatch.getInstanceProcAddr == nullptr || dispatch.destroyInstance == nullptr || dispatch.enumeratePhysicalDevices == nullptr || dispatch.getPhysicalDeviceProperties == nullptr || dispatch.getPhysicalDeviceMemoryProperties == nullptr || dispatch.getPhysicalDeviceMemoryProperties2 == nullptr || dispatch.getPhysicalDeviceQueueFamilyProperties == nullptr || dispatch.getPhysicalDeviceExtensionProperties == nullptr || dispatch.createDevice == nullptr || dispatch.getDeviceProcAddr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required Vulkan instance dispatch functions");
        }

        if (enableVal) {
            if (dispatch.createDebugUtilsMessengerExt == nullptr || dispatch.destroyDebugUtilsMessengerExt == nullptr) {
                if (desc.requireValidation) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve VK_EXT_debug_utils messenger functions");
                }
                aru::base::logWarn("Graphics", "VK_EXT_debug_utils functions could not be resolved; continuing without validation messenger");
                enableVal = false;
            }
            else {
                const VkResult messengerResult = dispatch.createDebugUtilsMessengerExt(vkInstance, &debugCreateInfo, nullptr, &stateGuard.state->debugMessenger);
                if (messengerResult != VK_SUCCESS) {
                    if (desc.requireValidation) {
                        return aru::base::makeUnexpected(
                            aru::base::ErrorCode::GraphicsFailure,
                            std::string{"vkCreateDebugUtilsMessengerEXT failed: "} + std::string{detail::vkResultName(messengerResult)},
                            static_cast<int64_t>(messengerResult)
                        );
                    }
                    aru::base::logWarn("Graphics", "vkCreateDebugUtilsMessengerEXT failed ({}); continuing without validation messenger", detail::vkResultName(messengerResult));
                    enableVal = false;
                }
            }
        }

        uint32_t       deviceCount = 0u;
        const VkResult countResult = dispatch.enumeratePhysicalDevices(vkInstance, &deviceCount, nullptr);
        if (countResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumeratePhysicalDevices (count) failed: "} + std::string{detail::vkResultName(countResult)},
                static_cast<int64_t>(countResult)
            );
        }
        if (deviceCount == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "No Vulkan-compatible physical devices were found");
        }

        std::vector<VkPhysicalDevice> physicalDevices(deviceCount, VK_NULL_HANDLE);
        const VkResult                enumResult = dispatch.enumeratePhysicalDevices(vkInstance, &deviceCount, physicalDevices.data());
        if (enumResult != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumeratePhysicalDevices failed: "} + std::string{detail::vkResultName(enumResult)},
                static_cast<int64_t>(enumResult)
            );
        }
        physicalDevices.resize(deviceCount);

        detail::InstanceNativeState* rawState = stateGuard.state;
        InstanceOwner                instanceOwner = aru::base::adoptOwner(new Instance(
            std::move(loaderOwner),
            static_cast<void*>(rawState),
            negotiatedVersion,
            enableVal
        ));
        stateGuard.release();

        instanceOwner->adapters.reserve(physicalDevices.size());
        for (size_t i = 0u; i < physicalDevices.size(); ++i) {
            VkPhysicalDevice physicalDevice = physicalDevices[i];

            VkPhysicalDeviceProperties props{};
            dispatch.getPhysicalDeviceProperties(physicalDevice, &props);

            const detail::RawApiVersion decodedApi = detail::decodeApiVersion(props.apiVersion);
            const ApiVersion            adapterApi{
                .major = decodedApi.major,
                .minor = decodedApi.minor,
                .patch = decodedApi.patch
            };

            VkPhysicalDeviceMemoryProperties memoryProps{};
            dispatch.getPhysicalDeviceMemoryProperties(physicalDevice, &memoryProps);

            uint64_t deviceLocalBytes = 0u;
            for (uint32_t heapIndex = 0u; heapIndex < memoryProps.memoryHeapCount; ++heapIndex) {
                if ((memoryProps.memoryHeaps[heapIndex].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0u) {
                    deviceLocalBytes += static_cast<uint64_t>(memoryProps.memoryHeaps[heapIndex].size);
                }
            }

            uint32_t queueFamilyCount = 0u;
            dispatch.getPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, nullptr);
            std::vector<VkQueueFamilyProperties> vkQueueFamilies(queueFamilyCount);
            if (queueFamilyCount > 0u) {
                dispatch.getPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, vkQueueFamilies.data());
            }

            std::vector<QueueFamilyInfo> families{};
            families.reserve(vkQueueFamilies.size());

            uint32_t graphicsFamily          = aru::base::invalidIndex;
            uint32_t dedicatedComputeFamily  = aru::base::invalidIndex;
            uint32_t fallbackComputeFamily   = aru::base::invalidIndex;
            uint32_t dedicatedTransferFamily = aru::base::invalidIndex;
            uint32_t nonGfxTransferFamily    = aru::base::invalidIndex;
            uint32_t fallbackTransferFamily  = aru::base::invalidIndex;

            for (uint32_t familyIdx = 0u; familyIdx < static_cast<uint32_t>(vkQueueFamilies.size()); ++familyIdx) {
                const VkQueueFamilyProperties& vkFamily = vkQueueFamilies[familyIdx];
                const aru::base::Flags<QueueFlag> flags = mapQueueFlags(vkFamily.queueFlags);

                families.push_back(QueueFamilyInfo{
                    .familyIndex = familyIdx,
                    .queueCount  = vkFamily.queueCount,
                    .flags       = flags
                });

                if (vkFamily.queueCount == 0u) {
                    continue;
                }

                const bool hasGraphics = flags.has(QueueFlag::Graphics);
                const bool hasCompute  = flags.has(QueueFlag::Compute);
                const bool hasTransfer = flags.has(QueueFlag::Transfer);

                if (hasGraphics && graphicsFamily == aru::base::invalidIndex) {
                    graphicsFamily = familyIdx;
                }
                if (hasCompute) {
                    if (!hasGraphics && dedicatedComputeFamily == aru::base::invalidIndex) {
                        dedicatedComputeFamily = familyIdx;
                    }
                    if (fallbackComputeFamily == aru::base::invalidIndex) {
                        fallbackComputeFamily = familyIdx;
                    }
                }
                if (hasTransfer) {
                    if (!hasGraphics && !hasCompute && dedicatedTransferFamily == aru::base::invalidIndex) {
                        dedicatedTransferFamily = familyIdx;
                    }
                    if (!hasGraphics && nonGfxTransferFamily == aru::base::invalidIndex) {
                        nonGfxTransferFamily = familyIdx;
                    }
                    if (fallbackTransferFamily == aru::base::invalidIndex) {
                        fallbackTransferFamily = familyIdx;
                    }
                }
            }

            uint32_t computeFamily = (dedicatedComputeFamily != aru::base::invalidIndex) ? dedicatedComputeFamily : fallbackComputeFamily;
            if (computeFamily == aru::base::invalidIndex) {
                computeFamily = graphicsFamily;
            }

            uint32_t transferFamily = aru::base::invalidIndex;
            if (dedicatedTransferFamily != aru::base::invalidIndex) {
                transferFamily = dedicatedTransferFamily;
            }
            else if (nonGfxTransferFamily != aru::base::invalidIndex) {
                transferFamily = nonGfxTransferFamily;
            }
            else if (fallbackTransferFamily != aru::base::invalidIndex) {
                transferFamily = fallbackTransferFamily;
            }
            else {
                transferFamily = computeFamily;
            }

            aru::base::Flags<FeatureFlag> supportedFeatures{};

            uint32_t devExtCount = 0u;
            if (dispatch.getPhysicalDeviceExtensionProperties(physicalDevice, nullptr, &devExtCount, nullptr) == VK_SUCCESS && devExtCount > 0u) {
                std::vector<VkExtensionProperties> devExtensions(devExtCount);
                if (dispatch.getPhysicalDeviceExtensionProperties(physicalDevice, nullptr, &devExtCount, devExtensions.data()) == VK_SUCCESS) {
                    devExtensions.resize(devExtCount);
                    if (hasExtension(devExtensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
                        supportedFeatures.set(FeatureFlag::Swapchain);
                    }
                }
            }

            if (adapterApi.isAtLeast(1u, 2u) && dispatch.getPhysicalDeviceFeatures2 != nullptr) {
                VkPhysicalDeviceVulkan13Features vulkan13{};
                vulkan13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

                VkPhysicalDeviceVulkan12Features vulkan12{};
                vulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
                if (adapterApi.isAtLeast(1u, 3u)) {
                    vulkan12.pNext = &vulkan13;
                }

                VkPhysicalDeviceFeatures2 features2{};
                features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
                features2.pNext = &vulkan12;

                dispatch.getPhysicalDeviceFeatures2(physicalDevice, &features2);

                if (vulkan12.timelineSemaphore == VK_TRUE) {
                    supportedFeatures.set(FeatureFlag::TimelineSemaphore);
                }
                if (vulkan12.bufferDeviceAddress == VK_TRUE) {
                    supportedFeatures.set(FeatureFlag::BufferDeviceAddress);
                }
                if (vulkan12.descriptorIndexing == VK_TRUE) {
                    supportedFeatures.set(FeatureFlag::DescriptorIndexing);
                }
                if (adapterApi.isAtLeast(1u, 3u)) {
                    if (vulkan13.dynamicRendering == VK_TRUE) {
                        supportedFeatures.set(FeatureFlag::DynamicRendering);
                    }
                    if (vulkan13.synchronization2 == VK_TRUE) {
                        supportedFeatures.set(FeatureFlag::Synchronization2);
                    }
                }
            }

            if (adapterApi.isAtLeast(1u, 4u) && negotiatedVersion.isAtLeast(1u, 4u)) {
                supportedFeatures.set(FeatureFlag::Api14);
            }

            AdapterInfo adapterInfo{
                .adapterIndex              = static_cast<uint32_t>(i),
                .name                      = std::string{props.deviceName},
                .vendorId                  = props.vendorID,
                .deviceId                  = props.deviceID,
                .type                      = mapAdapterType(props.deviceType),
                .apiVersion                = adapterApi,
                .dedicatedVideoMemoryBytes = deviceLocalBytes,
                .supportedFeatures         = supportedFeatures,
                .graphicsQueueFamily       = graphicsFamily,
                .computeQueueFamily        = computeFamily,
                .transferQueueFamily       = transferFamily
            };

            instanceOwner->adapters.push_back(aru::base::adoptOwner(new Adapter(
                static_cast<void*>(physicalDevice),
                static_cast<void*>(rawState),
                std::move(adapterInfo),
                std::move(families)
            )));
        }

        return instanceOwner;
    }

    aru::base::Result<InstanceOwner> createInstance(const InstanceDesc& desc) {
        return Instance::create(desc);
    }

    handle::Instance::Instance(aru::graphics::Instance& target) noexcept
        : baseInstance{target} {}

    ApiVersion handle::Instance::apiVersion() const noexcept {
        return baseInstance.negotiatedApiVersion;
    }

    bool handle::Instance::isValidationActive() const noexcept {
        return baseInstance.validationActive;
    }

    uint64_t handle::Instance::validationErrorCount() const noexcept {
        if (baseInstance.nativeState == nullptr) {
            return 0u;
        }
        auto* state = static_cast<detail::InstanceNativeState*>(baseInstance.nativeState);
        return state->validationErrorCount.load(std::memory_order_relaxed);
    }

    uint64_t handle::Instance::validationWarningCount() const noexcept {
        if (baseInstance.nativeState == nullptr) {
            return 0u;
        }
        auto* state = static_cast<detail::InstanceNativeState*>(baseInstance.nativeState);
        return state->validationWarningCount.load(std::memory_order_relaxed);
    }
}
