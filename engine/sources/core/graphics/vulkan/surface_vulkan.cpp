module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

module aru.core;

import :base.Types;
import :base.Owner;
import :base.Error;
import :windowing.Window;
import :graphics.Surface;
import :graphics.Instance;

namespace aru::graphics {
    Surface::Surface(uint32_t surfaceId, uint64_t rawHandle, void* instanceState, aru::windowing::NativeSurfaceHandle nativeWindowSurface) noexcept
        : id{surfaceId},
          nativeHandle{rawHandle},
          ownerInstanceState{instanceState},
          windowSurface{nativeWindowSurface} {}

    Surface::~Surface() noexcept {
        if (nativeHandle != 0u && ownerInstanceState != nullptr) {
            auto* state = static_cast<detail::InstanceNativeState*>(ownerInstanceState);
            if (state->instance != VK_NULL_HANDLE && state->dispatch.destroySurfaceKhr != nullptr) {
                state->dispatch.destroySurfaceKhr(state->instance, detail::uint64ToSurface(nativeHandle), nullptr);
            }
            nativeHandle = 0u;
        }
        ownerInstanceState = nullptr;
    }

    handle::Surface::Surface(aru::graphics::Surface& target) noexcept
        : baseSurface{target} {}

    uint32_t handle::Surface::id() const noexcept {
        return baseSurface.id;
    }

    bool handle::Surface::isValid() const noexcept {
        return baseSurface.nativeHandle != 0u;
    }

    aru::base::Result<handle::Surface> handle::Instance::createSurface(const aru::windowing::NativeSurfaceHandle& windowSurface) {
        if (!windowSurface.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Native window surface handle is invalid");
        }
        if (baseInstance.nativeState == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics instance is not initialized");
        }

        auto* state = static_cast<detail::InstanceNativeState*>(baseInstance.nativeState);
        if (state->instance == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan instance handle is null");
        }

#if defined(_WIN32)
        if (windowSurface.platform != aru::base::Platform::Windows) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Unsupported native surface platform for Win32 Vulkan backend");
        }
        if (state->dispatch.createWin32SurfaceKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "VK_KHR_win32_surface extension is not enabled on this instance");
        }

        VkWin32SurfaceCreateInfoKHR createInfo{};
        createInfo.sType     = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        createInfo.hinstance = static_cast<HINSTANCE>(windowSurface.display_or_instance);
        createInfo.hwnd      = static_cast<HWND>(windowSurface.window_or_surface);

        VkSurfaceKHR   vkSurface = VK_NULL_HANDLE;
        const VkResult result    = state->dispatch.createWin32SurfaceKhr(state->instance, &createInfo, nullptr, &vkSurface);
        if (result != VK_SUCCESS || vkSurface == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateWin32SurfaceKHR failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const uint32_t surfaceId    = baseInstance.nextSurfaceId;
        SurfaceOwner   surfaceOwner = aru::base::adoptOwner(new aru::graphics::Surface(
            surfaceId,
            detail::handleToUint64(vkSurface),
            baseInstance.nativeState,
            windowSurface
        ));
        ++baseInstance.nextSurfaceId;
        baseInstance.surfaces.push_back(std::move(surfaceOwner));

        return handle::Surface{*baseInstance.surfaces.back()};
#else
        return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Vulkan surface creation is not implemented for this platform");
#endif
    }

    bool handle::Instance::destroySurface(uint32_t surfaceId) noexcept {
        for (size_t i = 0u; i < baseInstance.surfaces.size(); ++i) {
            if (baseInstance.surfaces[i]->id == surfaceId) {
                baseInstance.surfaces.erase(baseInstance.surfaces.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    size_t handle::Instance::surfaceCount() const noexcept {
        return baseInstance.surfaces.size();
    }
}
