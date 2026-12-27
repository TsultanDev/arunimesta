<div align="center">

<img src="assets/logo.png" alt="Arunimesta logo" width="160">

# Arunimesta Engine

<img src="https://img.shields.io/badge/C%2B%2B-23-blue.svg" alt="C++23">
<img src="https://img.shields.io/badge/CMake-3.28%2B-064F8C.svg" alt="CMake 3.28+">
<img src="https://img.shields.io/badge/Vulkan-1.3%2F1.4-AC162C.svg" alt="Vulkan 1.3/1.4">
<img src="https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg" alt="Windows x64">
<img src="https://img.shields.io/badge/Status-Phase%205B-orange.svg" alt="Phase 5B">

</div>

**Arunimesta** adalah game engine **modular 2D/3D ringan/*stylized*** dengan filosofi ***"Low Floor, No Ceiling"*** (model hybrid: library C++23 terlebih dahulu dengan GUI Editor `apps/editor` opsional yang terpisah tegas — **0 byte** di build rilis game) dan pendekatan ***Target-First Graphics*** berbasis **Vulkan 1.3/1.4 Modern**, dibangun dari nol menggunakan **C++23 Named Modules (`.cppm`)**, CMake ≥ 3.28, dan Ninja.

Arsitektur runtime memakai primary module `aru.core` (partisi `aru.core:<subnamespace>.<Type>` dengan namespace `aru::<subnamespace>` tanpa prefiks `core::`), facade publik `aru`, model kepemilikan hybrid (`Owner<T>` + `handle::T` untuk hierarki inti serta `ResourcePool` + `GenerationalHandle` untuk resource GPU dinamis), error handling berbasis `std::expected`, **Zero Exceptions** (`-fno-exceptions` / `/EHs-c-` + `_HAS_EXCEPTIONS=0`), dan **Zero Virtualism** (tanpa `virtual`, RTTI/`-fno-rtti`/`/GR-`, maupun `std::function`). Tooling opsional (`aru.ui` & `aru.editor`) berada di luar facade runtime `aru`.

## Status Saat Ini

- **Phase 0 (Selesai):** Fondasi orkestrasi ([AGENTS.md](AGENTS.md)), arsitektur besar, roadmap, coding style, `.clang-format`, dan boilerplate `templates/`.
- **Phase 1 (Selesai):** Build system baru (`engine/`, `apps/sandbox/`, `tests/`), modul dasar `aru.core:base.*` (`Types`, `Owner`, `Error`, `Flags`, `Log`, `Pool`), sandbox smoke demo, dan unit test CTest (`aru_core_base_tests`).
- **Phase 2 (Selesai):** Platform & windowing abstraction `aru.core:windowing.*` (`Event`, `Input`, `DynLib`, `Window`, `Context`) dengan backend Win32 Unicode (`...W`), penegakan compile-time Zero Exceptions & Zero Virtualism, unit test `aru_core_windowing_tests`, serta `aru_sandbox.exe` (mode interaktif & `--smoke`).
- **Phase 3A (Selesai):** Bootstrap Vulkan 1.3/1.4 `aru.core:graphics.*` (`Types`, `Loader`, `Surface`, `Adapter`, `Queue`, `Device`, `Instance`) dengan isolasi penuh header Vulkan (`vulkan_internal.hpp`, `VK_NO_PROTOTYPES`), dynamic loading `vulkan-1.dll` / `libvulkan.so.1` tanpa link `vulkan-1.lib`, validasi `ValidationMode`, deduplikasi queue family, bootstrap graphics di `aru_sandbox.exe`, dan unit test `aru_core_graphics_tests`.
- **Phase 3B (Selesai):** `Sync` (`BinarySemaphore`, `TimelineSemaphore`), `Swapchain` (semaphore *render-finished* per-image & `recreate()` aman), `Command` (`CommandPool`, `CommandBuffer`, Sync2 barrier, Dynamic Rendering clear), perluasan `Types`/`Queue`/`Device`, *animated clear screen* 2 *frames-in-flight* di `aru_sandbox.exe` (tahan resize/minimize + mode `--smoke` 7 frame & 1× recreate), serta `aru_core_graphics_tests` (8/8 lulus, 0 validation errors/warnings).
- **Phase 4A (Selesai):** Integrasi **VulkanMemoryAllocator `v3.5.0`** header-only (`FetchContent`, `SYSTEM PRIVATE`, tanpa link `vulkan-1.lib`), partisi `aru.core:graphics.Buffer` berbasis `ResourcePool` + `GenerationalHandle`, perluasan `Types`/`Command`/`Device` (`copyBuffer`, `bufferBarrier`, `uploadBufferData`, `deferDestroyBuffer`, `collectDeferredDestructions`, `memoryStats`), smoke buffer Phase 4A di `aru_sandbox.exe --smoke`, dan `aru_core_graphics_tests` (11/11 lulus, 256B round-trip `mismatches=0`, `allocationCount=0`, 0 validation errors/warnings).
- **Phase 4B (Selesai):** Otomasi shader **Slang (`slangc` → SPIR-V 1.6)** via [shaders/CMakeLists.txt](shaders/CMakeLists.txt) (`aru_shaders`, `triangle.slang`), partisi `aru.core:graphics.Shader` & `aru.core:graphics.Pipeline` (*Dynamic Rendering*, *BDA vertex pulling*, *push constants*), perluasan `Types`/`Command`/`Device` (`setViewport`, `setScissor`, `bindGraphicsPipeline`, `pushConstants`, `bindIndexBuffer`, `draw`, `drawIndexed`, *deferred destruction* terpadu buffer & pipeline), **animated RGB *First Triangle*** di `aru_sandbox.exe` (`--smoke`: 7 frame segitiga + 1× recreate, *zero-leak*), serta **28/28 unit tests PASS** (`base` 8/8, `windowing` 7/7, `graphics` 13/13; Debug & Release 0 error / 0 warning / 0 validation errors & warnings) — *checkpoint fondasi RHI Vulkan*.
- **Phase 5A (Selesai — Blueprint):** Penyusunan visi produk & 4 pilar keunikan ([docs/vision.md](docs/vision.md)), cetak biru arsitektur tooling `aru.ui` & `aru.editor` dengan alur *Wireframe → Mockup → Implementasi* dan kontrak `ThemeTokens` ([docs/ui-editor-architecture.md](docs/ui-editor-architecture.md)), serta penyelarasan [docs/architecture.md](docs/architecture.md) dan [docs/roadmap.md](docs/roadmap.md).
- **Phase 5B (Selesai):** Fondasi `aru.core:math.*` (`Types`, `Vec`, `Rect`, `Mat` *column-major* Vulkan NDC depth `[0, 1]`, `Quat` Euler `Y * X * Z` + *shortest-path* `slerp`), primary module terpisah **`aru.ui`** (`aru_ui`, **0 byte** di `aru`, nol referensi `aru::graphics`, 6 partisi: `:Types`, `:Theme`, `:Layout`, `:Command`, `:Context`, `:Widgets`), **5/5 CTest suites — 40/40 unit tests PASS** (`base` 8/8, `windowing` 7/7, `graphics` 13/13, `math` 5/5, `ui` 7/7 *headless*; Debug & Release 0 error / 0 warning / 0 Vulkan validation errors & warnings).
- **Phase 5C (Berikutnya):** `aru.core:graphics.Image` minimal, backend Vulkan UI renderer (BDA + SDF + MSDF), modul `aru.editor`, dan `apps/editor` (`aru_editor.exe`) mode *Wireframe* (`Creator`/`Builder`/`Systems` + viewport *First Triangle*).

## Build, Test, dan Run

Prasyarat: **CMake ≥ 3.28**, **Ninja**, compiler **C++23 dengan dukungan Named Modules** (GCC 16+, Clang, atau MSVC), **Vulkan SDK** (`find_package(Vulkan REQUIRED)` — header-only `Vulkan::Headers` serta **`slangc`** untuk target `aru_shaders`; `vulkan-1.dll` dimuat dinamis saat runtime tanpa menautkan `vulkan-1.lib`), serta **akses jaringan (Git + HTTPS)** saat *configure* pertama kali untuk mengunduh **VulkanMemoryAllocator `v3.5.0`** header-only via `FetchContent`. Lihat [Panduan Build](docs/building.md) untuk daftar preset, opsi CMake, dan troubleshooting lengkap.

### GCC (MinGW UCRT64) — Debug

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
ctest --preset test-debug
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe          # mode interaktif
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --smoke  # smoke check headless/CI
```

### GCC (MinGW UCRT64) — Release

```powershell
cmake --preset gcc-x64-release
cmake --build --preset build-release
ctest --preset test-release
```

### Preset Clang / MSVC

```powershell
cmake --preset clang-x64-debug
cmake --build --preset clang-build-debug
ctest --preset clang-test-debug

cmake --preset msvc-x64-debug
cmake --build --preset msvc-build-debug
ctest --preset msvc-test-debug

# Release test presets juga tersedia: clang-test-release & msvc-test-release
```

## Dokumentasi

- [AGENTS.md](AGENTS.md) — Protokol orkestrasi & aturan kerja
- [Visi Produk](docs/vision.md) — 4 pilar keunikan Arunimesta, *Progressive Disclosure*, & strategi multi-target
- [Arsitektur `aru.ui` & `aru.editor`](docs/ui-editor-architecture.md) — Cetak biru *Custom Zero-Virtualism UI*, wireframe 3 mode, & `ThemeTokens`
- [Panduan Build](docs/building.md) — Prasyarat, preset CMake, target, & troubleshooting
- [Referensi API Base](docs/api/base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](docs/api/math.md) — Dokumentasi lengkap `aru.core:math.*` (Phase 5B)
- [Referensi API Windowing](docs/api/windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](docs/api/graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–4B)
- [Referensi API UI](docs/api/ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*, terpisah dari `aru`)
- [Arsitektur Besar](docs/architecture.md)
- [Roadmap Phase 0–7](docs/roadmap.md)
- [Coding Style](docs/coding-style.md)
