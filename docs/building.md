# Building

## Requirements

- Windows x64 (the checked-in configure presets are Windows-only).
- CMake 3.28 or newer, with support for C++ module file sets (`CMAKE_CXX_SCAN_FOR_MODULES`).
- A C++23-capable compiler and the Windows SDK (`user32`, `gdi32`).
- Vulkan SDK installed so CMake's `find_package(Vulkan REQUIRED)` locates `Vulkan::Headers`.
- Ninja for the Clang-cl and GCC presets. The MSVC preset uses the `Visual Studio 18 2026` generator.

`renaru` loads the Vulkan runtime dynamically via `vk::detail::DynamicLoader` and compiles against `Vulkan::Headers` with the following `PUBLIC` definitions set in `renaru/CMakeLists.txt`:

- `VULKAN_HPP_NO_EXCEPTIONS`
- `VULKAN_HPP_DISPATCH_LOADER_DYNAMIC`
- `VK_USE_PLATFORM_WIN32_KHR` (on Windows)

A Vulkan-capable runtime/driver is required to run the built executable.

## Configure and build

Run commands from the repository root. Choose the configure and build preset for the same compiler and configuration:

| Toolchain | Debug configure | Debug build | Release configure | Release build |
| --- | --- | --- | --- | --- |
| MSVC | `msvc-x64-debug` | `msvc-build-debug` | `msvc-x64-release` | `msvc-build-release` |
| Clang-cl | `clang-x64-debug` | `clang-build-debug` | `clang-x64-release` | `clang-build-release` |
| GCC | `gcc-x64-debug` | `build-debug` | `gcc-x64-release` | `build-release` |

Example, Clang-cl Debug:

```powershell
cmake --preset clang-x64-debug
cmake --build --preset clang-build-debug
```

Example, MSVC Debug:

```powershell
cmake --preset msvc-x64-debug
cmake --build --preset msvc-build-debug
```

Example, GCC Debug:

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
```

`CMakePresets.json` also defines configure-build workflow presets. For example, run both steps with:

```powershell
cmake --workflow --preset clang-x64-debug
```

Change the workflow name to `msvc-x64-debug`, `msvc-x64-release`, `clang-x64-release`, `gcc-x64-debug`, or `gcc-x64-release` as needed.

Build trees are created under `build/<configure-preset>/`. The MSVC preset uses multi-configuration Visual Studio; the Ninja presets use the selected `CMAKE_BUILD_TYPE`.

## Troubleshooting

- If CMake cannot find Vulkan, verify that the Vulkan SDK is installed and `VULKAN_SDK` is set in your environment, then reconfigure.
- If a preset is unavailable, list the presets recognized by the installed CMake with `cmake --list-presets=all`.
- If module dependency state appears stale or a compiler fails to read a compiled module interface (`.gcm` / `.pcm` / `.ifc`), delete only the affected build directory under `build/` and configure again.
- C++23 module support varies by compiler version. If you hit module serialization errors with GCC on large headers such as `<vulkan/vulkan.hpp>`, try the `clang-x64-debug` or `msvc-x64-debug` preset.
