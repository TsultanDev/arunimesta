# Architecture

Arunimesta is an early Windows-oriented C++23 prototype. The executable creates a native Win32 window, bootstraps a Vulkan instance, creates a Win32 Vulkan surface, and pumps the Win32 message queue until the window closes. Rendering pipelines and broader engine subsystems remain under development.

## Layers

```text
aru executable
  └── imports aru facade
        ├── re-exports winaru
        │     ├── winaru:window — Win32 window API and Handle<T> alias
        │     └── winaru:error  — window error codes
        └── re-exports renaru
              ├── renaru:instance — Vulkan instance API and Handle<T> alias
              ├── renaru:surface  — Vulkan Win32 surface API
              ├── renaru:error    — Vulkan initialization and surface error codes
              └── renaru:adapter  — placeholder Adapter class stub (registered in CMake, not yet re-exported)
```

- **`aru/`** contains the executable entry point (`aru/sources/main.cpp`) and facade module (`aru/modules/lib.cppm`). `main` creates a window, creates a Vulkan instance, creates a Vulkan surface for that window, and polls window events until `WM_QUIT`.
- **`winaru/`** wraps native Win32 window creation (`RegisterClassEx` / `CreateWindowEx`) and message polling (`PeekMessage` / `TranslateMessage` / `DispatchMessage`), linking against `user32` and `gdi32`. Its facade re-exports `winaru:window` and `winaru:error`.
- **`renaru/`** provides Vulkan instance bootstrap and Win32 surface creation using `vulkan.hpp` with exceptions disabled (`VULKAN_HPP_NO_EXCEPTIONS`), dynamic dispatch (`VULKAN_HPP_DISPATCH_LOADER_DYNAMIC`), and Win32 platform support (`VK_USE_PLATFORM_WIN32_KHR`). It links against `Vulkan::Headers` and `winaru`. Its facade re-exports `renaru:error`, `renaru:instance`, and `renaru:surface`.
- **CMake** defines shared compiler options in `arunimesta_compiler_options` and builds the `winaru` and `renaru` libraries linked by the `aru` executable.

## Ownership, lifetime, and errors

Public resource classes (`winaru::Window`, `renaru::Instance`, `renaru::Surface`) are **non-copyable and non-movable** and are returned wrapped in `Handle<T>` (an alias for `std::unique_ptr<T>`). Ownership is transferred by moving the `Handle<T>` rather than the underlying object.

- `winaru::createWindow` returns `std::expected<Handle<Window>, Error>`. A `Window` owns its `HWND` and destroys it with `DestroyWindow` in `~Window()`. `Window::pollEvents` drains pending Win32 messages and sets `isOpen_` to `false` on `WM_QUIT`.
- `renaru::createInstance` returns `std::expected<Handle<Instance>, Error>`. An `Instance` owns the `vk::Instance` and, in Debug builds when available, its `vk::DebugUtilsMessengerEXT`. `~Instance()` destroys the debug messenger before destroying the instance.
- `Instance::createSurface` returns `std::expected<Handle<Surface>, Error>`. A `Surface` holds a reference to its parent `const Instance&` and owns the `vk::SurfaceKHR`, destroying it in `~Surface()`. The parent `Instance` must therefore outlive any `Surface` created from it (which happens automatically in `main` due to reverse destruction order).

Keep Win32 and Vulkan handle ownership inside their wrapper classes. Return `std::expected` errors for recoverable setup failures and ensure newly added resources have clear RAII cleanup order.

## C++ modules

The project uses CMake `FILE_SET CXX_MODULES` entries to register module interface units. Module facades re-export public partitions; implementation units declare the primary module (`module renaru;` / `module winaru;`) after their global module fragment includes. When adding a partition or module unit, register it in the owning target's `CMakeLists.txt` and update the facade if it is part of the public interface.

## Current scope

The current source tree contains `aru`, `winaru`, and `renaru`. Physical-device selection (`renaru:adapter` currently defines an empty `Adapter` class stub), logical devices, swapchains, and rendering pipelines are not yet implemented. Update this document as those engine subsystems are introduced.
