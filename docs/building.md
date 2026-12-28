# Panduan Build, Test, dan Run — Arunimesta Engine

Dokumen ini menjelaskan prasyarat toolchain, opsi dan target CMake, seluruh preset di [CMakePresets.json](../CMakePresets.json), perintah build/test/run, serta troubleshooting khusus **C++23 Named Modules** untuk **Arunimesta Engine**.

---

## 1. Prasyarat Toolchain

| Komponen | Kebutuhan Minimum / Catatan |
| :--- | :--- |
| **CMake** | ≥ **3.28** (wajib untuk dukungan `FILE_SET CXX_MODULES` dan `CMAKE_CXX_SCAN_FOR_MODULES`) |
| **Build Tool** | **Ninja** (untuk preset GCC & Clang) atau **Visual Studio 18 2026** (untuk preset MSVC) |
| **Compiler C++23** | Mendukung **C++23 Named Modules (`.cppm`)** dan `<print>` / `<expected>` / `<format>` (GCC, Clang, atau MSVC) |
| **Vulkan SDK** | **Aktif / Wajib sejak Phase 3A** — dikonfigurasi lewat `find_package(Vulkan REQUIRED)` (tanpa `COMPONENTS Headers`) dan menautkan **`PRIVATE Vulkan::Headers`** (header-only, **tanpa** `vulkan-1.lib`); runtime `vulkan-1.dll` / `libvulkan.so.1` dimuat secara dinamis |
| **Slang Compiler (`slangc`)** | **Wajib sejak Phase 4B** — disediakan oleh Vulkan SDK; ditemukan via `find_program(ARU_SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)` di [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) |
| **VulkanMemoryAllocator (VMA)** | **Wajib sejak Phase 4A (`v3.5.0`)** — diunduh otomatis secara header-only via CMake `FetchContent` (`GIT_SHALLOW TRUE`, `VMA_BUILD_DOCUMENTATION OFF`); membutuhkan **akses jaringan (Git + HTTPS)** saat *configure* pertama kali sebelum cache build terisi |
| **`stb` (`stb_image` & `stb_truetype`)** | **Terpadu sejak Phase 6A (root `CMakeLists.txt`)** — diunduh sekali secara header-only via `FetchContent` (`GIT_TAG master`, `GIT_SHALLOW TRUE`) di [CMakeLists.txt](../CMakeLists.txt). `stb_image_impl.cpp` terisolasi di **`aru_renderer`** (`-w`/`/w`), `stb_truetype_impl.cpp` terisolasi di **`aru_editor`** (`-w`/`/w`). **0 byte** `stb_image`/`stb_truetype` di `aru_core` & `aru_ui`, serta **0 byte** `stb_truetype`/`aru_ui`/`aru_editor_lib` di `aru` & `aru_sandbox.exe` |

### Lingkungan Lokal Terverifikasi

Sebagaimana tercatat di [AGENTS.md](../AGENTS.md):
- `g++ 16.2.0` (MSYS2 UCRT64)
- `cmake 4.5.2`
- `ninja 1.13.2`
- `Vulkan SDK 1.4.363.1` (aktif sejak Phase 3A sebagai `Vulkan::Headers`, tanpa link `vulkan-1.lib`)

---

## 2. Opsi, Konfigurasi & Target CMake

Seluruh konfigurasi berikut mengacu pada [CMakeLists.txt](../CMakeLists.txt), [engine/CMakeLists.txt](../engine/CMakeLists.txt), [shaders/CMakeLists.txt](../shaders/CMakeLists.txt), [apps/sandbox/CMakeLists.txt](../apps/sandbox/CMakeLists.txt), [apps/editor/CMakeLists.txt](../apps/editor/CMakeLists.txt), dan [tests/CMakeLists.txt](../tests/CMakeLists.txt).

### Pengaturan Standar Bahasa Global

- `CMAKE_CXX_STANDARD = 23`, `CMAKE_CXX_STANDARD_REQUIRED = ON`, `CMAKE_CXX_EXTENSIONS = OFF`
- `CMAKE_CXX_SCAN_FOR_MODULES = ON`
- `CMAKE_C_STANDARD = 23`, `CMAKE_C_STANDARD_REQUIRED = ON`, `CMAKE_C_EXTENSIONS = OFF`
- `CMAKE_EXPORT_COMPILE_COMMANDS = ON`

### Opsi CMake

| Opsi | Default | Deskripsi |
| :--- | :--- | :--- |
| `ARU_BUILD_SANDBOX` | `ON` | Membangun executable sandbox (`apps/sandbox`) |
| `ARU_BUILD_EDITOR` | `ON` | Membangun executable editor (`apps/editor` / `aru_editor.exe`) |
| `ARU_BUILD_TESTS` | `ON` | Mengaktifkan `enable_testing()` dan membangun unit test CTest (`tests`) |

