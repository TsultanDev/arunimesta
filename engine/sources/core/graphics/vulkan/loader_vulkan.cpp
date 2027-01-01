module;
#include "vulkan_internal.hpp"

#include <bit>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

module aru.core;

import :base.Handle;
import :base.Error;
import :windowing.DynLib;
import :graphics.Types;
import :graphics.Loader;

namespace aru::graphics {
    namespace {
        [[nodiscard]] constexpr std::string_view defaultVulkanLibraryName() noexcept {
#if defined(_WIN32)
            return "vulkan-1.dll";
#elif defined(__linux__)
            return "libvulkan.so.1";
#else
            return "";
#endif
        }
    }

    Loader::Loader(aru::windowing::DynLibHandle loaded_library, void* state, ApiVersion api_version) noexcept
        : library{std::move(loaded_library)},
          native_state{state},
          runtime_api_version{api_version} {}

    Loader::~Loader() noexcept {
        if (native_state != nullptr) {
            auto* state = static_cast<detail::LoaderNativeState*>(native_state);
            delete state;
            native_state = nullptr;
        }
        library.reset();
    }

    aru::base::Result<LoaderHandle> createLoader(std::string_view override_library_path) {
        const auto library_path = override_library_path.empty() ? defaultVulkanLibraryName() : override_library_path;
        if (library_path.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "No default Vulkan loader library is configured for this platform");
        }

        auto dyn_lib_result = aru::windowing::loadDynLib(library_path);
        if (!dyn_lib_result.has_value()) {
            return std::unexpected(dyn_lib_result.error());
        }

        auto loaded_library = std::move(dyn_lib_result.value());

        const auto get_instance_proc_raw = loaded_library->symbolRaw("vkGetInstanceProcAddr");
        if (!get_instance_proc_raw.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve vkGetInstanceProcAddr from Vulkan loader", get_instance_proc_raw.error().native_code);
        }

        const auto get_instance_proc_addr = std::bit_cast<PFN_vkGetInstanceProcAddr>(get_instance_proc_raw.value());
        if (get_instance_proc_addr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Resolved vkGetInstanceProcAddr pointer is null");
        }

        auto dispatch                                 = detail::GlobalDispatch{};
        dispatch.getInstanceProcAddr                  = get_instance_proc_addr;
        dispatch.enumerateInstanceVersion             = detail::loadGlobalProc<PFN_vkEnumerateInstanceVersion>(get_instance_proc_addr, "vkEnumerateInstanceVersion");
        dispatch.enumerateInstanceExtensionProperties = detail::loadGlobalProc<PFN_vkEnumerateInstanceExtensionProperties>(get_instance_proc_addr, "vkEnumerateInstanceExtensionProperties");
        dispatch.enumerateInstanceLayerProperties     = detail::loadGlobalProc<PFN_vkEnumerateInstanceLayerProperties>(get_instance_proc_addr, "vkEnumerateInstanceLayerProperties");
        dispatch.createInstance                       = detail::loadGlobalProc<PFN_vkCreateInstance>(get_instance_proc_addr, "vkCreateInstance");

        if (dispatch.enumerateInstanceExtensionProperties == nullptr || dispatch.enumerateInstanceLayerProperties == nullptr || dispatch.createInstance == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required global Vulkan loader functions");
        }

        auto raw_version = uint32_t{VK_API_VERSION_1_0};
        if (dispatch.enumerateInstanceVersion != nullptr) {
            const auto version_result = dispatch.enumerateInstanceVersion(&raw_version);
            if (version_result != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceVersion failed: "} + std::string{detail::vkResultName(version_result)},
                    static_cast<int64_t>(version_result)
                );
            }
        }

        const auto decoded     = detail::decodeApiVersion(raw_version);
        const auto api_version = ApiVersion{
            .major = decoded.major,
            .minor = decoded.minor,
            .patch = decoded.patch
        };

        auto* state              = new detail::LoaderNativeState{};
        state->dispatch          = dispatch;
        state->runtimeApiVersion = raw_version;

        return aru::base::adoptHandle(new Loader(std::move(loaded_library), static_cast<void*>(state), api_version));
    }

    bool Loader::isLoaded() const noexcept {
        return (library != nullptr) && (native_state != nullptr) && library->isLoaded();
    }

    std::string_view Loader::libraryPath() const noexcept {
        if (library == nullptr) {
            return {};
        }
        return library->path();
    }

    ApiVersion Loader::runtimeApiVersion() const noexcept {
        return runtime_api_version;
    }
}
