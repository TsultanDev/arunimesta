module;
#include "vulkan_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

module aru.core;

import :base.Types;
import :base.Handle;
import :base.Error;
import :windowing.Window;
import :graphics.Surface;
import :graphics.Instance;

namespace aru::graphics {
    Surface::Surface(uint32_t id_value, uint64_t raw_handle, Instance* instance_ptr, void* instance_state, aru::windowing::NativeSurfaceHandle native_window_surface) noexcept
        : surface_id{id_value},
          native_handle{raw_handle},
          owner_instance{instance_ptr},
          owner_instance_state{instance_state},
          window_surface{native_window_surface} {}

    void Surface::teardownResources() noexcept {
        if (native_handle != 0u && owner_instance_state != nullptr) {
            auto* state = static_cast<detail::InstanceNativeState*>(owner_instance_state);
            if (state->instance != VK_NULL_HANDLE && state->dispatch.destroySurfaceKhr != nullptr) {
                state->dispatch.destroySurfaceKhr(state->instance, detail::uint64ToSurface(native_handle), nullptr);
            }
            native_handle = 0u;
        }
        owner_instance_state = nullptr;
    }

    Surface::~Surface() noexcept {
        teardownResources();
        if (owner_instance != nullptr) {
            InstanceInternal::detachSurface(*owner_instance, this);
            owner_instance = nullptr;
        }
    }

    uint32_t Surface::id() const noexcept {
        return surface_id;
    }

    bool Surface::isValid() const noexcept {
        return native_handle != 0u;
    }

    aru::base::Result<SurfaceHandle> Instance::createSurface(const aru::windowing::NativeSurfaceHandle& window_surface) {
        if (!window_surface.isValid()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Native window surface handle is invalid");
        }
        if (native_state == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Graphics instance is not initialized");
        }

        auto* state = static_cast<detail::InstanceNativeState*>(native_state);
        if (state->instance == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Vulkan instance handle is null");
        }

#if defined(_WIN32)
        if (window_surface.platform != aru::base::Platform::Windows) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Unsupported native surface platform for Win32 Vulkan backend");
        }
        if (state->dispatch.createWin32SurfaceKhr == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "VK_KHR_win32_surface extension is not enabled on this instance");
        }

        auto create_info      = VkWin32SurfaceCreateInfoKHR{};
        create_info.sType     = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        create_info.hinstance = static_cast<HINSTANCE>(window_surface.display_or_instance);
        create_info.hwnd      = static_cast<HWND>(window_surface.window_or_surface);

        auto       vk_surface = VkSurfaceKHR{VK_NULL_HANDLE};
        const auto result     = state->dispatch.createWin32SurfaceKhr(state->instance, &create_info, nullptr, &vk_surface);
        if (result != VK_SUCCESS || vk_surface == VK_NULL_HANDLE) {
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::GraphicsFailure,
                std::string{"vkCreateWin32SurfaceKHR failed: "} + std::string{detail::vkResultName(result)},
                static_cast<int64_t>(result)
            );
        }

        const auto id_value = next_surface_id;
        auto       surface  = aru::base::adoptHandle(new Surface(
            id_value,
            detail::handleToUint64(vk_surface),
            this,
            native_state,
            window_surface
        ));
        ++next_surface_id;
        surfaces.push_back(surface.get());

        return surface;
#else
        return aru::base::makeUnexpected(aru::base::ErrorCode::NotSupported, "Vulkan surface creation is not implemented for this platform");
#endif
    }

    size_t Instance::surfaceCount() const noexcept {
        return surfaces.size();
    }
}
