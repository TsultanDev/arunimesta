# Architecture

Arunimesta is an early Windows-oriented C++23 prototype. The executable creates a native Win32 window, bootstraps a Vulkan instance, creates a Win32 Vulkan surface, selects a compatible physical device (`Adapter`), creates a logical device (`Device`), requests device queues (`Queue`), and pumps the Win32 message queue until the window closes. Swapchains, rendering pipelines, and broader engine subsystems remain under development.

## Layers

```text
aru executable
  └── imports aru facade
        ├── re-exports winaru
        │     ├── winaru:window — Win32 window API and Handle<T> alias
        │     └── winaru:error  — window error codes
        └── re-exports renaru
              ├── renaru:instance — Vulkan instance API, AdapterType, AdapterPriority, and Handle<T> alias
              ├── renaru:surface  — Vulkan Win32 surface API
              ├── renaru:adapter  — Vulkan physical-device adapter and cached queue family info
              ├── renaru:device   — Vulkan logical device API and per-device dispatcher
              ├── renaru:queue    — Vulkan device queue wrapper and capability queries
              └── renaru:error    — Vulkan initialization, surface, adapter, device, and debug error codes
```

- **`aru/`** contains the executable entry point (`aru/sources/main.cpp`) and facade module (`aru/modules/lib.cppm`). `main` creates a window, creates a Vulkan instance, creates a Vulkan surface for that window, requests a Vulkan adapter via a FIFO priority queue (`&surface`, then `AdapterType::Discrete`), creates a logical device, requests device queues, and polls window events until `WM_QUIT`.
- **`winaru/`** wraps native Win32 window creation (`RegisterClassEx` / `CreateWindowEx`) and message polling (`PeekMessage` / `TranslateMessage` / `DispatchMessage`), linking against `user32` and `gdi32`. Its facade re-exports `winaru:window` and `winaru:error`.
- **`renaru/`** provides Vulkan instance bootstrap, Win32 surface creation, physical-device adapter selection, logical device creation, and queue acquisition using `vulkan.hpp` with exceptions disabled (`VULKAN_HPP_NO_EXCEPTIONS`), dynamic dispatch (`VULKAN_HPP_DISPATCH_LOADER_DYNAMIC`), and Win32 platform support (`VK_USE_PLATFORM_WIN32_KHR`). It links against `Vulkan::Headers` and `winaru`. Its facade re-exports `renaru:error`, `renaru:instance`, `renaru:surface`, `renaru:adapter`, `renaru:device`, and `renaru:queue`.
- **CMake** defines shared compiler options in `arunimesta_compiler_options` and builds the `winaru` and `renaru` libraries linked by the `aru` executable.

## Ownership, lifetime, and errors

Public resource classes (`winaru::Window`, `renaru::Instance`, `renaru::Surface`, `renaru::Adapter`, `renaru::Device`, `renaru::Queue`) are **non-copyable and non-movable** and are returned wrapped in `Handle<T>` (an alias for `std::unique_ptr<T>`). Ownership is transferred by moving the `Handle<T>` rather than the underlying object.

- `winaru::createWindow` returns `std::expected<Handle<Window>, Error>`. A `Window` owns its `HWND` and destroys it with `DestroyWindow` in `~Window()`. `Window::pollEvents` drains pending Win32 messages and sets `isOpen_` to `false` on `WM_QUIT`.
- `renaru::createInstance` returns `std::expected<Handle<Instance>, Error>`. An `Instance` owns the `vk::Instance` and, in Debug builds when available, its `vk::DebugUtilsMessengerEXT`. `~Instance()` destroys the debug messenger before destroying the instance.
- `Instance::createSurface` returns `std::expected<Handle<Surface>, Error>`. A `Surface` holds a reference to its parent `const Instance&` and owns the `vk::SurfaceKHR`, destroying it in `~Surface()`. The parent `Instance` must therefore outlive any `Surface` created from it (which happens automatically in `main` due to reverse destruction order).
- `Instance::requestAdapter` takes a `std::queue<AdapterPriority>` and returns `std::expected<Handle<Adapter>, Error>`. An `Adapter` holds a reference to its parent `const Instance&` and stores the selected `vk::PhysicalDevice`, its name, device type, and cached queue-family metadata (`queueFamilies_`: index, queue flags, queue count, and surface presentation support). Because `vk::PhysicalDevice` is owned by the `vk::Instance`, the parent `Instance` must outlive any `Adapter` requested from it.
- `Adapter::createDevice` returns `std::expected<Handle<Device>, Error>`. A `Device` holds a reference to its parent `const Adapter&`, owns the `vk::Device`, stores its debug `label_` and per-device `vk::detail::DispatchLoaderDynamic`, and destroys the logical device in `~Device()`. The parent `Adapter` (and `Instance`) must outlive the `Device`.
- `Device::requestQueues` returns `std::expected<std::vector<Handle<Queue>>, Error>`. Each `Queue` holds a reference to its parent `const Device&` and wraps a `vk::Queue` along with its label, queue flags, and surface-present capability queries. The parent `Device` must outlive any `Queue` requested from it.

Keep Win32 and Vulkan handle ownership inside their wrapper classes. Return `std::expected` errors for recoverable setup failures and ensure newly added resources have clear RAII cleanup order.

## C++ modules

The project uses CMake `FILE_SET CXX_MODULES` entries to register module interface units. Module facades re-export public partitions; implementation units declare the primary module (`module renaru;` / `module winaru;`) after their global module fragment includes. When adding a partition or module unit, register it in the owning target's `CMakeLists.txt` and update the facade if it is part of the public interface.

## Current scope

The current source tree contains `aru`, `winaru`, and `renaru` (including instance bootstrap, Win32 surface creation, priority-based physical-device adapter selection, logical device creation, and queue acquisition). Swapchains, command buffers, and rendering pipelines are not yet implemented. Update this document as those engine subsystems are introduced.
