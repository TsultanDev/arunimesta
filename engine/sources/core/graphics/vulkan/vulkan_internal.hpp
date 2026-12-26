#pragma once

#include <atomic>
#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#endif

#include <vulkan/vulkan.h>

namespace aru::graphics::detail {
    inline constexpr uint32_t vulkanApiVersion13 = VK_API_VERSION_1_3;
    inline constexpr uint32_t vulkanApiVersion14 = VK_MAKE_API_VERSION(0u, 1u, 4u, 0u);

    struct RawApiVersion {
        uint32_t major{0u};
        uint32_t minor{0u};
        uint32_t patch{0u};
    };

    struct GlobalDispatch {
        PFN_vkGetInstanceProcAddr                  getInstanceProcAddr{};
        PFN_vkEnumerateInstanceVersion           enumerateInstanceVersion{};
        PFN_vkEnumerateInstanceExtensionProperties enumerateInstanceExtensionProperties{};
        PFN_vkEnumerateInstanceLayerProperties     enumerateInstanceLayerProperties{};
        PFN_vkCreateInstance                       createInstance{};
    };

    struct InstanceDispatch {
        PFN_vkDestroyInstance                      destroyInstance{};
        PFN_vkCreateDebugUtilsMessengerEXT         createDebugUtilsMessengerExt{};
        PFN_vkDestroyDebugUtilsMessengerEXT        destroyDebugUtilsMessengerExt{};
        PFN_vkDestroySurfaceKHR                    destroySurfaceKhr{};
#if defined(_WIN32)
        PFN_vkCreateWin32SurfaceKHR                createWin32SurfaceKhr{};
#endif
        PFN_vkEnumeratePhysicalDevices             enumeratePhysicalDevices{};
        PFN_vkGetPhysicalDeviceProperties          getPhysicalDeviceProperties{};
        PFN_vkGetPhysicalDeviceProperties2         getPhysicalDeviceProperties2{};
        PFN_vkGetPhysicalDeviceFeatures2           getPhysicalDeviceFeatures2{};
        PFN_vkGetPhysicalDeviceMemoryProperties    getPhysicalDeviceMemoryProperties{};
        PFN_vkGetPhysicalDeviceQueueFamilyProperties getPhysicalDeviceQueueFamilyProperties{};
        PFN_vkEnumerateDeviceExtensionProperties   getPhysicalDeviceExtensionProperties{};
        PFN_vkGetPhysicalDeviceSurfaceSupportKHR   getPhysicalDeviceSurfaceSupportKhr{};
        PFN_vkCreateDevice                         createDevice{};
        PFN_vkGetDeviceProcAddr                    getDeviceProcAddr{};
    };

    struct DeviceDispatch {
        PFN_vkDestroyDevice  destroyDevice{};
        PFN_vkGetDeviceQueue getDeviceQueue{};
        PFN_vkDeviceWaitIdle deviceWaitIdle{};
        PFN_vkQueueWaitIdle  queueWaitIdle{};
    };

    struct LoaderNativeState {
        GlobalDispatch dispatch{};
        uint32_t       runtimeApiVersion{VK_API_VERSION_1_0};
    };

    struct InstanceNativeState {
        VkInstance               instance{VK_NULL_HANDLE};
        InstanceDispatch         dispatch{};
        VkDebugUtilsMessengerEXT debugMessenger{VK_NULL_HANDLE};
        std::atomic<uint64_t>    validationErrorCount{0u};
        std::atomic<uint64_t>    validationWarningCount{0u};
    };

    struct DeviceNativeState {
        VkDevice         device{VK_NULL_HANDLE};
        VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
        DeviceDispatch   dispatch{};
    };

