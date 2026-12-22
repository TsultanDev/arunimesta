<div align="center">

<img src="assets/logo.png" alt="Arunimesta logo" width="160">

# Arunimesta Engine

<img src="https://img.shields.io/badge/C%2B%2B-23-blue.svg" alt="C++23">
<img src="https://img.shields.io/badge/CMake-3.28%2B-064F8C.svg" alt="CMake 3.28+">
<img src="https://img.shields.io/badge/Clang-LLVM-black.svg" alt="Clang">
<img src="https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg" alt="Windows x64">
<img src="https://img.shields.io/badge/Status-Experimental-orange.svg" alt="Experimental">

</div>

**Arunimesta** is an experimental, Windows-focused C++23 project. Its current prototype uses C++23 named modules, the native Win32 API (`winaru`) for window creation and event handling, and Vulkan (`renaru`) for dynamic instance bootstrap, Win32 surface creation, physical-device adapter selection, logical device creation, and queue acquisition. Swapchains, rendering pipelines, and other engine systems are still under development.

## Build

CMake 3.28+, a supported C++23 toolchain, the Windows SDK, and the Vulkan SDK (for `find_package(Vulkan REQUIRED)` / `Vulkan::Headers`) are required. See the [build guide](docs/building.md) for prerequisites and MSVC, Clang-cl, and GCC presets.

## Documentation

- [Architecture](docs/architecture.md)
- [renaru API reference](docs/renaru-api.md)
- [winaru API reference](docs/winaru-api.md)
- [Coding style](docs/coding-style.md)
- [Building](docs/building.md)
