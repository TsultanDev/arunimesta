# Building

## Requirements

- Windows x64 (the checked-in configure presets are Windows-only).
- CMake 3.28 or newer, with support for C++ module file sets.
- A C++23-capable compiler and its Windows SDK/toolchain.
- vcpkg, with `VCPKG_ROOT` set to the vcpkg checkout path.
- Ninja for the Clang-cl and GCC presets. The MSVC preset uses the Visual Studio 2026 generator.

The vcpkg manifest (`vcpkg.json`) installs SDL3 and Vulkan-Headers. Preset configuration uses the vcpkg toolchain file at `%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake`. `renaru` loads the Vulkan runtime dynamically, so a Vulkan-capable runtime/driver is needed to run the application; headers are supplied by vcpkg.

## Configure and build

Run commands from the repository root. Choose the configure and build preset for the same compiler and configuration:

| Toolchain | Debug configure | Debug build | Release configure | Release build |
| --- | --- | --- | --- | --- |
| MSVC | `msvc-x64-debug` | `msvc-build-debug` | `msvc-x64-release` | `msvc-build-release` |
| Clang-cl | `clang-x64-debug` | `clang-build-debug` | `clang-x64-release` | `clang-build-release` |
| GCC | `gcc-x64-debug` | `build-debug` | `gcc-x64-release` | `build-release` |

Example, MSVC Debug:

```powershell
cmake --preset msvc-x64-debug
cmake --build --preset msvc-build-debug
```

For another combination, substitute the matching names in the table. The GCC Debug example is:

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
```

The `CMakePresets.json` file also defines configure-build workflow presets. For example, run both steps with:

```powershell
cmake --workflow --preset msvc-x64-debug
```

Change the workflow name to `msvc-x64-release`, `clang-x64-debug`, `clang-x64-release`, `gcc-x64-debug`, or `gcc-x64-release` as needed.

Build trees are created under `build/<configure-preset>/`. The MSVC preset uses multi-configuration Visual Studio; the Ninja presets use the selected `CMAKE_BUILD_TYPE`.

## Troubleshooting

- If CMake cannot find SDL3 or vcpkg, check that `VCPKG_ROOT` points to a valid vcpkg checkout and rerun configure.
- If a preset is unavailable, list the presets recognized by the installed CMake with `cmake --list-presets=all`.
- If module dependency state appears stale after changing module interfaces, remove only the affected build directory under `build/` and configure again.
- Compiler modules support varies. Use a compiler version that supports C++23 and named modules with the selected CMake generator.
