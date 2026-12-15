# Architecture

Arunimesta is an early Windows-oriented C++23 prototype. The executable creates an SDL3 window, creates a Vulkan instance, and pumps the window event queue. Vulkan rendering and broader engine subsystems remain under development.

## Layers

```text
aru executable
  └── imports aru facade
		├── re-exports winaru
		│     ├── winaru:window — SDL window API and result type
		│     └── winaru:error  — window error codes
		└── re-exports renaru
			  ├── renaru:instance — Vulkan instance API and result type
			  └── renaru:error    — Vulkan initialization error codes
```

- **`aru/`** contains the executable entry point and facade module. The current `main` creates a window, creates a Vulkan instance, handles either setup failure, then polls window events until close.
- **`winaru/`** wraps SDL3 window creation and event polling. Its facade re-exports the window and error partitions.
- **`renaru/`** provides an early Vulkan instance bootstrap. It dynamically loads Vulkan, queries instance version/extensions/layers, creates an instance, and optionally creates a debug-utils messenger. Its facade re-exports the instance and error partitions.
- **CMake** defines shared compiler options and builds the `winaru` and `renaru` static libraries, which are linked by the `aru` executable.

## Window lifetime and errors

`winaru::createWindow` returns `std::expected<Window, Error>`. The error code distinguishes video initialization failure from window creation failure. A successful `Window` owns its SDL window, destroys it in its destructor, and is movable but not copyable. `Window::pollEvents` consumes SDL events and clears the open state after a quit event.

`renaru::createInstance` returns `std::expected<Instance, Error>`. A successful `Instance` owns the Vulkan instance and, when available in a Debug build, its debug-utils messenger. The move-only owner destroys the messenger before the instance. The factory enables available Win32-surface and surface extensions; the current application has not yet added Vulkan surface creation or rendering.

Keep SDL and Vulkan handle ownership inside their wrappers rather than leaking unmanaged handles into application code. Return expected errors for recoverable setup failures and ensure newly added resources have clear cleanup behavior.

## C++ modules

The project uses CMake `FILE_SET CXX_MODULES` entries to register module interface units. A module facade re-exports its partitions; implementation units declare their primary module before importing its partitions. When adding a partition or module unit, register it in the owning target's `CMakeLists.txt` and update the facade if it is part of the public interface.

## Current scope

The current source tree contains `aru`, `winaru`, and `renaru`. It does not yet include a rendering pipeline or device/surface management. Update this document as those engine subsystems are introduced.
