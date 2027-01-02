# Panduan Build, Test, dan Run — Arunimesta Engine

Dokumen ini menjelaskan prasyarat toolchain, opsi dan target CMake, seluruh preset di [CMakePresets.json](../CMakePresets.json), perintah build/test/run, serta troubleshooting khusus **C++26 Named Modules (GCC)** untuk **Arunimesta Engine**.

---

## 1. Prasyarat Toolchain

| Komponen | Kebutuhan Minimum / Catatan |
| :--- | :--- |
| **CMake** | ≥ **3.28** (wajib untuk dukungan `FILE_SET CXX_MODULES` dan `CMAKE_CXX_SCAN_FOR_MODULES`) |
| **Build Tool** | **Ninja** (seluruh preset menggunakan generator `Ninja`) |
| **Compiler C++26** | **GCC** saja (`CMAKE_CXX_COMPILER_ID STREQUAL "GNU"` — [CMakeLists.txt](../CMakeLists.txt) mengeluarkan `FATAL_ERROR` untuk compiler lain); mendukung **C++26 Named Modules (`.cppm`)**, `<print>`, `<expected>`, dan `<format>` |
| **Vulkan SDK** | **Wajib** — dikonfigurasi lewat `find_package(Vulkan REQUIRED)` dan menautkan **`PRIVATE Vulkan::Headers`** (header-only, **tanpa** `vulkan-1.lib`); runtime `vulkan-1.dll` / `libvulkan.so.1` dimuat secara dinamis |
| **Slang Compiler (`slangc`)** | **Wajib** — ditemukan via `find_program(ARU_SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" REQUIRED)` di [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) |
| **VulkanMemoryAllocator (VMA)** | **Wajib (`v3.5.0`)** — diunduh otomatis secara header-only via CMake `FetchContent` (`GIT_SHALLOW TRUE`, `VMA_BUILD_DOCUMENTATION OFF`); membutuhkan **akses jaringan (Git + HTTPS)** saat *configure* pertama kali sebelum cache `_deps/` terisi |
| **miniaudio** | **Wajib (`0.11.26`)** — single-header audio engine (WASAPI/WAV/MP3/FLAC/spatial) diunduh via CMake `FetchContent` di `engine/CMakeLists.txt` (`GIT_SHALLOW TRUE`); terisolasi penuh di `engine/sources/core/audio/miniaudio_impl.cpp` (`-w`) |
| **`stb` (`stb_image` & opsional `stb_truetype`/`stb_image_write`)** | **Terpadu di root [CMakeLists.txt](../CMakeLists.txt)** — diunduh sekali secara header-only via `FetchContent` (`GIT_TAG master`, `GIT_SHALLOW TRUE`). `stb_image_impl.cpp` terisolasi di **`aru_renderer`** (`-w`); `stb_truetype_impl.cpp` dan `stb_image_write_impl.cpp` hanya ada di target opsional **`aru_editor`** (`-w`). **0 byte** `stb_image`/`stb_truetype` di `aru_core` & `aru_ui`, serta **0 byte** `stb_truetype`/`stb_image_write`/`aru_ui`/`aru_editor_lib` di `aru` & `aru_sandbox.exe` |

### Lingkungan Lokal Terverifikasi

Sebagaimana tercatat di [AGENTS.md](../AGENTS.md):
- `g++ 16.2.0` (MSYS2 UCRT64)
- `cmake 4.5.2`
- `ninja 1.13.2`
- `Vulkan SDK 1.4.363.1` (sebagai `Vulkan::Headers`, tanpa link `vulkan-1.lib`)

---

## 2. Opsi, Konfigurasi & Target CMake

Seluruh konfigurasi berikut mengacu pada [CMakeLists.txt](../CMakeLists.txt), [engine/CMakeLists.txt](../engine/CMakeLists.txt), [shaders/CMakeLists.txt](../shaders/CMakeLists.txt), [apps/sandbox/CMakeLists.txt](../apps/sandbox/CMakeLists.txt), [apps/editor/CMakeLists.txt](../apps/editor/CMakeLists.txt), dan [tests/CMakeLists.txt](../tests/CMakeLists.txt).