### Definisi Preprocessor

| Definisi | Kondisi | Dampak Saat Ini (Phase 3A–6A) |
| :--- | :--- | :--- |
| `ARU_DEBUG=1` | Konfigurasi `Debug` | Default `LogLevel` adalah `LogLevel::Trace`; `ValidationMode::Auto` mengaktifkan Vulkan validation layer |
| `ARU_DEBUG=0` | Selain `Debug` (mis. `Release`) | Default `LogLevel` adalah `LogLevel::Info`; `ValidationMode::Auto` menonaktifkan Vulkan validation layer |
| `ARU_SHADERS_DIR` | Privat pada `aru_sandbox`, `aru_editor`, `aru_core_graphics_tests`, & `aru_renderer_tests` | Diarahkan ke `"${CMAKE_BINARY_DIR}/shaders"` agar runtime menemukan `triangle.spv`, `ui.spv`, dan `sprite2d.spv` hasil kompilasi `aru_shaders` |
| `ARU_ASSETS_DIR` | Privat pada `aru_editor` & `aru_renderer_tests` | Diarahkan ke `"${CMAKE_SOURCE_DIR}/assets"` agar runtime menemukan `assets/icon.png` untuk `Texture2D` dan pengujian `stb_image` |

### Flag & Link per Toolchain (`arunimesta_compiler_options`)

Seluruh toolchain menegakkan **Zero Exceptions** dan **Zero Virtualism / RTTI** secara langsung pada level compiler.

| Kondisi Compiler | Compile Options & Definitions (`CXX`) | Link Libraries / Options |
| :--- | :--- | :--- |
| `MSVC` atau `CMAKE_CXX_COMPILER_FRONTEND_VARIANT == "MSVC"` | `/std:c++latest`, `/utf-8`, `/W4`, `/EHs-c-`, `/GR-`, definisi `_HAS_EXCEPTIONS=0` | — |
| `GNU` (`CMAKE_CXX_COMPILER_ID == "GNU"`) | `-finput-charset=UTF-8`, `-fexec-charset=UTF-8`, `-fno-exceptions`, `-fno-rtti`, `-Wall`, `-Wextra`, `-O0` (khusus `Debug`) | Pada `MINGW`: link `stdc++exp` dan link option `-Wl,--allow-multiple-definition` (khusus `Debug`) |
| `Clang` (`CMAKE_CXX_COMPILER_ID MATCHES "Clang"`, non-MSVC frontend) | `-fno-exceptions`, `-fno-rtti`, `-Wall`, `-Wextra` | — |

### Target CMake

