module;
#include "vulkan_internal.hpp"

#include <bit>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

module aru.core;

import :base.Owner;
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

    Loader::Loader(aru::windowing::DynLibOwner loadedLibrary, void* state, ApiVersion apiVersion) noexcept
        : library{std::move(loadedLibrary)},
          nativeState{state},
          runtimeApiVersion{apiVersion} {}

    Loader::~Loader() noexcept {
        if (nativeState != nullptr) {
            auto* state = static_cast<detail::LoaderNativeState*>(nativeState);
            delete state;
            nativeState = nullptr;
        }
        library.reset();
    }

    aru::base::Result<LoaderOwner> createLoader(std::string_view overrideLibraryPath) {
        const std::string_view libraryPath = overrideLibraryPath.empty() ? defaultVulkanLibraryName() : overrideLibraryPath;
        if (libraryPath.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "No default Vulkan loader library is configured for this platform");
        }

        aru::base::Result<aru::windowing::DynLibOwner> dynLibResult = aru::windowing::loadDynLib(libraryPath);
        if (!dynLibResult.has_value()) {
            return std::unexpected(dynLibResult.error());
        }

        aru::windowing::DynLibOwner    loadedLibrary = std::move(dynLibResult.value());
        aru::windowing::handle::DynLib dynLib{*loadedLibrary};

        const aru::base::Result<void*> getInstanceProcRaw = dynLib.symbolRaw("vkGetInstanceProcAddr");
        if (!getInstanceProcRaw.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve vkGetInstanceProcAddr from Vulkan loader", getInstanceProcRaw.error().native_code);
        }

        const auto getInstanceProcAddr = std::bit_cast<PFN_vkGetInstanceProcAddr>(getInstanceProcRaw.value());
        if (getInstanceProcAddr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Resolved vkGetInstanceProcAddr pointer is null");
        }

        detail::GlobalDispatch dispatch{};
        dispatch.getInstanceProcAddr                  = getInstanceProcAddr;
        dispatch.enumerateInstanceVersion             = detail::loadGlobalProc<PFN_vkEnumerateInstanceVersion>(getInstanceProcAddr, "vkEnumerateInstanceVersion");
        dispatch.enumerateInstanceExtensionProperties = detail::loadGlobalProc<PFN_vkEnumerateInstanceExtensionProperties>(getInstanceProcAddr, "vkEnumerateInstanceExtensionProperties");
        dispatch.enumerateInstanceLayerProperties     = detail::loadGlobalProc<PFN_vkEnumerateInstanceLayerProperties>(getInstanceProcAddr, "vkEnumerateInstanceLayerProperties");
        dispatch.createInstance                       = detail::loadGlobalProc<PFN_vkCreateInstance>(getInstanceProcAddr, "vkCreateInstance");

        if (dispatch.enumerateInstanceExtensionProperties == nullptr || dispatch.enumerateInstanceLayerProperties == nullptr || dispatch.createInstance == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::GraphicsFailure, "Failed to resolve required global Vulkan loader functions");
        }

        uint32_t rawVersion = VK_API_VERSION_1_0;
        if (dispatch.enumerateInstanceVersion != nullptr) {
            const VkResult versionResult = dispatch.enumerateInstanceVersion(&rawVersion);
            if (versionResult != VK_SUCCESS) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::GraphicsFailure,
                    std::string{"vkEnumerateInstanceVersion failed: "} + std::string{detail::vkResultName(versionResult)},
                    static_cast<int64_t>(versionResult)
                );
            }
        }

        const detail::RawApiVersion decoded = detail::decodeApiVersion(rawVersion);
        const ApiVersion            apiVersion{
            .major = decoded.major,
            .minor = decoded.minor,
            .patch = decoded.patch
        };

        auto* state              = new detail::LoaderNativeState{};
        state->dispatch          = dispatch;
        state->runtimeApiVersion = rawVersion;

        return aru::base::adoptOwner(new Loader(std::move(loadedLibrary), static_cast<void*>(state), apiVersion));
    }

    handle::Loader::Loader(aru::graphics::Loader& target) noexcept
        : baseLoader{target} {}

    bool handle::Loader::isLoaded() const noexcept {
        return (baseLoader.library != nullptr) && (baseLoader.nativeState != nullptr) && aru::windowing::handle::DynLib{*baseLoader.library}.isLoaded();
    }

    std::string_view handle::Loader::libraryPath() const noexcept {
        if (baseLoader.library == nullptr) {
            return {};
        }
        return aru::windowing::handle::DynLib{*baseLoader.library}.path();
    }

    ApiVersion handle::Loader::runtimeApiVersion() const noexcept {
        return baseLoader.runtimeApiVersion;
    }
}