### Pengaturan Standar Bahasa Global

- `CMAKE_CXX_STANDARD = 26`, `CMAKE_CXX_STANDARD_REQUIRED = ON`, `CMAKE_CXX_EXTENSIONS = OFF`
- `CMAKE_CXX_SCAN_FOR_MODULES = ON`
- `CMAKE_C_STANDARD = 23`, `CMAKE_C_STANDARD_REQUIRED = ON`, `CMAKE_C_EXTENSIONS = OFF`
- `CMAKE_EXPORT_COMPILE_COMMANDS = ON`

### Opsi CMake

| Opsi | Default | Deskripsi |
| :--- | :--- | :--- |
| `ARU_BUILD_SANDBOX` | `ON` | Membangun executable sandbox (`apps/sandbox`) |
| `ARU_BUILD_UI` | `OFF` | Membangun library `aru_ui` dan unit test `aru_ui_tests` |
| `ARU_BUILD_EDITOR` | `OFF` | Membangun `aru_editor_lib`, executable `aru_editor` (`apps/editor`), dan `aru_editor_tests`. Bila `ON`, CMake otomatis menyetel `ARU_BUILD_UI=ON` |
| `ARU_BUILD_TESTS` | `ON` | Mengaktifkan `enable_testing()` dan membangun unit test CTest (`tests`) |

### Definisi Preprocessor

| Definisi | Kondisi / Target | Dampak |
| :--- | :--- | :--- |
| `ARU_DEBUG=1` | Konfigurasi `Debug` | Default `LogLevel` adalah `LogLevel::Trace`; `ValidationMode::Auto` mengaktifkan Vulkan validation layer |
| `ARU_DEBUG=0` | Selain `Debug` (mis. `Release`) | Default `LogLevel` adalah `LogLevel::Info`; `ValidationMode::Auto` menonaktifkan Vulkan validation layer |
| `ARU_SHADERS_DIR` | `PRIVATE` pada `aru_sandbox`, `aru_editor`, `aru_core_graphics_tests`, `aru_renderer_tests` | `"${CMAKE_BINARY_DIR}/shaders"` untuk menemukan file `.spv` hasil kompilasi `aru_shaders` |
| `ARU_ASSETS_DIR` | `PRIVATE` pada `aru_sandbox`, `aru_editor`, `aru_renderer_tests` | `"${CMAKE_SOURCE_DIR}/assets"` untuk menemukan aset runtime (mis. `assets/icon.png`) |
| `ARU_SHADERS_SOURCE_DIR` | `PRIVATE` pada `aru_editor` (opsional) | `"${CMAKE_SOURCE_DIR}/shaders"` untuk *live shader hot-reload* |
| `ARU_SLANGC_EXECUTABLE` | `PRIVATE` pada `aru_editor` (opsional) | Path executable `slangc` untuk rekompilasi shader dari editor |
| `ARU_RUNTIME_EXECUTABLE` | `PRIVATE` pada `aru_editor` (opsional) | `"$<TARGET_FILE:aru_sandbox>"` untuk meluncurkan standalone `Play Scene` |

### Flag & Link Compiler (`arunimesta_compiler_options`)

Seluruh target mewarisi `arunimesta_compiler_options` (`INTERFACE`) yang menegakkan **GCC-only**, **Zero Exceptions**, dan **Zero Virtualism / RTTI**:

- Fitur bahasa: `c_std_23`, `cxx_std_26`.
- Validasi compiler: `if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU") message(FATAL_ERROR "Arunimesta Engine currently targets GCC (C++26) only.")`.
- Compile options (`CXX`): `-finput-charset=UTF-8`, `-fexec-charset=UTF-8`, `-fno-exceptions`, `-fno-rtti`.
- Compile options (C & CXX): `-Wall`, `-Wextra`, serta `-O0` khusus konfigurasi `Debug`.
- Pada `MINGW`: link library `stdc++exp` (untuk `<print>`) dan link option `-Wl,--allow-multiple-definition` khusus konfigurasi `Debug`.

### Target CMake

