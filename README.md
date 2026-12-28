<div align="center">

<img src="assets/icon.png" alt="Arunimesta logo" width="140">

# Arunimesta Engine

<img src="https://img.shields.io/badge/C%2B%2B-23-blue.svg" alt="C++23">
<img src="https://img.shields.io/badge/CMake-3.28%2B-064F8C.svg" alt="CMake 3.28+">
<img src="https://img.shields.io/badge/Vulkan-1.3%2F1.4-AC162C.svg" alt="Vulkan 1.3/1.4">
<img src="https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg" alt="Windows x64">
<img src="https://img.shields.io/badge/Status-Phase%207C-brightgreen.svg" alt="Phase 7C">

</div>

**Arunimesta** adalah game engine **modular 2D/3D ringan/*stylized*** dengan filosofi ***"Low Floor, No Ceiling"*** (model hybrid: library C++23 terlebih dahulu dengan GUI Editor `apps/editor` opsional yang terpisah tegas — **0 byte** di build rilis game) dan pendekatan ***Target-First Graphics*** berbasis **Vulkan 1.3/1.4 Modern**, dibangun dari nol menggunakan **C++23 Named Modules (`.cppm`)**, CMake ≥ 3.28, dan Ninja.

Arsitektur runtime memakai primary module `aru.core` (partisi `aru.core:<subnamespace>.<Type>` dengan namespace `aru::<subnamespace>` tanpa prefiks `core::`), `aru.renderer` (`aru::renderer` / `aru::render2d` / `aru::render3d`), dan `aru.engine` (`aru::engine`), facade publik `aru` yang me-re-export ketiganya, model kepemilikan hybrid (`Owner<T>` + `handle::T` untuk hierarki inti serta `ResourcePool` + `GenerationalHandle` untuk resource GPU dinamis), error handling berbasis `std::expected`, **Zero Exceptions** (`-fno-exceptions` / `/EHs-c-` + `_HAS_EXCEPTIONS=0`), dan **Zero Virtualism** (tanpa `virtual`, RTTI/`-fno-rtti`/`/GR-`, maupun `std::function`). Tooling opsional (`aru.ui` & `aru.editor`) berada di luar facade runtime `aru`.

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
- **Phase 5C (Selesai):** Perluasan windowing (`EventType::TextInput`, `infiniteWaitMs`, `waitEvents()`), partisi `aru.core:graphics.Image` (`Image`, `Sampler`, *offscreen rendering*, tabel tekstur bindless `maxBindlessTextures = 1024u`, `useBindlessTextures`, fitur kondisional `shaderDemoteToHelperInvocation`), shader Slang `shaders/ui.slang` → `ui.spv`, primary module terpisah **`aru.editor`** (`aru_editor_lib`, **0 byte** di `aru` / `aru_sandbox.exe`, nol referensi `aru::graphics`), dan `apps/editor` (`aru_editor.exe` dengan font atlas bitmap 8×16 bawaan, 3 mode *Wireframe*, *offscreen First Triangle*, serta `Auto`/`PowerSaver`/`Uncapped`). **6/6 CTest suites — 44/44 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `ui` 7/7, `editor` 2/2); `aru_editor.exe --smoke` exit `0` (**0** Vulkan validation errors/warnings, **0** leaks); Debug & Release 0 error / 0 warning.
- **Phase 5D (Selesai):** Penyempurnaan visual editor selaras mockup [assets/UI.jpeg](assets/UI.jpeg) & [assets/icon.png](assets/icon.png) — palet **Arunimesta Dark Theme** (`darkDefaultTheme()`, `accentSecondary`, `accentWarm`), `DrawPrimitiveKind::DotGrid`, `TextMetrics` proporsional, layer popup `overlayDraws` dengan guard anti *click-through* `closeMenuAtEndOfFrame`, widget baru (`MenuBar` popup, `ButtonTone`, `collapsingHeader`, `searchBox`, `sliderFloatRow`, `GraphNodeDesc` berwarna & port), tata letak 2-baris **Menu Bar + Grouped Toolbar**, serta font proporsional **`stb_truetype` `.ttf`** (`512×512` 2×2 oversampled, fallback `font8x16.hpp`) yang terisolasi ketat di `apps/editor` (**0 byte** di luar `aru_editor`). **6/6 CTest suites — 48/48 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `ui` 10/10, `editor` 3/3); `aru_editor.exe --smoke` exit `0` (`font=TTF`, **0** Vulkan validation errors/warnings, **0** leaks); Debug & Release 0 error / 0 warning.
- **Phase 6A (Selesai):** Primary module **`aru.renderer`** (target **`aru_renderer`**, diekspor ulang oleh facade **`aru`** bersama `aru.core`) — `:graph.RenderGraph` (*live pass registry* & statistik frame), `:render2d.Camera2D` (ortografis Vulkan *trivially copyable*), `:render2d.Texture2D` (`stb_image` terisolasi di `stb_image_impl.cpp` `-w`/`/w`), `:render2d.SpriteBatch` (`80 byte` `GpuSpriteInstance` + `PushConstants` kolom eksplisit cocok dengan [shaders/sprite2d.slang](shaders/sprite2d.slang), *dynamic buffer growth*, *stable sort*, **1 GPU draw call** untuk **1.024 sprite**), `FetchContent(stb)` terpadu di root [CMakeLists.txt](CMakeLists.txt), serta integrasi *live* `RenderGraph` (`cmdSetPassEnabled = 8u` Undo/Redo, 3 pass, `Systems` `[ON]`/`[OFF]`, `Camera2D` pan/zoom, slider `Sprites` `1..1024`, showcase `assets/icon.png`) di `aru.editor` & `aru_editor.exe`. **7/7 CTest suites — 52/52 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `renderer` 4/4, `ui` 10/10, `editor` 3/3); `aru_editor.exe --smoke` exit `0` (`frames=10, spriteCountTarget=1024, hasIconTexture=true, font=TTF, totalDrawCalls=3`, **0** Vulkan validation errors/warnings, **0** leaks); Debug & Release 0 error / 0 warning.
- **Phase 6B (Selesai):** Dukungan **Depth Buffer** (`D32Sfloat`/`D24UnormS8Uint`, `CompareOp`, `ClearDepthStencil`, `DepthAttachmentDesc`, overload depth `beginRendering()`/`beginSwapchainRendering()`, transisi depth Sync2, state depth pipeline), partisi **`aru.renderer:render3d.*`** (`Camera3D`, mesh prosedural `Mesh`/`GpuMesh`, dan **Stylized 3D Renderer** `Renderer3D`), **Infinite 3D Floor Grid** analitis `fwidth` (tanpa `discard`), **3D Transform Gizmo + Corner Orientation Triad**, **6 Slang shaders** (`triangle`, `ui`, `sprite2d`, `mesh3d`, `grid3d`, `gizmo3d` — seluruhnya lulus `spirv-val --target-env vulkan1.3`), serta **default 3D viewport** dengan switcher **`3D | 2D`** dan **5 pass live** `RenderGraph` di `aru_editor.exe` (**0 dependensi pihak ketiga baru**). **7/7 CTest suites — 56/56 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 7/7, `ui` 10/10, `editor` 3/3); `aru_editor.exe --smoke` exit `0` (`dimension=3D, font=TTF, hasIconTexture=true, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true`, **0** validation errors/warnings, **0** leaks); `aru_sandbox.exe --smoke` exit `0` (**0** validation errors/warnings, **0** leaks); Debug & Release 0 error / 0 warning.
- **Phase 7A (Selesai):** Primary module **`aru.engine`** (target **`aru_engine`**, diekspor ulang oleh facade **`aru`** bersama `aru.core` dan `aru.renderer`; **0 byte** `aru.ui`/`aru.editor`/`stb_truetype`) — `:App` (*step-based loop* `StepApp` + `FixedStepClock`), `:Scene` (Sparse-Set ECS `ComponentPool<T>`, 6 komponen, hierarki anti-siklus `64`/`worldMatrix` `32`, `seedDefaultShowcaseScene()` 6 entitas), `:Serializer` (format teks transaksional **`ARUCSN 1`** / `.arucsn`), dan `:Asset` (`AssetRegistry` siap sinkron/asinkron); perluasan `aru.renderer` (`Ray3D`, `Camera3D::screenPointToRay()`, `Gizmo3DDesc::highlightedAxis` + highlight kuning di `gizmo3d.slang`); partisi **`aru.editor:ViewportInteraction`** (*ray-picking* klik kiri 3D/2D & *drag* gizmo sumbu X/Y/Z untuk `Sel`/`Mov`/`Rot`/`Scl` dengan satu commit Undo), menu `File` (`New Scene`, `Save/Open Scene .arucsn`), baris `+Cube`/`+Pyr`/`+Sph`/`Del`, serta migrasi penuh `EditorWorkspaceState` ke ECS (**0 dependensi pihak ketiga baru**). **8/8 CTest suites — 63/63 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 8/8, `engine` 4/4, `ui` 10/10, `editor` 5/5); **6/6 Slang shaders** lulus `spirv-val --target-env vulkan1.3`; `aru_editor.exe --smoke` exit `0` (`dimension=3D, font=TTF, hasIconTexture=true, entities=6, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true`, **0** validation errors/warnings, **0** leaks); `aru_sandbox.exe --smoke` exit `0` (**0** validation errors/warnings, **0** leaks); Debug & Release 0 error / 0 warning.
- **Phase 7B (Selesai):** Partisi **`aru.engine:Behavior`** (`BehaviorNodeKind`, `BehaviorGraph` DAG bebas siklus, `evaluateBehaviorStep()` di `scene.cppm`, default `6` entitas / `7` node / `4` edge), bagian `.arucsn` `[behavior_node <id>]` & `[behavior_edge]` (kompatibel mundur 100% dengan Phase 7A) + parsing float *locale-independent* `std::from_chars`, `GraphNodeDesc::subtitle` & `GraphNodeResult::clicked`, serta **Alur Aplikasi Opsi 1 + Opsi C Hybrid** ([docs/app-flow.md](docs/app-flow.md)): default **`Editing`** beku (~0% idle di `Auto`), **`Play Scene` / `Stop Game`** meluncurkan jendela standalone **`aru_sandbox.exe --scene`** (*crash-isolated*, **0 byte** tooling), **`Preview / Pause / Stop`** dengan snapshot & restore otomatis in-memory, live *Visual Behavior* Undo/Redo (`cmdAddBehaviorNode`..`cmdUpdateBehaviorNode`, **17 handler aktif**), dan *dirty flag* (`*`). **8/8 CTest suites — 67/67 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 8/8, `engine` 6/6, `ui` 11/11, `editor` 6/6); **6/6 Slang shaders** lulus `spirv-val --target-env vulkan1.3`; **8/8 smoke runs** exit `0` (**`aru_editor.exe --smoke`**: `entities=6, behaviorNodes=7, behaviorEdges=4, spriteCountTarget=1024, frames=19, totalDrawCalls=7, wireframeSupported=true`; **0** validation errors/warnings, **0** leaks, **0** dependensi pihak ketiga baru); Debug & Release 0 error / 0 warning.
- **Phase 7C (Selesai):** *Sprite Micro-Editor* (`aru.editor:SpriteMicroEditor`, widget *headless* `aru::ui::pixelCanvas()`, ukuran `8×8`/`16×16`/`32×32`, palet 12 warna, `Brush`/`Erase`/`MirrorX`/`Fill`/`Clear`, sinkronisasi GPU live `Use 2D`, ekspor PNG via `stb_image_write_impl.cpp` terisolasi di `apps/editor`, Undo/Redo `cmdPaintSpriteStroke = 19u`), *3D Material Authoring* (`Inspector -> Material`, 6 swatch + `Rim Power`, Undo/Redo `cmdSetEntityMaterial = 20u`), *Live Shader Hot-Reload* (`Builder -> Shaders` `Reload Shaders` + `Auto-Watch` `0.5s`, `Assets -> Reload Shaders`, `slangc` → `AssetRegistry` → `reloadPipelines()`/`reloadPipeline()` → `deferDestroyPipeline()` berbasis `TimelineSemaphore`), **19 handler perintah aktif**, serta pemisahan ketat direktori **`headers/` | `modules/` | `sources/`** di seluruh `engine/` dan `apps/`. **8/8 CTest suites — 71/71 unit tests PASS** (`base` 8, `windowing` 8, `graphics` 15, `math` 5, `renderer` 9, `engine` 7, `ui` 12, `editor` 7); **`6/6` Slang shaders** lulus `spirv-val --target-env vulkan1.3`; **`6/6` smoke runs** exit `0` (**`aru_editor.exe --smoke`**: `spriteExportOk=true, meshReloads=1, spriteReloads=1, frames=21, totalDrawCalls=7, pendingDestructions=0`); **0** validation errors/warnings, **0** leaks, **0** repo dependensi pihak ketiga baru; Debug & Release 0 error / 0 warning.
- **Phase 7D (Berikutnya):** Demo Game Mini *end-to-end*, Multi-Target Linux / WebGPU, & opsi *UI Visual Polish Pass*.

## Build, Test, dan Run

Prasyarat: **CMake ≥ 3.28**, **Ninja**, compiler **C++23 dengan dukungan Named Modules** (GCC 16+, Clang, atau MSVC), **Vulkan SDK** (`find_package(Vulkan REQUIRED)` — header-only `Vulkan::Headers` serta **`slangc`** untuk target `aru_shaders`; `vulkan-1.dll` dimuat dinamis saat runtime tanpa menautkan `vulkan-1.lib`), serta **akses jaringan (Git + HTTPS)** saat *configure* pertama kali untuk mengunduh **VulkanMemoryAllocator `v3.5.0`** dan **`stb`** header-only bersama di root `CMakeLists.txt` via `FetchContent` (`stb_image` terisolasi di **`aru_renderer`**, `stb_truetype` terisolasi di **`aru_editor`**; **0 byte** `stb_image`/`stb_truetype` di `aru_core` & `aru_ui`, serta **0 byte** `stb_truetype`/`aru_ui`/`aru_editor_lib` di `aru` & `aru_sandbox.exe`). Lihat [Panduan Build](docs/building.md) untuk daftar preset, opsi CMake, dan troubleshooting lengkap.

### GCC (MinGW UCRT64) — Debug

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
ctest --preset test-debug
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe          # mode interaktif sandbox
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --smoke  # smoke check sandbox headless/CI
.\build\gcc-x64-debug\apps\editor\aru_editor.exe            # mode interaktif editor (ECS + Sprite Micro-Editor + Hot-Reload)
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke    # smoke check editor headless/CI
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
- [Alur Aplikasi](docs/app-flow.md) — Blueprint Opsi 1 *Flow-First* + Opsi C *Hybrid* (`Editing`, `Preview/Pause/Stop`, `Play Scene`, *Sprite Micro-Editor*, & *Live Shader Hot-Reload*)
- [Arsitektur `aru.ui` & `aru.editor`](docs/ui-editor-architecture.md) — Cetak biru *Custom Zero-Virtualism UI*, wireframe 3 mode, & `ThemeTokens`
- [Panduan Build](docs/building.md) — Prasyarat, preset CMake, target, & troubleshooting
- [Referensi API Base](docs/api/base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](docs/api/math.md) — Dokumentasi lengkap `aru.core:math.*` (Phase 5B)
- [Referensi API Windowing](docs/api/windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](docs/api/graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–6B)
- [Referensi API Renderer](docs/api/renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`, *pipeline hot-reload*)
- [Referensi API Engine](docs/api/engine.md) — Dokumentasi lengkap `aru.engine` (`App`, `Scene`, `ARUCSN 1`, `Asset`)
- [Referensi API UI](docs/api/ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*, `pixelCanvas()`, terpisah dari `aru`)
- [Referensi API Editor](docs/api/editor.md) — Dokumentasi lengkap `aru.editor` (`SpriteMicroEditor`, `ViewportInteraction`, `Workspace`) & `apps/editor` (`aru_editor.exe`)
- [Arsitektur Besar](docs/architecture.md)
- [Roadmap Phase 0–7](docs/roadmap.md)
- [Coding Style](docs/coding-style.md)