| Target | Tipe | Sumber Utama | Dependensi / Keterangan |
| :--- | :--- | :--- | :--- |
| `arunimesta_compiler_options` | `INTERFACE` | [CMakeLists.txt](../CMakeLists.txt) | Fitur `c_std_23`, `cxx_std_23`, `ARU_DEBUG`, flag compiler (termasuk Zero Exceptions/RTTI), & opsi link MinGW |
| `aru_core` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/core/lib.cppm`, `base/{types,owner,error,flags,log,pool}.cppm`, `math/{types,vec,rect,mat,quat}.cppm`, `windowing/{event,input,dynlib,window,context}.cppm`, `graphics/{types,loader,surface,adapter,sync,swapchain,buffer,image,shader,pipeline,command,queue,device,instance}.cppm`. `PRIVATE`: `sources/core/base/{error,log}.cpp`, `sources/core/windowing/input.cpp`, `sources/core/graphics/vulkan/{loader,surface,adapter,sync,swapchain,buffer,image,shader,pipeline,command,queue,device,instance}_vulkan.cpp` dan `vma_impl.cpp` (dengan header internal GMF `vulkan_internal.hpp` & `vma_internal.hpp`), serta di bawah `if(WIN32)`: `sources/core/windowing/win32/{dynlib,window,context}_win32.cpp`. Include `SYSTEM PRIVATE` untuk header VMA `v3.5.0`, link `PUBLIC arunimesta_compiler_options`, `PRIVATE Vulkan::Headers` (header-only tanpa `vulkan-1.lib`); pada `WIN32`: link `PRIVATE user32`. |
| `aru_renderer` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/renderer/lib.cppm`, `graph/render_graph.cppm`, `render2d/{camera2d,texture2d,sprite_batch}.cppm`. `PRIVATE`: `sources/renderer/graph/render_graph.cpp`, `stb_image_impl.cpp` (`-w`/`/w`), `render2d/{texture2d,sprite_batch}.cpp`. Include `SYSTEM PRIVATE "${stb_SOURCE_DIR}"`, link `PUBLIC aru_core`. **0 byte** `stb_truetype`/`aru_ui`/`aru_editor_lib`. |
| `aru` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/aru.cppm` (me-re-export `aru.core` dan `aru.renderer`). Link `PUBLIC aru_core aru_renderer` (**0-byte isolation:** tidak menautkan `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`). |
| `aru_ui` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/ui/{lib,types,theme,layout,command,context,widgets}.cppm`. `PRIVATE`: `sources/ui/{layout,command,context,widgets}.cpp`. Link `PUBLIC aru_core`. Terisolasi penuh dari facade `aru` (0 byte di build game), 0 byte `stb_image`/`stb_truetype`, dan 100% *headless* tanpa referensi `aru::graphics`. |
| `aru_editor_lib` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/editor/{lib,types,workspace}.cppm`. `PRIVATE`: `sources/editor/workspace.cpp`. Link `PUBLIC aru_core aru_renderer aru_ui`. Terisolasi penuh dari facade `aru` / `aru_sandbox.exe` (0 byte di build game) dan **0** referensi langsung ke `aru::graphics`. |
| `aru_shaders` | Custom Target (`ALL`) | [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) | Mengompilasi `shaders/triangle.slang` → `triangle.spv`, `shaders/ui.slang` → `ui.spv`, dan `shaders/sprite2d.slang` → `sprite2d.spv` di `${CMAKE_BINARY_DIR}/shaders/` menggunakan `ARU_SLANGC_EXECUTABLE` (`slangc`). |
| `aru_sandbox` | Executable | [apps/sandbox/CMakeLists.txt](../apps/sandbox/CMakeLists.txt) | `main.cpp`. Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"`). Link `PRIVATE aru` (**tidak** menautkan `aru_ui`, `aru_editor_lib`, maupun `stb_truetype` — 0 byte tooling/font rasterizer). Dibangun bila `ARU_BUILD_SANDBOX=ON`. Mendukung mode interaktif (animated RGB *First Triangle*) dan `--smoke`. |
| `aru_editor` | Executable | [apps/editor/CMakeLists.txt](../apps/editor/CMakeLists.txt) | `main.cpp`, `stb_truetype_impl.cpp` (`-w` / `/w`), serta header lokal `font_ttf.hpp` & `font8x16.hpp`. Include `SYSTEM PRIVATE "${stb_SOURCE_DIR}"` (dari `FetchContent(stb)` root). Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR` & `ARU_ASSETS_DIR`). Link `PRIVATE aru_editor_lib aru_ui aru_core`. Dibangun bila `ARU_BUILD_EDITOR=ON`. Mendukung mode interaktif (`1280×720`, *live* `RenderGraph` + `SpriteBatch` + `Camera2D` + *offscreen First Triangle*) dan `--smoke` (`frames=10`, `font=TTF`, `totalDrawCalls=3`). |
| `aru_core_base_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_base_tests.cpp`. Link `PRIVATE aru`. Didaftarkan via `add_test(NAME aru_core_base_tests COMMAND aru_core_base_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_core_windowing_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_windowing_tests.cpp`. Link `PRIVATE aru`. Didaftarkan via `add_test(NAME aru_core_windowing_tests COMMAND aru_core_windowing_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_core_graphics_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_graphics_tests.cpp`. Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"`). Link `PRIVATE aru`. Didaftarkan via `add_test(NAME aru_core_graphics_tests COMMAND aru_core_graphics_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_core_math_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_math_tests.cpp`. Link `PRIVATE aru`. Didaftarkan via `add_test(NAME aru_core_math_tests COMMAND aru_core_math_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_renderer_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `renderer_tests.cpp`. Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR` & `ARU_ASSETS_DIR`). Link `PRIVATE aru`. Didaftarkan via `add_test(NAME aru_renderer_tests COMMAND aru_renderer_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_ui_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `ui_tests.cpp`. Link `PRIVATE aru_ui` (*headless*, tanpa window/GPU/shader). Didaftarkan via `add_test(NAME aru_ui_tests COMMAND aru_ui_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |
| `aru_editor_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `editor_tests.cpp`. Link `PRIVATE aru_editor_lib aru_ui aru_core` (*headless*, tanpa window/GPU/shader). Didaftarkan via `add_test(NAME aru_editor_tests COMMAND aru_editor_tests)`. Dibangun bila `ARU_BUILD_TESTS=ON`. |

### Kompilasi Shader Slang (`slangc` → SPIR-V)

Sejak **Phase 4B** (diperluas pada **Phase 5C** dan **Phase 6A**), [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) mengotomatisasi kompilasi shader **Slang** ke **SPIR-V** melalui target `aru_shaders`:

- **Pencarian Compiler:** `find_program(ARU_SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)` — pastikan variabel lingkungan `VULKAN_SDK` menunjuk ke instalasi Vulkan SDK yang menyertakan `slangc` (atau pastikan `slangc` tersedia di `PATH`).
- **Flag Kompilasi `triangle.slang` → `triangle.spv`:**
  ```text
  -target spirv -profile spirv_1_6 -emit-spirv-directly -fvk-use-entrypoint-name
  ```
- **Flag Kompilasi `ui.slang` → `ui.spv` *(Phase 5C)* & `sprite2d.slang` → `sprite2d.spv` *(Phase 6A)*:**
  ```text
  -target spirv -profile spirv_1_6 -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type -emit-spirv-directly -fvk-use-entrypoint-name
  ```
  Flag `-capability` eksplisit diberikan karena penggunaan `NonUniformResourceIndex` memicu peringatan union capability implisit `E41012` pada `slangc`; SPIR-V hasil emisi tetap hanya memakai kapabilitas inti Vulkan 1.3.
- **Input & Output:** Mengompilasi [shaders/triangle.slang](../shaders/triangle.slang) ke `${CMAKE_BINARY_DIR}/shaders/triangle.spv`, [shaders/ui.slang](../shaders/ui.slang) ke `${CMAKE_BINARY_DIR}/shaders/ui.spv`, dan [shaders/sprite2d.slang](../shaders/sprite2d.slang) ke `${CMAKE_BINARY_DIR}/shaders/sprite2d.spv` (direktori dibuat otomatis sebelum kompilasi; hanya dikompilasi ulang bila file `.slang` terkait berubah).
- **Integrasi Target:** Target `aru_sandbox`, `aru_editor`, `aru_core_graphics_tests`, dan `aru_renderer_tests` mendeklarasikan `add_dependencies(<target> aru_shaders)` serta `ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"`. Target `aru_editor` dan `aru_renderer_tests` turut menambahkan `ARU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"`.
- **Modul & Implementasi Grafis:** Interface publik bebas backend berada di `engine/modules/core/graphics/{image,shader,pipeline}.cppm`, sementara implementasi Vulkan berada di `engine/sources/core/graphics/vulkan/{image,shader,pipeline}_vulkan.cpp`.

### Integrasi VulkanMemoryAllocator (`v3.5.0`)

Sejak **Phase 4A**, [engine/CMakeLists.txt](../engine/CMakeLists.txt) mengintegrasikan **VulkanMemoryAllocator `v3.5.0`** secara header-only untuk manajemen alokasi buffer GPU tanpa menautkan `vulkan-1.lib`:

- **`FetchContent`:**
  - `VMA_BUILD_DOCUMENTATION` dipaksa `OFF` (`CACHE BOOL "" FORCE`).
  - `GIT_REPOSITORY`: `https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git`
  - `GIT_TAG`: `v3.5.0` dengan `GIT_SHALLOW TRUE`.
  - Membutuhkan **akses jaringan** (Git/HTTPS ke GitHub) saat *configure* pertama kali untuk setiap direktori build baru sebelum source VMA tersimpan di cache `_deps/`.
- **Isolasi Include (`SYSTEM PRIVATE`):** Direktori `"${vulkanmemoryallocator_SOURCE_DIR}/include"` hanya dipasang sebagai `SYSTEM PRIVATE` pada target `aru_core`, sehingga tidak bocor ke target konsumen (`aru`, `aru_sandbox`, `tests`).
- **Header & Unit Implementasi Privat:**
  - `engine/headers/core/graphics/vulkan/vma_internal.hpp` meng-`#include "vulkan_internal.hpp"`, menetapkan `VMA_STATIC_VULKAN_FUNCTIONS 0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS 0`, dan `VMA_VULKAN_VERSION 1004000`, lalu meng-`#include <vk_mem_alloc.h>`. Seluruh pointer fungsi Vulkan dipasok secara eksplisit dari tabel dispatch dinamis internal (`DeviceDispatch` / `InstanceDispatch`) saat pembuatan alokator di `device_vulkan.cpp`.
  - `engine/sources/core/graphics/vulkan/vma_impl.cpp` mendefinisikan `VMA_IMPLEMENTATION` dan meng-`#include "vma_internal.hpp"` sebagai translation unit terpisah dengan **warning suppression lokal per-file** (`COMPILE_OPTIONS "/w"` pada MSVC / MSVC frontend, atau `"-w"` pada GCC/Clang) agar kode engine tetap terkompilasi ketat di bawah `/W4` atau `-Wall -Wextra`.
- **Modul & Implementasi Buffer:** Interface publik bebas backend berada di `engine/modules/core/graphics/buffer.cppm`, sementara implementasi VMA untuk alokasi, `writeBuffer`/`readBuffer`, `uploadBufferData`, *deferred destruction*, dan `memoryStats()` berada di `engine/sources/core/graphics/vulkan/buffer_vulkan.cpp`.

### Integrasi Bersama `stb` (`stb_image` di `aru_renderer` & `stb_truetype` di `aru_editor`)

Sejak **Phase 6A**, deklarasi `FetchContent(stb)` disatukan di root [CMakeLists.txt](../CMakeLists.txt) sehingga sumber header-only **`stb`** hanya diunduh **satu kali** per direktori build:

- **`FetchContent` (root `CMakeLists.txt`):**
  - `GIT_REPOSITORY`: `https://github.com/nothings/stb.git`
  - `GIT_TAG`: `master` dengan `GIT_SHALLOW TRUE`.
- **Pemisahan Isolasi Ketat per Target:**
  - **`aru_renderer`:** hanya memasang `"${stb_SOURCE_DIR}"` sebagai `SYSTEM PRIVATE` dan mengompilasi [engine/sources/renderer/stb_image_impl.cpp](../engine/sources/renderer/stb_image_impl.cpp) (`-w` / `/w`, `stbi_set_flip_vertically_on_load(0)`) — tersembunyi penuh di balik `aru::render2d::detail::decodeRgba8FromFile()` / `decodeRgba8FromMemory()`.
  - **`aru_editor`:** hanya memasang `"${stb_SOURCE_DIR}"` sebagai `SYSTEM PRIVATE` dan mengompilasi [apps/editor/sources/stb_truetype_impl.cpp](../apps/editor/sources/stb_truetype_impl.cpp) (`-w` / `/w`) untuk atlas font **`512×512` 2×2 oversampled** lewat [apps/editor/headers/font_ttf.hpp](../apps/editor/headers/font_ttf.hpp) dengan fallback otomatis ke bitmap monokrom [apps/editor/headers/font8x16.hpp](../apps/editor/headers/font8x16.hpp).
  - **0-Byte Guarantees:** Target **`aru_core`** dan **`aru_ui`** memiliki **0 byte** `stb_image` maupun `stb_truetype`. Target **`aru`** dan **`aru_sandbox.exe`** memiliki **0 byte** `stb_truetype`, `aru_ui`, maupun `aru_editor_lib`.

---

## 3. Referensi Lengkap CMake Presets

[CMakePresets.json](../CMakePresets.json) menggunakan skema **versi 8** (`cmakeMinimumRequired: 3.28.0`). Seluruh `configurePresets` saat ini memiliki kondisi `hostSystemName == "Windows"`.

### `configurePresets`

Base preset tersembunyi (`hidden: true`):

| Preset Base | Generator | Compiler C / C++ | `binaryDir` | `installDir` |
| :--- | :--- | :--- | :--- | :--- |
| `msvc-base` | `Visual Studio 18 2026` (`x64`) | Default MSVC | `${sourceDir}/build/${presetName}` | `${sourceDir}/build/install/${presetName}` |
| `clang-base` | `Ninja` (`x64`, `host=x64` external) | `clang` / `clang++` | `${sourceDir}/build/${presetName}` | `${sourceDir}/build/install/${presetName}` |
| `gcc-base` | `Ninja` (`x64`, `host=x64` external) | `gcc` / `g++` | `${sourceDir}/build/${presetName}` | `${sourceDir}/build/install/${presetName}` |

Preset konfigurasi publik:

| Nama Preset | Inherits | Tipe Build / Multi-Config | Catatan |
| :--- | :--- | :--- | :--- |
| `msvc-x64-debug` | `msvc-base` | Multi-config (`Debug;Release`) | Visual Studio 18 2026 x64 |
| `msvc-x64-release` | `msvc-base` | Multi-config (`Debug;Release`) | Visual Studio 18 2026 x64 |
| `clang-x64-debug` | `clang-base` | `CMAKE_BUILD_TYPE=Debug` | Ninja + `clang`/`clang++` |
| `clang-x64-release` | `clang-base` | `CMAKE_BUILD_TYPE=Release` | Ninja + `clang`/`clang++` |
| `gcc-x64-debug` | `gcc-base` | `CMAKE_BUILD_TYPE=Debug` | Ninja + `gcc`/`g++` |
| `gcc-x64-release` | `gcc-base` | `CMAKE_BUILD_TYPE=Release` | Ninja + `gcc`/`g++` |

> **Catatan:** Pada `clang-x64-debug` dan `clang-x64-release`, deskripsi di `CMakePresets.json` sudah selaras dengan `clang-base`: **`Clang (clang/clang++) and Ninja`** (`CMAKE_C_COMPILER=clang`, `CMAKE_CXX_COMPILER=clang++`).

### `buildPresets`

| Nama Preset | `configurePreset` | `configuration` |
| :--- | :--- | :--- |
| `msvc-build-debug` | `msvc-x64-debug` | `Debug` |
| `msvc-build-release` | `msvc-x64-release` | `Release` |
| `clang-build-debug` | `clang-x64-debug` | `Debug` |
| `clang-build-release` | `clang-x64-release` | `Release` |
| `build-debug` | `gcc-x64-debug` | `Debug` |
| `build-release` | `gcc-x64-release` | `Release` |

> **Perhatikan penamaan:** Preset build untuk GCC adalah **`build-debug`** dan **`build-release`** (tanpa prefiks `gcc-`).

### `testPresets`

Seluruh preset test mengaktifkan `output.outputOnFailure = true`.

| Nama Preset | `configurePreset` | `configuration` |
| :--- | :--- | :--- |
| `test-debug` | `gcc-x64-debug` | *(single-config)* |
| `test-release` | `gcc-x64-release` | *(single-config)* |
| `clang-test-debug` | `clang-x64-debug` | *(single-config)* |
| `clang-test-release` | `clang-x64-release` | *(single-config)* |
| `msvc-test-debug` | `msvc-x64-debug` | `Debug` |
| `msvc-test-release` | `msvc-x64-release` | `Release` |

### `workflowPresets`

Seluruh workflow menjalankan langkah `configure` diikuti `build` (**belum** mencakup langkah `test`):

| Nama Workflow | Langkah 1 (`configure`) | Langkah 2 (`build`) |
| :--- | :--- | :--- |
| `msvc-x64-debug` | `msvc-x64-debug` | `msvc-build-debug` |
| `msvc-x64-release` | `msvc-x64-release` | `msvc-build-release` |
| `clang-x64-debug` | `clang-x64-debug` | `clang-build-debug` |
| `clang-x64-release` | `clang-x64-release` | `clang-build-release` |
| `gcc-x64-debug` | `gcc-x64-debug` | `build-debug` |
| `gcc-x64-release` | `gcc-x64-release` | `build-release` |

---

## 4. Perintah Configure, Build, Test, dan Run

### 4.1 GCC (MinGW UCRT64) — Debug

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
ctest --preset test-debug

# Jalankan sandbox, editor (mode interaktif / smoke) & unit test langsung
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --smoke
.\build\gcc-x64-debug\apps\editor\aru_editor.exe
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke
.\build\gcc-x64-debug\tests\aru_core_base_tests.exe
.\build\gcc-x64-debug\tests\aru_core_windowing_tests.exe
.\build\gcc-x64-debug\tests\aru_core_graphics_tests.exe
.\build\gcc-x64-debug\tests\aru_core_math_tests.exe
.\build\gcc-x64-debug\tests\aru_renderer_tests.exe
.\build\gcc-x64-debug\tests\aru_ui_tests.exe
.\build\gcc-x64-debug\tests\aru_editor_tests.exe
```

Atau ringkas configure + build memakai workflow:

```powershell
cmake --workflow --preset gcc-x64-debug
ctest --preset test-debug
```

### 4.2 GCC (MinGW UCRT64) — Release

```powershell
cmake --preset gcc-x64-release
cmake --build --preset build-release
ctest --preset test-release

.\build\gcc-x64-release\apps\sandbox\aru_sandbox.exe --smoke
.\build\gcc-x64-release\apps\editor\aru_editor.exe --smoke
.\build\gcc-x64-release\tests\aru_core_base_tests.exe
.\build\gcc-x64-release\tests\aru_core_windowing_tests.exe
.\build\gcc-x64-release\tests\aru_core_graphics_tests.exe
.\build\gcc-x64-release\tests\aru_core_math_tests.exe
.\build\gcc-x64-release\tests\aru_renderer_tests.exe
.\build\gcc-x64-release\tests\aru_ui_tests.exe
.\build\gcc-x64-release\tests\aru_editor_tests.exe
```

### 4.3 Clang — Debug & Release

```powershell
# Debug
cmake --preset clang-x64-debug
cmake --build --preset clang-build-debug
ctest --preset clang-test-debug
.\build\clang-x64-debug\apps\sandbox\aru_sandbox.exe --smoke

# Release
cmake --preset clang-x64-release
cmake --build --preset clang-build-release
ctest --preset clang-test-release
.\build\clang-x64-release\apps\sandbox\aru_sandbox.exe --smoke
```

### 4.4 MSVC (Visual Studio 18 2026) — Debug & Release

```powershell
# Debug
cmake --preset msvc-x64-debug
cmake --build --preset msvc-build-debug
ctest --preset msvc-test-debug
.\build\msvc-x64-debug\apps\sandbox\Debug\aru_sandbox.exe --smoke

# Release
cmake --preset msvc-x64-release
cmake --build --preset msvc-build-release
ctest --preset msvc-test-release
.\build\msvc-x64-release\apps\sandbox\Release\aru_sandbox.exe --smoke
```

### 4.5 Mode CLI `aru_sandbox.exe`

Berdasarkan [apps/sandbox/sources/main.cpp](../apps/sandbox/sources/main.cpp):

| Mode / Argumen | Perilaku |
| :--- | :--- |
| `aru_sandbox.exe` *(tanpa argumen)* | **Mode Interaktif:** membuka window terlihat (`1280×720`, resizable, centered, High-DPI, judul `"Arunimesta Sandbox — Phase 4B"`), mem-bootstrap graphics Vulkan (`createInstance` → `createSurface` → `selectBestAdapter` → `createDevice` → `createSwapchain` → `createTimelineSemaphore` → 2 slot `CommandPool`/`CommandBuffer`/`BinarySemaphore` → vertex buffer `GpuOnly` + `deviceAddress` → shader `triangle.spv` & graphics pipeline *Dynamic Rendering*), memanggil `device.collectDeferredDestructions()` setiap iterasi loop, merender **animated RGB *First Triangle*** via *BDA vertex pulling* & *push constants* (`time`, `aspectRatio`, `vertexBufferAddress`) dengan 2 *frames-in-flight* yang tahan resize (termasuk recreasi pipeline bila format swapchain berubah) dan menjeda rendering saat window minimized (`0×0`), mencatat event window/keyboard/mouse/scroll ke log, menjalankan `device.waitIdle()`, menghancurkan resource triangle serta memeriksa `validationErrorCount() == 0`, menghancurkan objek graphics sebelum `Window`/`Context`, dan keluar bersih saat tombol close atau `Escape` ditekan. |
| `aru_sandbox.exe --smoke` | **Mode Smoke (Headless/CI):** membuat window tersembunyi `640×360`, menjalankan 3× `pollEvents()`, menguji `setTitle()`, memvalidasi `nativeSurfaceHandle()`, memuat `kernel32.dll` via `loadDynLib()` dan memanggil `GetCurrentProcessId`, merender **7 frame *First Triangle*** 2 *frames-in-flight* di dalam *inner scope* (5 frame → `swapchain.recreate()` eksplisit + penyesuaian format pipeline → 2 frame → `device.waitIdle()`), menghancurkan resource triangle, melakukan pengecekan *zero-leak* (`pipelineCount() == 0`, `shaderCount() == 0`, `bufferCount() == 0`, `memoryStats().allocationCount == 0`), memverifikasi `validationErrorCount() == 0` dan `validationWarningCount() == 0`, menguji `requestClose()`/`shouldClose()`, menghancurkan window, mencetak log `"Phase 4B Triangle smoke ok ..."` dan `"Smoke passed ..."`, lalu keluar dengan exit code `0`. |

### 4.6 Hasil Verifikasi Terbaru (Phase 6A)

| Pemeriksaan | Hasil |
| :--- | :--- |
| **Build Debug & Release** | **0 error, 0 warning** |
| **CTest Suites (7/7 lulus)** | **52/52 unit tests PASS** (`aru_core_base_tests` **8/8**, `aru_core_windowing_tests` **8/8**, `aru_core_graphics_tests` **14/14**, `aru_core_math_tests` **5/5**, `aru_renderer_tests` **4/4**, `aru_ui_tests` **10/10**, `aru_editor_tests` **3/3**) |
| **Vulkan Validation & Leak Check (`aru_renderer_tests`)** | **1.024 sprite dalam 1 GPU draw call** (pertumbuhan dinamis buffer `256 → 1024`), **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `bindless=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `pending=0`, `allocations=0`) |
| **Vulkan Validation & Leak Check (`aru_sandbox.exe --smoke`)** | **7 frame *First Triangle* + 1× swapchain recreate**, **0 Vulkan validation errors**, **0 warnings**, `pipelineCount=0`, `shaderCount=0`, `bufferCount=0`, `allocationCount=0` |
| **Vulkan Validation & Leak Check (`aru_editor.exe --smoke`)** | **10 frame *live* `RenderGraph` + `SpriteBatch` (`spriteCountTarget=1024`, `hasIconTexture=true`) + UI SDF bindless (`totalDrawCalls=3`) + uji disable/undo `Sprite2DPass` + 1× swapchain recreate**, exit `0`, **`font=TTF`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`) |
| **Isolasi Runtime (`0 byte` tooling & `stb`)** | `aru_core` & `aru_ui`: **0 byte** `stb_image`/`stb_truetype`. `aru` & `aru_sandbox.exe`: **0 byte** `stb_truetype`, `aru_ui`, maupun `aru_editor_lib`. `engine/modules/editor/` memiliki **0** referensi langsung ke `aru::graphics` |

### 4.7 Menonaktifkan Sandbox, Editor, atau Unit Tests

```powershell
cmake --preset gcc-x64-debug -DARU_BUILD_SANDBOX=OFF -DARU_BUILD_EDITOR=OFF -DARU_BUILD_TESTS=OFF
cmake --build --preset build-debug
```

---

## 5. Catatan Penting MinGW (MSYS2 UCRT64)

1. **`stdc++exp` untuk `<print>`:** Implementasi `aru.core:base.Log` memakai `std::println` (`<print>`). Pada GCC MinGW, simbol `<print>` berada di pustaka tambahan `stdc++exp`, sehingga [CMakeLists.txt](../CMakeLists.txt) secara otomatis menambahkan `target_link_libraries(arunimesta_compiler_options INTERFACE stdc++exp)`.
2. **`-Wl,--allow-multiple-definition` pada Debug:** Dikonfigurasi khusus pada blok `if(MINGW)` untuk build `Debug` dengan `-O0` guna menghindari konflik simbol duplikat antar-unit modul/template saat debug build di MinGW.
3. **Encoding UTF-8:** Build GNU meneruskan `-finput-charset=UTF-8` dan `-fexec-charset=UTF-8` khusus untuk kompilasi `CXX`.
4. **Target di luar `arunimesta_compiler_options`:** Pastikan target executable/library baru selalu menautkan `aru` atau `aru_core` (yang meneruskan `arunimesta_compiler_options` secara `PUBLIC`) agar konfigurasi MinGW dan `ARU_DEBUG` ikut diwariskan.

---

## 6. Troubleshooting C++23 Named Modules

### Cache BMI / Dependency Scan Basi
- **Gejala:** Error BMI (*Built Module Interface*) tidak cocok, modul tidak ditemukan, atau error aneh setelah mengubah urutan `import`/`export`, mengganti nama partisi, atau memperbarui compiler.
- **Solusi:** Hapus direktori build preset terkait (mis. `build\gcc-x64-debug`), lalu jalankan configure dan build ulang:
  ```powershell
  Remove-Item -Recurse -Force .\build\gcc-x64-debug
  cmake --preset gcc-x64-debug
  cmake --build --preset build-debug
  ```

### Validasi Manual `g++ -fmodules` (Jangan Kotori Repo dengan `gcm.cache`)
- Saat menjalankan uji sintaks `g++ -std=c++23 -fmodules` secara manual di luar direktori build CMake, jalankan dari direktori sementara (`$env:TEMP`) agar folder `gcm.cache` tidak tercipta di dalam repositori:
  ```powershell
  Push-Location $env:TEMP
  g++ -std=c++23 -fmodules -fsyntax-only C:\Codebase\arunimesta\engine\modules\core\base\types.cppm
  Pop-Location
  ```

### Error `std::print` / `std::println` Tidak Ter-resolve di MinGW
- Pastikan konfigurasi memakai `CMakeLists.txt` proyek ini sehingga `stdc++exp` tertaut melalui `arunimesta_compiler_options`, serta gunakan MSYS2 **UCRT64** GCC yang sudah berada di `PATH`.

### Error Compiler atau Generator Tidak Ditemukan
- Pastikan `cmake`, `ninja`, dan `gcc`/`g++` (atau `clang`/`clang++`) tersedia di `PATH` pada sesi PowerShell saat ini.
- Untuk preset `msvc-*`, pastikan Visual Studio 18 2026 beserta workload C++ x64 sudah terpasang.

### File `.cppm` / `.cpp` Baru Tidak Dikenali
- Setiap module interface unit (`.cppm`) wajib didaftarkan pada blok `PUBLIC FILE_SET CXX_MODULES` di [engine/CMakeLists.txt](../engine/CMakeLists.txt), dan unit implementasi (`.cpp`) pada blok `PRIVATE`.
- Bila menambahkan *module partition* baru pada `aru.core`, jangan lupa menambahkan `export import :<PartitionName>;` di [engine/modules/core/lib.cppm](../engine/modules/core/lib.cppm).

---

## 7. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Protokol orkestrasi, toolchain lokal, & Definition of Done
- [Referensi API Base](api/base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](api/math.md) — Dokumentasi lengkap `aru.core:math.*` (Phase 5B)
- [Referensi API Windowing](api/windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](api/graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–5C)
- [Referensi API Renderer](api/renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `Camera2D`, `Texture2D`, `SpriteBatch`)
- [Referensi API UI](api/ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*, terpisah dari `aru`)
- [Referensi API Editor](api/editor.md) — Dokumentasi lengkap `aru.editor` & `apps/editor` (`aru_editor.exe`)
- [Arsitektur Besar](architecture.md) — Desain 5-layer & model modul C++23
- [Coding Style](coding-style.md) — Konvensi penamaan, formatting, & anatomi file `.cppm`/`.cpp`
- [Roadmap Phase 0–7](roadmap.md) — Tahapan pengembangan & kebutuhan dependensi per fase
