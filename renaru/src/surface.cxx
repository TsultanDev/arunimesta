module;

#include <expected>
#include <format>
#include <memory>
#include <utility>

#include <vulkan/vulkan.hpp>

module renaru;

import winaru;
import :instance;
import :surface;

static void destroySurfaceState(
    vk::Instance instance,
    const vk::detail::DispatchLoaderDynamic& dispatcher,
    vk::SurfaceKHR& surface
) noexcept
{
    if (surface && instance && dispatcher.vkDestroySurfaceKHR != nullptr) {
        instance.destroySurfaceKHR(surface, nullptr, dispatcher);
        surface = VK_NULL_HANDLE;
    }
}

namespace renaru
{
    Surface::Surface(Instance* instance, winaru::Window* window)
    {
        _instance = instance;
        _window   = window;
    }

    Surface::~Surface()
    {
        if (_instance != nullptr) {
            destroySurfaceState(_instance->_instance, _instance->_dispatcher, _surface);
        }
        _instance = nullptr;
        _window   = nullptr;
    }

    Surface::Surface(Surface&& other) noexcept
    {
        _instance = other._instance;
        _window   = other._window;
        _surface  = other._surface;

        other._instance = nullptr;
        other._window   = nullptr;
        other._surface  = VK_NULL_HANDLE;
    }

    Surface& Surface::operator=(Surface&& other) noexcept
    {
        if (this != &other) {
            if (_instance != nullptr) {
                destroySurfaceState(_instance->_instance, _instance->_dispatcher, _surface);
            }

            _instance = other._instance;
            _window   = other._window;
            _surface  = other._surface;

            other._instance = nullptr;
            other._window   = nullptr;
            other._surface  = VK_NULL_HANDLE;
        }
        return *this;
    }

    vk::SurfaceKHR Surface::native() const noexcept
    {
        return _surface;
    }

    Instance::Result<Surface> Instance::createSurface(const winaru::Handle<winaru::Window>& window)
    {
        const auto validate = [&]() -> std::expected<void, Error> {
            if (!_instance) {
                return std::unexpected(Error{
                    .code = Error::Code::eSurfaceCreationFailed,
                    .message = "Vulkan instance handle is null.",
                });
            }
            if (!window) {
                return std::unexpected(Error{
                    .code = Error::Code::eSurfaceCreationFailed,
                    .message = "Window handle must not be null.",
                });
            }
            if (window->nativeHandle() == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eSurfaceCreationFailed,
                    .message = "Native Win32 window handle (HWND) is null.",
                });
            }
            if (_dispatcher.vkCreateWin32SurfaceKHR == nullptr) {
                return std::unexpected(Error{
                    .code = Error::Code::eSurfaceCreationFailed,
                    .message = "vkCreateWin32SurfaceKHR function pointer is not loaded.",
                });
            }
            return {};
        };

        if (auto valid = validate(); !valid) {
            return std::unexpected(std::move(valid.error()));
        }

        const auto resolveHInstance = [&]() noexcept -> HINSTANCE {
            if (auto* instanceHandle = static_cast<HINSTANCE>(window->nativeInstance());
                instanceHandle != nullptr) {
                return instanceHandle;
            }
            return GetModuleHandleW(nullptr);
        };

        auto createInfo = vk::Win32SurfaceCreateInfoKHR(
            {},
            resolveHInstance(),
            static_cast<HWND>(window->nativeHandle()),
            nullptr
        );

        auto [createResult, vkSurface] =
            _instance.createWin32SurfaceKHR(createInfo, nullptr, _dispatcher);
        if (createResult != vk::Result::eSuccess || !vkSurface) {
            return std::unexpected(Error{
                .code = Error::Code::eSurfaceCreationFailed,
                .message = std::format(
                    "vk::Instance::createWin32SurfaceKHR failed: {}",
                    vk::to_string(createResult)
                ),
            });
        }

        auto surface = Surface(this, window.get());
        surface._surface = vkSurface;

        return std::make_unique<Surface>(std::move(surface));
    }
}