| Target | Tipe | Sumber Utama | Dependensi / Keterangan |
| :--- | :--- | :--- | :--- |
| `arunimesta_compiler_options` | `INTERFACE` | [CMakeLists.txt](../CMakeLists.txt) | `c_std_23`, `cxx_std_26`, `ARU_DEBUG`, flag GCC Zero Exceptions/RTTI, & opsi link MinGW |
| `aru_core` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/core/lib.cppm`, `base/{types,handle,error,flags,log,pool}.cppm`, `math/{types,vec,rect,mat,quat}.cppm`, `windowing/{event,input,dynlib,window,context}.cppm`, `graphics/{types,loader,surface,adapter,sync,swapchain,buffer,image,shader,pipeline,command,queue,device,instance}.cppm`. `PRIVATE`: `sources/core/base/{error,log}.cpp`, `sources/core/windowing/input.cpp`, `sources/core/graphics/vulkan/{loader,surface,adapter,sync,swapchain,buffer,image,shader,pipeline,command,queue,device,instance}_vulkan.cpp`, `vma_impl.cpp` (`-w`), serta di bawah `if(WIN32)`: `sources/core/windowing/win32/{dynlib,window,context}_win32.cpp`. Include `SYSTEM PRIVATE` untuk VMA `v3.5.0`; link `PUBLIC arunimesta_compiler_options`, `PRIVATE Vulkan::Headers`; pada `WIN32`: link `PRIVATE user32 gdi32`. |
| `aru_renderer` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/renderer/lib.cppm`, `graph/render_graph.cppm`, `render2d/{camera2d,texture2d,sprite_batch}.cppm`, `render3d/{camera3d,mesh,renderer3d}.cppm`. `PRIVATE`: `sources/renderer/graph/render_graph.cpp`, `stb_image_impl.cpp` (`-w`), `render2d/{texture2d,sprite_batch}.cpp`, `render3d/{mesh,renderer3d}.cpp`. Include `SYSTEM PRIVATE "${stb_SOURCE_DIR}"`; link `PUBLIC aru_core`. |
| `aru_engine` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/engine/{lib,app,behavior,scene,serializer,asset}.cppm`. `PRIVATE`: `sources/engine/{app,behavior,scene,serializer,asset}.cpp`. Link `PUBLIC aru_core aru_renderer`. |
| `aru` | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/aru.cppm` (me-re-export `aru.core`, `aru.renderer`, dan `aru.engine`). Link `PUBLIC aru_core aru_renderer aru_engine` (**0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`). |
| `aru_ui` *(opsional, `ARU_BUILD_UI=ON`)* | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/ui/{lib,types,theme,layout,command,context,widgets}.cppm`. `PRIVATE`: `sources/ui/{layout,command,context,widgets}.cpp`. Link `PUBLIC aru_core`. Terisolasi dari facade `aru`. |
| `aru_editor_lib` *(opsional, `ARU_BUILD_EDITOR=ON`)* | `STATIC` | [engine/CMakeLists.txt](../engine/CMakeLists.txt) | `FILE_SET CXX_MODULES`: `modules/editor/{lib,types,sprite_micro_editor,viewport_interaction,workspace,panels}.cppm`. `PRIVATE`: `sources/editor/{sprite_micro_editor,viewport_interaction,workspace,workspace_commands,panels}.cpp`. Link `PUBLIC aru_core aru_renderer aru_engine aru_ui`. |
| `aru_shaders` | Custom Target (`ALL`) | [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) | Mengompilasi **6 shader Slang** ke `${CMAKE_BINARY_DIR}/shaders/*.spv`: `triangle.spv`, `ui.spv`, `sprite2d.spv`, `mesh3d.spv`, `grid3d.spv`, `gizmo3d.spv`. |
| `aru_sandbox` | Executable (`ARU_BUILD_SANDBOX=ON`) | [apps/sandbox/CMakeLists.txt](../apps/sandbox/CMakeLists.txt) | `sources/main.cpp`. Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR`, `ARU_ASSETS_DIR`). Link `PRIVATE aru`. Mendukung mode interaktif, `--smoke`, dan `--scene <file>`. |
| `aru_editor` *(opsional, `ARU_BUILD_EDITOR=ON`)* | Executable | [apps/editor/CMakeLists.txt](../apps/editor/CMakeLists.txt) | `sources/main.cpp`, `stb_truetype_impl.cpp` (`-w`), `stb_image_write_impl.cpp` (`-w`). Bergantung pada `aru_shaders` dan `aru_sandbox`. Include `SYSTEM PRIVATE "${stb_SOURCE_DIR}"`; link `PRIVATE aru_editor_lib aru_ui aru_core`. |
| `aru_core_base_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_base_tests.cpp` (**8 test**). Link `PRIVATE aru`. |
| `aru_core_windowing_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_windowing_tests.cpp` (**11 test**). Link `PRIVATE aru`. |
| `aru_core_graphics_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_graphics_tests.cpp` (**16 test**). Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR`). Link `PRIVATE aru`. |
| `aru_core_math_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `core_math_tests.cpp` (**5 test**). Link `PRIVATE aru`. |
| `aru_renderer_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `renderer_tests.cpp` (**9 test**). Bergantung pada `aru_shaders` (`ARU_SHADERS_DIR`, `ARU_ASSETS_DIR`). Link `PRIVATE aru`. |
| `aru_engine_tests` | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `engine_tests.cpp` (**7 test**). Link `PRIVATE aru`. |
| `aru_ui_tests` *(opsional, `ARU_BUILD_UI=ON`)* | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `ui_tests.cpp` (**14 test**). Link `PRIVATE aru_ui`. |
| `aru_editor_tests` *(opsional, `ARU_BUILD_EDITOR=ON`)* | Executable + CTest | [tests/CMakeLists.txt](../tests/CMakeLists.txt) | `editor_tests.cpp` (**8 test**). Link `PRIVATE aru_editor_lib aru_ui aru_core`. |

