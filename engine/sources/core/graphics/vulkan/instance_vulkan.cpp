module;
#include "vulkan_internal.hpp"

#include <algorithm>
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
import :base.Handle;
import :base.Error;
import :base.Flags;
import :base.Log;
import :graphics.Types;
import :graphics.Loader;
import :graphics.Surface;
import :graphics.Adapter;
import :graphics.Device;
import :graphics.Instance;

namespace aru::graphics {
    namespace {
        constexpr auto validation_layer_name = std::string_view{"VK_LAYER_KHRONOS_validation"};

        struct InstanceStateGuard {
            detail::InstanceNativeState* state{nullptr};

            explicit InstanceStateGuard(detail::InstanceNativeState* raw_state) noexcept
                : state{raw_state} {}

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

            InstanceStateGuard(const InstanceStateGuard&)            = delete("RAII guard is pinned");
            InstanceStateGuard& operator=(const InstanceStateGuard&) = delete("RAII guard is pinned");
            InstanceStateGuard(InstanceStateGuard&&)                 = delete("RAII guard is pinned");
            InstanceStateGuard& operator=(InstanceStateGuard&&)      = delete("RAII guard is pinned");

            void release() noexcept {
                state = nullptr;
            }
        };

        [[nodiscard]] bool hasExtension(const std::vector<VkExtensionProperties>& extensions, std::string_view name) noexcept {
            for (const auto& ext : extensions) {
                if (std::string_view{ext.extensionName} == name) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool hasLayer(const std::vector<VkLayerProperties>& layers, std::string_view name) noexcept {
            for (const auto& layer : layers) {
                if (std::string_view{layer.layerName} == name) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] AdapterType mapAdapterType(VkPhysicalDeviceType device_type) noexcept {
            switch (device_type) {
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

        [[nodiscard]] aru::base::Flags<QueueFlag> mapQueueFlags(VkQueueFlags vk_flags) noexcept {
            auto flags = aru::base::Flags<QueueFlag>{};
            if ((vk_flags & VK_QUEUE_GRAPHICS_BIT) != 0u) {
                flags.set(QueueFlag::Graphics);
            }
            if ((vk_flags & VK_QUEUE_COMPUTE_BIT) != 0u) {
                flags.set(QueueFlag::Compute);
            }
            if ((vk_flags & VK_QUEUE_TRANSFER_BIT) != 0u) {
                flags.set(QueueFlag::Transfer);
            }
            return flags;
        }

        VKAPI_ATTR VkBool32 VKAPI_CALL debugMessengerCallback(
            VkDebugUtilsMessageSeverityFlagBitsEXT      message_severity,
            VkDebugUtilsMessageTypeFlagsEXT             message_types,
            const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
            void*                                       user_data
        ) noexcept {
            static_cast<void>(message_types);

            auto*      state   = static_cast<detail::InstanceNativeState*>(user_data);
            const auto message = (callback_data != nullptr && callback_data->pMessage != nullptr) ? std::string_view{callback_data->pMessage} : std::string_view{"(no message)"};

            if ((message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
                if (state != nullptr) {
                    state->validationErrorCount.fetch_add(1u, std::memory_order_relaxed);
                }
                aru::base::logMessage(aru::base::LogLevel::Error, "VulkanValidation", message);
            }
            else if ((message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
                if (state != nullptr) {
                    state->validationWarningCount.fetch_add(1u, std::memory_order_relaxed);
                }
                aru::base::logMessage(aru::base::LogLevel::Warn, "VulkanValidation", message);
            }
            else if ((message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) != 0) {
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

    void InstanceInternal::detachSurface(Instance& instance, Surface* surface) noexcept {
        std::erase(instance.surfaces, surface);
    }

    void InstanceInternal::detachDevice(Instance& instance, Device* device) noexcept {
        std::erase(instance.devices, device);
    }

    Instance::Instance(LoaderHandle loaded_runtime, void* state, ApiVersion api_version, bool is_validation_active) noexcept
        : loader{std::move(loaded_runtime)},
          native_state{state},
          negotiated_api_version{api_version},
          validation_active{is_validation_active} {}

    Instance::~Instance() noexcept {
        // Defensively tear down any child Device/Surface that outlived Instance.
        for (auto i = devices.size(); i > 0u; --i) {
            auto* device = devices[i - 1u];
            if (device != nullptr) {
                device->owner_instance = nullptr;
                device->teardownResources();
            }
        }
        devices.clear();

        for (auto i = surfaces.size(); i > 0u; --i) {
            auto* surface = surfaces[i - 1u];
            if (surface != nullptr) {
                surface->owner_instance = nullptr;
                surface->teardownResources();
            }
        }
        surfaces.clear();

        while (!adapters.empty()) {
            adapters.pop_back();
        }

        if (native_state != nullptr) {
            auto* state = static_cast<detail::InstanceNativeState*>(native_state);
            if (state->debugMessenger != VK_NULL_HANDLE && state->instance != VK_NULL_HANDLE && state->dispatch.destroyDebugUtilsMessengerExt != nullptr) {
                state->dispatch.destroyDebugUtilsMessengerExt(state->instance, state->debugMessenger, nullptr);
                state->debugMessenger = VK_NULL_HANDLE;
            }
            if (state->instance != VK_NULL_HANDLE && state->dispatch.destroyInstance != nullptr) {
                state->dispatch.destroyInstance(state->instance, nullptr);
                state->instance = VK_NULL_HANDLE;
            }
            delete state;
            native_state = nullptr;
        }

        loader.reset();
    }

    aru::base::Result<InstanceHandle> Instance::create(const InstanceDesc& desc) {
        auto loader_result = createLoader(desc.override_library_path);
        if (!loader_result.has_value()) {
            return std::unexpected(loader_result.error());
        }

        auto loader_handle = std::move(loader_result.value());
        if (loader_handle->native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan loader native state is null");
        }

        auto*      loader_state   = static_cast<detail::LoaderNativeState*>(loader_handle->native_state);
        const auto loader_version = loader_handle->runtime_api_version;
        if (!loader_version.isAtLeast(1u, 3u)) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotSupported,
                std::string{"Vulkan runtime API version "} + loader_version.format() + " is below required minimum 1.3.0"
            );
        }

        const auto use_api_14         = loader_version.isAtLeast(1u, 4u);
        const auto target_api_version = use_api_14 ? detail::vulkanApiVersion14 : detail::vulkanApiVersion13;
        const auto negotiated_version = ApiVersion{
            .major = 1u,
            .minor = use_api_14 ? 4u : 3u,
            .patch = 0u
        };

        auto ext_count  = uint32_t{0u};
        auto ext_result = loader_state->dispatch.enumerateInstanceExtensionProperties(nullptr, &ext_count, nullptr);
        if (ext_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumerateInstanceExtensionProperties (count) failed: "} + std::string{detail::vkResultName(ext_result)},
                static_cast<int64_t>(ext_result)
            );
        }

        auto available_extensions = std::vector<VkExtensionProperties>(ext_count);
        if (ext_count > 0u) {
            ext_result = loader_state->dispatch.enumerateInstanceExtensionProperties(nullptr, &ext_count, available_extensions.data());
            if (ext_result != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceExtensionProperties failed: "} + std::string{detail::vkResultName(ext_result)},
                    static_cast<int64_t>(ext_result)
                );
            }
            available_extensions.resize(ext_count);
        }

        auto layer_count  = uint32_t{0u};
        auto layer_result = loader_state->dispatch.enumerateInstanceLayerProperties(&layer_count, nullptr);
        if (layer_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumerateInstanceLayerProperties (count) failed: "} + std::string{detail::vkResultName(layer_result)},
                static_cast<int64_t>(layer_result)
            );
        }

        auto available_layers = std::vector<VkLayerProperties>(layer_count);
        if (layer_count > 0u) {
            layer_result = loader_state->dispatch.enumerateInstanceLayerProperties(&layer_count, available_layers.data());
            if (layer_result != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceLayerProperties failed: "} + std::string{detail::vkResultName(layer_result)},
                    static_cast<int64_t>(layer_result)
                );
            }
            available_layers.resize(layer_count);
        }

        auto enabled_extensions = std::vector<const char*>{};
        auto enabled_layers     = std::vector<const char*>{};

        if (desc.enable_surface_extensions) {
            if (!hasExtension(available_extensions, VK_KHR_SURFACE_EXTENSION_NAME)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Required instance extension VK_KHR_surface is not available");
            }
            enabled_extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);

#if defined(_WIN32)
            if (!hasExtension(available_extensions, VK_KHR_WIN32_SURFACE_EXTENSION_NAME)) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Required instance extension VK_KHR_win32_surface is not available");
            }
            enabled_extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif
        }

        const auto want_validation = shouldEnableValidation(desc.validation);
        auto       enable_val      = bool{false};
        if (want_validation) {
            const auto layer_found = hasLayer(available_layers, validation_layer_name);
            const auto ext_found   = hasExtension(available_extensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            if (layer_found && ext_found) {
                enabled_layers.push_back(validation_layer_name.data());
                enabled_extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
                enable_val = true;
            }
            else if (desc.require_validation) {
                return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Vulkan validation layer or VK_EXT_debug_utils extension is not available");
            }
            else {
                aru::base::logWarn("Graphics", "Vulkan validation requested but unavailable (layer={}, debugUtils={}); continuing without validation", layer_found, ext_found);
            }
        }

        auto state_guard = InstanceStateGuard{new detail::InstanceNativeState{}};

        auto debug_create_info            = VkDebugUtilsMessengerCreateInfoEXT{};
        debug_create_info.sType           = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        debug_create_info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        debug_create_info.messageType     = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debug_create_info.pfnUserCallback = debugMessengerCallback;
        debug_create_info.pUserData       = state_guard.state;

        auto app_info               = VkApplicationInfo{};
        app_info.sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app_info.pApplicationName   = desc.application_name.c_str();
        app_info.applicationVersion = VK_MAKE_API_VERSION(0u, desc.application_version.major, desc.application_version.minor, desc.application_version.patch);
        app_info.pEngineName        = "Arunimesta";
        app_info.engineVersion      = VK_MAKE_API_VERSION(0u, 0u, 1u, 0u);
        app_info.apiVersion         = target_api_version;

        auto create_info                    = VkInstanceCreateInfo{};
        create_info.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        create_info.pNext                   = enable_val ? static_cast<const void*>(&debug_create_info) : nullptr;
        create_info.pApplicationInfo        = &app_info;
        create_info.enabledLayerCount       = static_cast<uint32_t>(enabled_layers.size());
        create_info.ppEnabledLayerNames     = enabled_layers.empty() ? nullptr : enabled_layers.data();
        create_info.enabledExtensionCount   = static_cast<uint32_t>(enabled_extensions.size());
        create_info.ppEnabledExtensionNames = enabled_extensions.empty() ? nullptr : enabled_extensions.data();

        auto       vk_instance   = VkInstance{VK_NULL_HANDLE};
        const auto create_result = loader_state->dispatch.createInstance(&create_info, nullptr, &vk_instance);
        if (create_result != VK_SUCCESS || vk_instance == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateInstance failed: "} + std::string{detail::vkResultName(create_result)},
                static_cast<int64_t>(create_result)
            );
        }

        state_guard.state->instance = vk_instance;

        auto&      dispatch      = state_guard.state->dispatch;
        const auto get_proc_addr = loader_state->dispatch.getInstanceProcAddr;

        dispatch.getInstanceProcAddr                     = get_proc_addr;
        dispatch.destroyInstance                         = detail::loadInstanceProc<PFN_vkDestroyInstance>(get_proc_addr, vk_instance, "vkDestroyInstance");
        dispatch.createDebugUtilsMessengerExt            = detail::loadInstanceProc<PFN_vkCreateDebugUtilsMessengerEXT>(get_proc_addr, vk_instance, "vkCreateDebugUtilsMessengerEXT");
        dispatch.destroyDebugUtilsMessengerExt           = detail::loadInstanceProc<PFN_vkDestroyDebugUtilsMessengerEXT>(get_proc_addr, vk_instance, "vkDestroyDebugUtilsMessengerEXT");
        dispatch.destroySurfaceKhr                       = detail::loadInstanceProc<PFN_vkDestroySurfaceKHR>(get_proc_addr, vk_instance, "vkDestroySurfaceKHR");
#if defined(_WIN32)
        dispatch.createWin32SurfaceKhr                   = detail::loadInstanceProc<PFN_vkCreateWin32SurfaceKHR>(get_proc_addr, vk_instance, "vkCreateWin32SurfaceKHR");
#endif
        dispatch.enumeratePhysicalDevices                = detail::loadInstanceProc<PFN_vkEnumeratePhysicalDevices>(get_proc_addr, vk_instance, "vkEnumeratePhysicalDevices");
        dispatch.getPhysicalDeviceProperties             = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceProperties>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceProperties");
        dispatch.getPhysicalDeviceProperties2            = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceProperties2>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceProperties2");
        dispatch.getPhysicalDeviceFeatures2              = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceFeatures2>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceFeatures2");
        dispatch.getPhysicalDeviceMemoryProperties       = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceMemoryProperties>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceMemoryProperties");
        dispatch.getPhysicalDeviceMemoryProperties2      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceMemoryProperties2>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceMemoryProperties2");
        dispatch.getPhysicalDeviceQueueFamilyProperties  = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceQueueFamilyProperties");
        dispatch.getPhysicalDeviceExtensionProperties    = detail::loadInstanceProc<PFN_vkEnumerateDeviceExtensionProperties>(get_proc_addr, vk_instance, "vkEnumerateDeviceExtensionProperties");
        dispatch.getPhysicalDeviceSurfaceSupportKhr      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceSurfaceSupportKHR");
        dispatch.getPhysicalDeviceSurfaceCapabilitiesKhr = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        dispatch.getPhysicalDeviceSurfaceFormatsKhr      = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfaceFormatsKHR>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceSurfaceFormatsKHR");
        dispatch.getPhysicalDeviceSurfacePresentModesKhr = detail::loadInstanceProc<PFN_vkGetPhysicalDeviceSurfacePresentModesKHR>(get_proc_addr, vk_instance, "vkGetPhysicalDeviceSurfacePresentModesKHR");
        dispatch.createDevice                            = detail::loadInstanceProc<PFN_vkCreateDevice>(get_proc_addr, vk_instance, "vkCreateDevice");
        dispatch.getDeviceProcAddr                       = detail::loadInstanceProc<PFN_vkGetDeviceProcAddr>(get_proc_addr, vk_instance, "vkGetDeviceProcAddr");

        if (dispatch.getInstanceProcAddr == nullptr || dispatch.destroyInstance == nullptr || dispatch.enumeratePhysicalDevices == nullptr || dispatch.getPhysicalDeviceProperties == nullptr || dispatch.getPhysicalDeviceMemoryProperties == nullptr || dispatch.getPhysicalDeviceMemoryProperties2 == nullptr || dispatch.getPhysicalDeviceQueueFamilyProperties == nullptr || dispatch.getPhysicalDeviceExtensionProperties == nullptr || dispatch.createDevice == nullptr || dispatch.getDeviceProcAddr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required Vulkan instance dispatch functions");
        }

        if (enable_val) {
            if (dispatch.createDebugUtilsMessengerExt == nullptr || dispatch.destroyDebugUtilsMessengerExt == nullptr) {
                if (desc.require_validation) {
                    return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve VK_EXT_debug_utils messenger functions");
                }
                aru::base::logWarn("Graphics", "VK_EXT_debug_utils functions could not be resolved; continuing without validation messenger");
                enable_val = false;
            }
            else {
                const auto messenger_result = dispatch.createDebugUtilsMessengerExt(vk_instance, &debug_create_info, nullptr, &state_guard.state->debugMessenger);
                if (messenger_result != VK_SUCCESS) {
                    if (desc.require_validation) {
                        return aru::base::makeUnexpected(
                            aru::base::ErrorCode::GraphicsFailure,
                            std::string{"vkCreateDebugUtilsMessengerEXT failed: "} + std::string{detail::vkResultName(messenger_result)},
                            static_cast<int64_t>(messenger_result)
                        );
                    }
                    aru::base::logWarn("Graphics", "vkCreateDebugUtilsMessengerEXT failed ({}); continuing without validation messenger", detail::vkResultName(messenger_result));
                    enable_val = false;
                }
            }
        }

        auto       device_count = uint32_t{0u};
        const auto count_result = dispatch.enumeratePhysicalDevices(vk_instance, &device_count, nullptr);
        if (count_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumeratePhysicalDevices (count) failed: "} + std::string{detail::vkResultName(count_result)},
                static_cast<int64_t>(count_result)
            );
        }
        if (device_count == 0u) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "No Vulkan-compatible physical devices were found");
        }