    template <typename HandleT>
    [[nodiscard]] inline uint64_t handleToUint64(HandleT handle) noexcept {
        if constexpr (std::is_pointer_v<HandleT>) {
            return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(handle));
        }
        else {
            return static_cast<uint64_t>(handle);
        }
    }

    template <typename SurfaceHandleT = VkSurfaceKHR>
    [[nodiscard]] inline SurfaceHandleT uint64ToSurface(uint64_t value) noexcept {
        if constexpr (std::is_pointer_v<SurfaceHandleT>) {
            return reinterpret_cast<SurfaceHandleT>(static_cast<uintptr_t>(value));
        }
        else {
            return static_cast<SurfaceHandleT>(value);
        }
    }

    [[nodiscard]] constexpr RawApiVersion decodeApiVersion(uint32_t rawVersion) noexcept {
        return RawApiVersion{
            .major = VK_API_VERSION_MAJOR(rawVersion),
            .minor = VK_API_VERSION_MINOR(rawVersion),
            .patch = VK_API_VERSION_PATCH(rawVersion)
        };
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadGlobalProc(PFN_vkGetInstanceProcAddr getInstanceProcAddr, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadGlobalProc requires a function pointer type");
        if (getInstanceProcAddr == nullptr || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getInstanceProcAddr(nullptr, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadInstanceProc(PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkInstance instance, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadInstanceProc requires a function pointer type");
        if (getInstanceProcAddr == nullptr || instance == VK_NULL_HANDLE || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getInstanceProcAddr(instance, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    template <typename FnPtr>
    [[nodiscard]] inline FnPtr loadDeviceProc(PFN_vkGetDeviceProcAddr getDeviceProcAddr, VkDevice device, const char* symbolName) noexcept {
        static_assert(std::is_pointer_v<FnPtr> && std::is_function_v<std::remove_pointer_t<FnPtr>>, "loadDeviceProc requires a function pointer type");
        if (getDeviceProcAddr == nullptr || device == VK_NULL_HANDLE || symbolName == nullptr) {
            return nullptr;
        }
        const PFN_vkVoidFunction proc = getDeviceProcAddr(device, symbolName);
        return (proc != nullptr) ? std::bit_cast<FnPtr>(proc) : nullptr;
    }

    [[nodiscard]] constexpr std::string_view vkResultName(VkResult result) noexcept {
        switch (result) {
            case VK_SUCCESS:
                return "VK_SUCCESS";
            case VK_NOT_READY:
                return "VK_NOT_READY";
            case VK_TIMEOUT:
                return "VK_TIMEOUT";
            case VK_EVENT_SET:
                return "VK_EVENT_SET";
            case VK_EVENT_RESET:
                return "VK_EVENT_RESET";
            case VK_INCOMPLETE:
                return "VK_INCOMPLETE";
            case VK_ERROR_OUT_OF_HOST_MEMORY:
                return "VK_ERROR_OUT_OF_HOST_MEMORY";
            case VK_ERROR_OUT_OF_DEVICE_MEMORY:
                return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
            case VK_ERROR_INITIALIZATION_FAILED:
                return "VK_ERROR_INITIALIZATION_FAILED";
            case VK_ERROR_DEVICE_LOST:
                return "VK_ERROR_DEVICE_LOST";
            case VK_ERROR_MEMORY_MAP_FAILED:
                return "VK_ERROR_MEMORY_MAP_FAILED";
            case VK_ERROR_LAYER_NOT_PRESENT:
                return "VK_ERROR_LAYER_NOT_PRESENT";
            case VK_ERROR_EXTENSION_NOT_PRESENT:
                return "VK_ERROR_EXTENSION_NOT_PRESENT";
            case VK_ERROR_FEATURE_NOT_PRESENT:
                return "VK_ERROR_FEATURE_NOT_PRESENT";
            case VK_ERROR_INCOMPATIBLE_DRIVER:
                return "VK_ERROR_INCOMPATIBLE_DRIVER";
            case VK_ERROR_TOO_MANY_OBJECTS:
                return "VK_ERROR_TOO_MANY_OBJECTS";
            case VK_ERROR_FORMAT_NOT_SUPPORTED:
                return "VK_ERROR_FORMAT_NOT_SUPPORTED";
            case VK_ERROR_FRAGMENTED_POOL:
                return "VK_ERROR_FRAGMENTED_POOL";
            case VK_ERROR_UNKNOWN:
                return "VK_ERROR_UNKNOWN";
            case VK_ERROR_SURFACE_LOST_KHR:
                return "VK_ERROR_SURFACE_LOST_KHR";
            case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
                return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
            case VK_SUBOPTIMAL_KHR:
                return "VK_SUBOPTIMAL_KHR";
            case VK_ERROR_OUT_OF_DATE_KHR:
                return "VK_ERROR_OUT_OF_DATE_KHR";
            default:
                return "VK_RESULT_OTHER";
        }
    }
}