### Kompilasi 6 Shader Slang (`slangc` → SPIR-V 1.6)

[shaders/CMakeLists.txt](../shaders/CMakeLists.txt) mengotomatisasi kompilasi seluruh shader **Slang** ke **SPIR-V 1.6** melalui target `aru_shaders`:

- **Shader standar (`triangle.slang`, `mesh3d.slang`, `grid3d.slang`, `gizmo3d.slang`):**
  ```text
  -target spirv -profile spirv_1_6 -emit-spirv-directly -fvk-use-entrypoint-name
  ```
- **Shader bindless (`ui.slang`, `sprite2d.slang`):**
  ```text
  -target spirv -profile spirv_1_6 -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type -emit-spirv-directly -fvk-use-entrypoint-name
  ```
  Flag `-capability` eksplisit ditambahkan karena `NonUniformResourceIndex` memicu peringatan union capability implisit `E41012` pada `slangc`; SPIR-V hasil emisi tetap hanya memakai kapabilitas inti Vulkan 1.3.

### Integrasi VulkanMemoryAllocator (`v3.5.0`) & `stb`

- **VulkanMemoryAllocator `v3.5.0` ([engine/CMakeLists.txt](../engine/CMakeLists.txt)):**
  - Header-only via `FetchContent` (`VMA_BUILD_DOCUMENTATION OFF`, `GIT_SHALLOW TRUE`), disertakan sebagai `SYSTEM PRIVATE` pada `aru_core`.
  - [engine/headers/core/graphics/vulkan/vma_internal.hpp](../engine/headers/core/graphics/vulkan/vma_internal.hpp) menetapkan `VMA_STATIC_VULKAN_FUNCTIONS 0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS 0`, dan `VMA_VULKAN_VERSION 1004000`; fungsi Vulkan dipasok eksplisit dari tabel dispatch dinamis internal.
  - [engine/sources/core/graphics/vulkan/vma_impl.cpp](../engine/sources/core/graphics/vulkan/vma_impl.cpp) dikompilasi terpisah dengan warning suppression lokal (`-w`).
