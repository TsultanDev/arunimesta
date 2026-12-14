# Architecture

Arunimesta is currently an early Windows-oriented C++23 prototype. The checked-in application creates an SDL3 window and pumps its event queue. Rendering, Vulkan integration, and the broader engine subsystems are not part of the current source tree.

## Layers

```text
aru executable
  └── imports the aru facade module
		└── re-exports winaru
			  ├── winaru:window — Window API and result type
			  └── winaru:error  — window-related error codes
					└── SDL3
```

- **`aru/`** contains the executable entry point and the `aru` facade module. The current `main` creates a window through `winaru::createWindow`, reports failure, and polls events until the window closes.
- **`winaru/`** wraps SDL3 window creation and event polling in a small C++ module. Its facade (`modules/lib.cppm`) re-exports its window and error partitions.
- **CMake** defines the shared compiler-options interface target, builds the `winaru` library, and links it into the `aru` executable.

## Window lifetime and errors

`winaru::createWindow` returns `std::expected<Window, Error>`. The error code distinguishes video initialization failure from window creation failure. A successful `Window` owns its SDL window, destroys it in its destructor, and is movable but not copyable. `Window::pollEvents` consumes SDL events and clears the open state after a quit event.

Keep SDL resource ownership inside the wrapper rather than leaking SDL handles into application code. Return expected errors for recoverable setup failures and ensure any newly added SDL resources have clear cleanup behavior.

## C++ modules

The project uses CMake `FILE_SET CXX_MODULES` entries to register module interface units. A module facade re-exports its partitions; implementation units declare their primary module before importing its partitions. When adding a partition or module unit, register it in the owning target's `CMakeLists.txt` and update the facade if it is part of the public interface.

## Current scope

The current source tree contains `aru` and `winaru`; do not assume modules or directories not present in the checkout. Update this document as rendering, platform layers, or additional engine subsystems are introduced.