        auto       physical_devices = std::vector<VkPhysicalDevice>(device_count, VK_NULL_HANDLE);
        const auto enum_result      = dispatch.enumeratePhysicalDevices(vk_instance, &device_count, physical_devices.data());
        if (enum_result != VK_SUCCESS) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkEnumeratePhysicalDevices failed: "} + std::string{detail::vkResultName(enum_result)},
                static_cast<int64_t>(enum_result)
            );
        }
        physical_devices.resize(device_count);

        auto* raw_state = state_guard.state;
        auto  instance  = aru::base::adoptHandle(new Instance(
            std::move(loader_handle),
            static_cast<void*>(raw_state),
            negotiated_version,
            enable_val
        ));
        state_guard.release();

        instance->adapters.reserve(physical_devices.size());
        for (auto i = size_t{0u}; i < physical_devices.size(); ++i) {
            auto physical_device = physical_devices[i];

            auto props = VkPhysicalDeviceProperties{};
            dispatch.getPhysicalDeviceProperties(physical_device, &props);

            const auto decoded_api = detail::decodeApiVersion(props.apiVersion);
            const auto adapter_api = ApiVersion{
                .major = decoded_api.major,
                .minor = decoded_api.minor,
                .patch = decoded_api.patch
            };

            auto memory_props = VkPhysicalDeviceMemoryProperties{};
            dispatch.getPhysicalDeviceMemoryProperties(physical_device, &memory_props);

            auto device_local_bytes = uint64_t{0u};
            for (auto heap_index = uint32_t{0u}; heap_index < memory_props.memoryHeapCount; ++heap_index) {
                if ((memory_props.memoryHeaps[heap_index].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0u) {
                    device_local_bytes += static_cast<uint64_t>(memory_props.memoryHeaps[heap_index].size);
                }
            }

            auto queue_family_count = uint32_t{0u};
            dispatch.getPhysicalDeviceQueueFamilyProperties(physical_device, &queue_family_count, nullptr);
            auto vk_queue_families = std::vector<VkQueueFamilyProperties>(queue_family_count);
            if (queue_family_count > 0u) {
                dispatch.getPhysicalDeviceQueueFamilyProperties(physical_device, &queue_family_count, vk_queue_families.data());
            }

            auto families = std::vector<QueueFamilyInfo>{};
            families.reserve(vk_queue_families.size());

            auto graphics_family           = uint32_t{aru::base::invalid_index};
            auto dedicated_compute_family  = uint32_t{aru::base::invalid_index};
            auto fallback_compute_family   = uint32_t{aru::base::invalid_index};
            auto dedicated_transfer_family = uint32_t{aru::base::invalid_index};
            auto non_gfx_transfer_family   = uint32_t{aru::base::invalid_index};
            auto fallback_transfer_family  = uint32_t{aru::base::invalid_index};

            for (auto family_idx = uint32_t{0u}; family_idx < static_cast<uint32_t>(vk_queue_families.size()); ++family_idx) {
                const auto& vk_family = vk_queue_families[family_idx];
                const auto  flags     = mapQueueFlags(vk_family.queueFlags);

                families.push_back(QueueFamilyInfo{
                    .family_index = family_idx,
                    .queue_count  = vk_family.queueCount,
                    .flags        = flags
                });

                if (vk_family.queueCount == 0u) {
                    continue;
                }

                const auto has_graphics = flags.has(QueueFlag::Graphics);
                const auto has_compute  = flags.has(QueueFlag::Compute);
                const auto has_transfer = flags.has(QueueFlag::Transfer);

                if (has_graphics && graphics_family == aru::base::invalid_index) {
                    graphics_family = family_idx;
                }
                if (has_compute) {
                    if (!has_graphics && dedicated_compute_family == aru::base::invalid_index) {
                        dedicated_compute_family = family_idx;
                    }
                    if (fallback_compute_family == aru::base::invalid_index) {
                        fallback_compute_family = family_idx;
                    }
                }
                if (has_transfer) {
                    if (!has_graphics && !has_compute && dedicated_transfer_family == aru::base::invalid_index) {
                        dedicated_transfer_family = family_idx;
                    }
                    if (!has_graphics && non_gfx_transfer_family == aru::base::invalid_index) {
                        non_gfx_transfer_family = family_idx;
                    }
                    if (fallback_transfer_family == aru::base::invalid_index) {
                        fallback_transfer_family = family_idx;
                    }
                }
            }

            auto compute_family = (dedicated_compute_family != aru::base::invalid_index) ? dedicated_compute_family : fallback_compute_family;
            if (compute_family == aru::base::invalid_index) {
                compute_family = graphics_family;
            }

            auto transfer_family = uint32_t{aru::base::invalid_index};
            if (dedicated_transfer_family != aru::base::invalid_index) {
                transfer_family = dedicated_transfer_family;
            }
            else if (non_gfx_transfer_family != aru::base::invalid_index) {
                transfer_family = non_gfx_transfer_family;
            }
            else if (fallback_transfer_family != aru::base::invalid_index) {
                transfer_family = fallback_transfer_family;
            }
            else {
                transfer_family = compute_family;
            }

            auto supported_features = aru::base::Flags<FeatureFlag>{};

            auto dev_ext_count = uint32_t{0u};
            if (dispatch.getPhysicalDeviceExtensionProperties(physical_device, nullptr, &dev_ext_count, nullptr) == VK_SUCCESS && dev_ext_count > 0u) {
                auto dev_extensions = std::vector<VkExtensionProperties>(dev_ext_count);
                if (dispatch.getPhysicalDeviceExtensionProperties(physical_device, nullptr, &dev_ext_count, dev_extensions.data()) == VK_SUCCESS) {
                    dev_extensions.resize(dev_ext_count);
                    if (hasExtension(dev_extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
                        supported_features.set(FeatureFlag::Swapchain);
                    }
                }
            }

            if (adapter_api.isAtLeast(1u, 2u) && dispatch.getPhysicalDeviceFeatures2 != nullptr) {
                auto vulkan13  = VkPhysicalDeviceVulkan13Features{};
                vulkan13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

                auto vulkan12  = VkPhysicalDeviceVulkan12Features{};
                vulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
                if (adapter_api.isAtLeast(1u, 3u)) {
                    vulkan12.pNext = &vulkan13;
                }

                auto features2  = VkPhysicalDeviceFeatures2{};
                features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
                features2.pNext = &vulkan12;

                dispatch.getPhysicalDeviceFeatures2(physical_device, &features2);

                if (vulkan12.timelineSemaphore == VK_TRUE) {
                    supported_features.set(FeatureFlag::TimelineSemaphore);
                }
                if (vulkan12.bufferDeviceAddress == VK_TRUE) {
                    supported_features.set(FeatureFlag::BufferDeviceAddress);
                }
                if (vulkan12.descriptorIndexing == VK_TRUE) {
                    supported_features.set(FeatureFlag::DescriptorIndexing);
                }
                if (adapter_api.isAtLeast(1u, 3u)) {
                    if (vulkan13.dynamicRendering == VK_TRUE) {
                        supported_features.set(FeatureFlag::DynamicRendering);
                    }
                    if (vulkan13.synchronization2 == VK_TRUE) {
                        supported_features.set(FeatureFlag::Synchronization2);
                    }
                }
            }

            if (adapter_api.isAtLeast(1u, 4u) && negotiated_version.isAtLeast(1u, 4u)) {
                supported_features.set(FeatureFlag::Api14);
            }

            auto info = AdapterInfo{
                .adapter_index                = static_cast<uint32_t>(i),
                .name                         = std::string{props.deviceName},
                .vendor_id                    = props.vendorID,
                .device_id                    = props.deviceID,
                .type                         = mapAdapterType(props.deviceType),
                .api_version                  = adapter_api,
                .dedicated_video_memory_bytes = device_local_bytes,
                .supported_features           = supported_features,
                .graphics_queue_family        = graphics_family,
                .compute_queue_family         = compute_family,
                .transfer_queue_family        = transfer_family
            };

            instance->adapters.push_back(aru::base::adoptHandle(new Adapter(
                static_cast<void*>(physical_device),
                static_cast<void*>(raw_state),
                std::move(info),
                std::move(families)
            )));
        }

        return instance;
    }

    aru::base::Result<InstanceHandle> createInstance(const InstanceDesc& desc) {
        return Instance::create(desc);
    }

    ApiVersion Instance::apiVersion() const noexcept {
        return negotiated_api_version;
    }

    bool Instance::isValidationActive() const noexcept {
        return validation_active;
    }

    uint64_t Instance::validationErrorCount() const noexcept {
        if (native_state == nullptr) {
            return 0u;
        }
        auto* state = static_cast<detail::InstanceNativeState*>(native_state);
        return state->validationErrorCount.load(std::memory_order_relaxed);
    }

    uint64_t Instance::validationWarningCount() const noexcept {
        if (native_state == nullptr) {
            return 0u;
        }
        auto* state = static_cast<detail::InstanceNativeState*>(native_state);
        return state->validationWarningCount.load(std::memory_order_relaxed);
    }
}