- **`stb` (root [CMakeLists.txt](../CMakeLists.txt)):**
  - Diunduh sekali per direktori build via `FetchContent` (`GIT_TAG master`, `GIT_SHALLOW TRUE`).
  - `aru_renderer` hanya mengompilasi [engine/sources/renderer/stb_image_impl.cpp](../engine/sources/renderer/stb_image_impl.cpp) (`-w`).
  - `aru_editor` (opsional) hanya mengompilasi `sources/stb_truetype_impl.cpp` dan `sources/stb_image_write_impl.cpp` (`-w`).
  - `aru_core` & `aru_ui`: **0 byte** `stb_image`/`stb_truetype`. `aru` & `aru_sandbox.exe`: **0 byte** `stb_truetype`/`stb_image_write`/`aru_ui`/`aru_editor_lib`.

---

## 3. Referensi Lengkap CMake Presets

[CMakePresets.json](../CMakePresets.json) menggunakan skema **versi 8** (`cmakeMinimumRequired: 3.28.0`). Saat ini seluruh preset menargetkan **GCC (C++26) dengan generator Ninja** pada kondisi `hostSystemName == "Windows"`.

### `configurePresets`

Base preset tersembunyi (`hidden: true`):

| Preset Base | Generator | Compiler C / C++ | Standar C / C++ | `binaryDir` | `installDir` |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `gcc-base` | `Ninja` (`x64`, `host=x64` external) | `gcc` / `g++` | `23` / `26` (`EXTENSIONS=OFF`) | `${sourceDir}/build/${presetName}` | `${sourceDir}/build/install/${presetName}` |

Preset konfigurasi publik:

| Nama Preset | Inherits | Tipe Build | Keterangan |
| :--- | :--- | :--- | :--- |
| `gcc-x64-debug` | `gcc-base` | `CMAKE_BUILD_TYPE=Debug` | Ninja + `gcc`/`g++` (C++26) |
| `gcc-x64-release` | `gcc-base` | `CMAKE_BUILD_TYPE=Release` | Ninja + `gcc`/`g++` (C++26, optimasi) |

### `buildPresets`

| Nama Preset | `configurePreset` | `configuration` |
| :--- | :--- | :--- |
| `build-debug` | `gcc-x64-debug` | `Debug` |
| `build-release` | `gcc-x64-release` | `Release` |

### `testPresets`

Seluruh preset test mengaktifkan `output.outputOnFailure = true`.

| Nama Preset | `configurePreset` |
| :--- | :--- |
| `test-debug` | `gcc-x64-debug` |
| `test-release` | `gcc-x64-release` |

### `workflowPresets`

Seluruh workflow menjalankan `configure` diikuti `build` (**belum** mencakup langkah `test`):

| Nama Workflow | Langkah 1 (`configure`) | Langkah 2 (`build`) |
| :--- | :--- | :--- |
| `gcc-x64-debug` | `gcc-x64-debug` | `build-debug` |
| `gcc-x64-release` | `gcc-x64-release` | `build-release` |

---

## 4. Perintah Configure, Build, Test, dan Run

### 4.1 GCC (MinGW UCRT64) — Debug (Runtime Default)

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
ctest --preset test-debug

# Jalankan sandbox & unit test runtime langsung (6 suites, 56 tests)
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --smoke
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --scene path\to\scene.arucsn
.\build\gcc-x64-debug\tests\aru_core_base_tests.exe
.\build\gcc-x64-debug\tests\aru_core_windowing_tests.exe
.\build\gcc-x64-debug\tests\aru_core_graphics_tests.exe
.\build\gcc-x64-debug\tests\aru_core_math_tests.exe
.\build\gcc-x64-debug\tests\aru_renderer_tests.exe
.\build\gcc-x64-debug\tests\aru_engine_tests.exe
```

Atau ringkas configure + build memakai workflow:

```powershell
cmake --workflow --preset gcc-x64-debug
ctest --preset test-debug
```

### 4.2 GCC (MinGW UCRT64) — Release (Runtime Default)

```powershell
cmake --preset gcc-x64-release
cmake --build --preset build-release
ctest --preset test-release

.\build\gcc-x64-release\apps\sandbox\aru_sandbox.exe --smoke
```

### 4.3 Mengaktifkan UI / Editor Opsional

```powershell
# Hanya aru_ui + aru_ui_tests:
cmake --preset gcc-x64-debug -DARU_BUILD_UI=ON
cmake --build --preset build-debug
ctest --preset test-debug

# Penuh termasuk aru_editor (otomatis menyetel ARU_BUILD_UI=ON; 8 suites, 78 tests):
cmake --preset gcc-x64-debug -DARU_BUILD_EDITOR=ON
cmake --build --preset build-debug
ctest --preset test-debug
.\build\gcc-x64-debug\apps\editor\aru_editor.exe
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke
```

### 4.4 Menonaktifkan Sandbox atau Unit Tests

```powershell
cmake --preset gcc-x64-debug -DARU_BUILD_SANDBOX=OFF -DARU_BUILD_TESTS=OFF
cmake --build --preset build-debug
```

### 4.5 Mode CLI `aru_sandbox.exe`

Berdasarkan [apps/sandbox/sources/main.cpp](../apps/sandbox/sources/main.cpp):

| Mode / Argumen | Perilaku |
| :--- | :--- |
| `aru_sandbox.exe` *(tanpa argumen)* | **Mode Interaktif:** membuka window terlihat (`1280×720`), mem-bootstrap Vulkan 1.3/1.4 dengan `Handle<T>`, merender animated RGB *First Triangle* via *BDA vertex pulling* & *push constants* dengan 2 *frames-in-flight* (tahan resize/minimize), dan keluar bersih saat tombol close atau `Escape` ditekan. |
| `aru_sandbox.exe --smoke` | **Mode Smoke (Headless/CI):** membuka window tersembunyi, menguji `pollEvents()`, `setTitle()`, `nativeSurfaceHandle()`, `loadDynLib("kernel32.dll")`, merender frame *First Triangle* dengan `swapchain.recreate()` eksplisit, memverifikasi *zero-leak* (`pipelineCount() == 0`, `shaderCount() == 0`, `bufferCount() == 0`, `memoryStats().allocation_count == 0`) serta `validationErrorCount() == 0` dan `validationWarningCount() == 0`, lalu keluar dengan exit code `0`. |
| `aru_sandbox.exe --scene <path>` | **Mode Standalone Scene Runner:** memuat file `.arucsn` via `aru::engine::loadSceneFile()`, menjalankan `StepApp` + `BehaviorGraph` (termasuk `BehaviorInputState::latchFromInputState()`), dan merender scene secara standalone (terisolasi dari `aru_ui` dan `aru_editor_lib`). |

### 4.6 Ringkasan Test Suite

| Suite CTest | Jumlah Test | Default (`ARU_BUILD_UI=OFF`, `ARU_BUILD_EDITOR=OFF`) |
| :--- | :---: | :---: |
| `aru_core_base_tests` | **8** | Aktif |
| `aru_core_windowing_tests` | **11** | Aktif |
| `aru_core_graphics_tests` | **16** | Aktif |
| `aru_core_math_tests` | **5** | Aktif |
| `aru_renderer_tests` | **9** | Aktif |
| `aru_engine_tests` | **7** | Aktif |
| `aru_ui_tests` | **14** | Opsional (`ARU_BUILD_UI=ON`) |
| `aru_editor_tests` | **8** | Opsional (`ARU_BUILD_EDITOR=ON`) |
| **Total** | **56** *(runtime)* / **78** *(dengan UI + Editor)* | — |

---

## 5. Catatan Penting MinGW (MSYS2 UCRT64)

1. **`stdc++exp` untuk `<print>`:** Implementasi `aru.core:base.Log` memakai `std::println` (`<print>`). Pada GCC MinGW, simbol `<print>` berada di pustaka tambahan `stdc++exp`, sehingga [CMakeLists.txt](../CMakeLists.txt) menautkannya lewat `arunimesta_compiler_options`.
2. **`-Wl,--allow-multiple-definition` pada Debug:** Dikonfigurasi khusus pada blok `if(MINGW)` untuk build `Debug` dengan `-O0` guna menghindari konflik simbol duplikat antar-unit modul/template saat debug build di MinGW.
3. **Encoding UTF-8:** Build GNU meneruskan `-finput-charset=UTF-8` dan `-fexec-charset=UTF-8` khusus untuk kompilasi `CXX`.
4. **Pustaka Sistem Windows (`user32`, `gdi32`):** Pada `WIN32`, `aru_core` menautkan `PRIVATE user32 gdi32` (termasuk dukungan GDI untuk `Window::setIconRgba8()`).
5. **Target di luar `arunimesta_compiler_options`:** Pastikan target executable/library baru selalu menautkan `aru` atau `aru_core` agar konfigurasi MinGW dan `ARU_DEBUG` ikut diwariskan.

---

## 6. Troubleshooting C++26 Named Modules (GCC)

### Cache BMI / Dependency Scan Basi
- **Gejala:** Error BMI (*Built Module Interface*) tidak cocok, modul tidak ditemukan, atau error aneh setelah mengubah urutan `import`/`export`, mengganti nama partisi, atau memperbarui compiler.
- **Solusi:** Hapus direktori build preset terkait, lalu configure dan build ulang:
  ```powershell
  Remove-Item -Recurse -Force .\build\gcc-x64-debug
  cmake --preset gcc-x64-debug
  cmake --build --preset build-debug
  ```

### Validasi Manual `g++ -fmodules` (Jangan Kotori Repo dengan `gcm.cache`)
- Jalankan dari direktori sementara (`$env:TEMP`) agar folder `gcm.cache` tidak tercipta di repositori:
  ```powershell
  Push-Location $env:TEMP
  g++ -std=c++26 -fmodules -fsyntax-only C:\Codebase\arunimesta\engine\modules\core\base\types.cppm
  Pop-Location
  ```

### Error `std::print` / `std::println` Tidak Ter-resolve di MinGW
- Pastikan konfigurasi memakai [CMakeLists.txt](../CMakeLists.txt) proyek ini sehingga `stdc++exp` tertaut melalui `arunimesta_compiler_options`, serta gunakan MSYS2 **UCRT64** GCC di `PATH`.

### Error Compiler Tidak Didukung
- Saat ini CMake menolak compiler selain GCC (`CMAKE_CXX_COMPILER_ID STREQUAL "GNU"`). Pastikan `gcc` dan `g++` (MSYS2 UCRT64) berada di `PATH` dan gunakan preset `gcc-x64-debug` / `gcc-x64-release`.

### File `.cppm` / `.cpp` Baru Tidak Dikenali
- Setiap module interface unit (`.cppm`) wajib didaftarkan pada blok `PUBLIC FILE_SET CXX_MODULES` di [engine/CMakeLists.txt](../engine/CMakeLists.txt), dan unit implementasi (`.cpp`) pada blok `PRIVATE`.
- Bila menambahkan partisi baru pada `aru.core`, tambahkan `export import :<PartitionName>;` di [engine/modules/core/lib.cppm](../engine/modules/core/lib.cppm).

---

## 7. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Protokol orkestrasi, toolchain lokal, & Definition of Done
- [Referensi API Base](api/base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](api/math.md) — Dokumentasi lengkap `aru.core:math.*`
- [Referensi API Windowing](api/windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](api/graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–6B)
- [Referensi API Renderer](api/renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`)
- [Referensi API Engine](api/engine.md) — Dokumentasi lengkap `aru.engine` (`App`, `Behavior`, `Scene`, `ARUCSN 1`, `Asset`)
- [Referensi API UI](api/ui.md) — Dokumentasi `aru.ui` (opsional, di luar facade `aru`)
- [Referensi API Editor](api/editor.md) — Dokumentasi `aru.editor` & `apps/editor` (opsional, di luar facade `aru`)
- [Arsitektur Besar](architecture.md) — Desain layer & model modul C++26
- [Coding Style](coding-style.md) — Konvensi penamaan, formatting, & anatomi file `.cppm`/`.cpp`
- [Roadmap Phase 0–7](roadmap.md) — Tahapan pengembangan & kebutuhan dependensi per fase
