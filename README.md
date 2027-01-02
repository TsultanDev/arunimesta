<div align="center">

<img src="assets/icon.png" alt="Arunimesta logo" width="140">

# Arunimesta Engine

<img src="https://img.shields.io/badge/C%2B%2B-26-blue.svg" alt="C++26">
<img src="https://img.shields.io/badge/Compiler-GCC-orange.svg" alt="GCC Only">
<img src="https://img.shields.io/badge/CMake-3.28%2B-064F8C.svg" alt="CMake 3.28+">
<img src="https://img.shields.io/badge/Vulkan-1.3%2F1.4-AC162C.svg" alt="Vulkan 1.3/1.4">
<img src="https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg" alt="Windows x64">
<img src="https://img.shields.io/badge/Status-Phase%2011%20Complete-brightgreen.svg" alt="Phase 11 Complete">

</div>

**Arunimesta** adalah game engine **modular 2D/3D ringan/*stylized*** dengan filosofi ***"Low Floor, No Ceiling"*** (model hybrid: library C++26 terlebih dahulu dengan GUI Editor `apps/editor` opsional yang terpisah tegas — **0 byte** di build rilis game) dan pendekatan ***Target-First Graphics*** berbasis **Vulkan 1.3/1.4 Modern**, dibangun dari nol menggunakan **C++26 Named Modules (`.cppm`)**, **GCC**, CMake ≥ 3.28, dan Ninja.

Arsitektur runtime memakai primary module `aru.core` (partisi `aru.core:<subnamespace>.<Type>` dengan namespace `aru::<subnamespace>` tanpa prefiks `core::`), `aru.renderer` (`aru::renderer` / `aru::render2d` / `aru::render3d`), dan `aru.engine` (`aru::engine`), facade publik `aru` yang me-re-export ketiganya, model kepemilikan hybrid (**single pinned `class T` + caller-owned RAII `aru::base::Handle<T>`** dari `aru.core:base.Handle` untuk hierarki inti serta **`ResourcePool` + `GenerationalHandle`** untuk resource GPU dinamis), error handling berbasis `std::expected` (`aru::base::Result<T>`), **Zero Exceptions** (`-fno-exceptions`), dan **Zero Virtualism** (tanpa `virtual`, RTTI/`-fno-rtti`, maupun `std::function`). Tooling opsional (`aru.ui` & `aru.editor`) berada di luar facade runtime `aru` dan **nonaktif secara default** (`ARU_BUILD_UI=OFF`, `ARU_BUILD_EDITOR=OFF`).

## Status Saat Ini

- **Phase 0 (Selesai):** Fondasi orkestrasi ([AGENTS.md](AGENTS.md)), arsitektur besar, roadmap, coding style, `.clang-format`, dan boilerplate `templates/`.
- **Phase 1 (Selesai):** Build system baru (`engine/`, `apps/sandbox/`, `tests/`), modul dasar `aru.core:base.*` (`Types`, `Handle`, `Error`, `Flags`, `Log`, `Pool`), sandbox smoke demo, dan unit test CTest (`aru_core_base_tests`).
- **Phase 2 (Selesai):** Platform & windowing abstraction `aru.core:windowing.*` (`Event`, `Input`, `DynLib`, `Window`, `Context`) dengan backend Win32 Unicode (`...W`), penegakan compile-time Zero Exceptions & Zero Virtualism, unit test `aru_core_windowing_tests`, serta `aru_sandbox.exe` (mode interaktif & `--smoke`).
- **Phase 3A (Selesai):** Bootstrap Vulkan 1.3/1.4 `aru.core:graphics.*` (`Types`, `Loader`, `Surface`, `Adapter`, `Queue`, `Device`, `Instance`) dengan isolasi penuh header Vulkan (`vulkan_internal.hpp`, `VK_NO_PROTOTYPES`), dynamic loading `vulkan-1.dll` / `libvulkan.so.1` tanpa link `vulkan-1.lib`, validasi `ValidationMode`, deduplikasi queue family, bootstrap graphics di `aru_sandbox.exe`, dan unit test `aru_core_graphics_tests`.
- **Phase 3B (Selesai):** `Sync` (`BinarySemaphore`, `TimelineSemaphore`), `Swapchain` (semaphore *render-finished* per-image & `recreate()` aman), `Command` (`CommandPool`, `CommandBuffer`, Sync2 barrier, Dynamic Rendering clear), perluasan `Types`/`Queue`/`Device`, *animated clear screen* 2 *frames-in-flight* di `aru_sandbox.exe` (tahan resize/minimize + mode `--smoke`), serta `aru_core_graphics_tests`.
- **Phase 4A (Selesai):** Integrasi **VulkanMemoryAllocator `v3.5.0`** header-only (`FetchContent`, `SYSTEM PRIVATE`, tanpa link `vulkan-1.lib`), partisi `aru.core:graphics.Buffer` berbasis `ResourcePool` + `GenerationalHandle`, perluasan `Types`/`Command`/`Device` (`copyBuffer`, `bufferBarrier`, `uploadBufferData`, `deferDestroyBuffer`, `collectDeferredDestructions`, `memoryStats`), smoke buffer Phase 4A di `aru_sandbox.exe --smoke`, dan pengujian round-trip buffer.
- **Phase 4B (Selesai):** Otomasi shader **Slang (`slangc` → SPIR-V 1.6)** via [shaders/CMakeLists.txt](shaders/CMakeLists.txt) (`aru_shaders`, `triangle.slang`), partisi `aru.core:graphics.Shader` & `aru.core:graphics.Pipeline` (*Dynamic Rendering*, *BDA vertex pulling*, *push constants*), perluasan `Types`/`Command`/`Device` (`setViewport`, `setScissor`, `bindGraphicsPipeline`, `pushConstants`, `bindIndexBuffer`, `draw`, `drawIndexed`, *deferred destruction* terpadu buffer & pipeline), serta **animated RGB *First Triangle*** di `aru_sandbox.exe` — *checkpoint fondasi RHI Vulkan*.
- **Phase 5A (Selesai — Blueprint):** Penyusunan visi produk & 4 pilar keunikan ([docs/vision.md](docs/vision.md)), cetak biru arsitektur tooling `aru.ui` & `aru.editor` ([docs/ui-editor-architecture.md](docs/ui-editor-architecture.md)), serta penyelarasan [docs/architecture.md](docs/architecture.md) dan [docs/roadmap.md](docs/roadmap.md).
- **Phase 5B (Selesai):** Fondasi `aru.core:math.*` (`Types`, `Vec`, `Rect`, `Mat` *column-major* Vulkan NDC depth `[0, 1]`, `Quat` Euler `Y * X * Z` + *shortest-path* `slerp`), serta primary module opsional terpisah **`aru.ui`** (`aru_ui`, **0 byte** di `aru`, nol referensi `aru::graphics`).
- **Phase 5C (Selesai):** Perluasan windowing (`EventType::TextInput`, `infinite_wait_ms`, `waitEvents()`), partisi `aru.core:graphics.Image` (`Image`, `Sampler`, *offscreen rendering*, tabel tekstur bindless `max_bindless_textures = 1024u`, `use_bindless_textures`, fitur kondisional `shaderDemoteToHelperInvocation`), shader Slang `shaders/ui.slang` → `ui.spv`, serta modul opsional **`aru.editor`** (`aru_editor_lib`) dan `apps/editor` (`aru_editor.exe`).
- **Phase 5D (Selesai):** Penyempurnaan visual editor selaras mockup [assets/UI.jpeg](assets/UI.jpeg) & [assets/icon.png](assets/icon.png) — palet **Arunimesta Dark Theme**, popup overlay, widget baru, serta font proporsional **`stb_truetype` `.ttf`** terisolasi di `apps/editor` (**0 byte** di luar `aru_editor`).
- **Phase 6A (Selesai):** Primary module **`aru.renderer`** (target **`aru_renderer`**, diekspor ulang oleh facade **`aru`** bersama `aru.core`) — `:graph.RenderGraph` (*live pass registry* & statistik frame), `:render2d.Camera2D`, `:render2d.Texture2D` (`stb_image` terisolasi di `stb_image_impl.cpp` `-w`), `:render2d.SpriteBatch` (`80 byte` `GpuSpriteInstance` + `PushConstants` kolom eksplisit cocok dengan [shaders/sprite2d.slang](shaders/sprite2d.slang), **1 GPU draw call** untuk **1.024 sprite**), serta `FetchContent(stb)` terpadu di root [CMakeLists.txt](CMakeLists.txt).
- **Phase 6B (Selesai):** Dukungan **Depth Buffer** (`D32Sfloat`/`D24UnormS8Uint`, `CompareOp`, `ClearDepthStencil`, `DepthAttachmentDesc`, overload depth `beginRendering()`/`beginSwapchainRendering()`, transisi depth Sync2, state depth pipeline), partisi **`aru.renderer:render3d.*`** (`Camera3D`, mesh prosedural `Mesh`/`GpuMesh`, dan **Stylized 3D Renderer** `Renderer3D`), **Infinite 3D Floor Grid** analitis `fwidth`, **3D Transform Gizmo + Corner Orientation Triad**, serta **6 Slang shaders** (`triangle`, `ui`, `sprite2d`, `mesh3d`, `grid3d`, `gizmo3d`).
- **Phase 7A (Selesai):** Primary module **`aru.engine`** (target **`aru_engine`**, diekspor ulang oleh facade **`aru`**) — `:App` (`StepApp` + `FixedStepClock`), `:Scene` (Sparse-Set ECS `ComponentPool<T>`, 6 komponen, `seedDefaultShowcaseScene()` 6 entitas), `:Serializer` (format teks transaksional **`ARUCSN 1`** / `.arucsn`), `:Asset` (`AssetRegistry`), serta perluasan `aru.renderer` (`Ray3D`, `Camera3D::screenPointToRay()`, `Gizmo3DDesc::highlighted_axis`).
- **Phase 7B (Selesai):** Partisi **`aru.engine:Behavior`** (`BehaviorNodeKind`, `BehaviorGraph` DAG bebas siklus, `BehaviorInputState` input-latching, `evaluateBehaviorStep()`), bagian `.arucsn` `[behavior_node <id>]` & `[behavior_edge]` kompatibel mundur + parsing `std::from_chars` *locale-independent*, serta mode standalone **`aru_sandbox.exe --scene`**.
- **Phase 7C (Selesai):** *Sprite Micro-Editor*, *3D Material Authoring*, *Live Shader Hot-Reload* (`SpriteBatch::reloadPipeline()`, `Renderer3D::reloadPipelines()`, `deferDestroyPipeline()` berbasis `TimelineSemaphore`), serta pemisahan ketat direktori **`headers/` | `modules/` | `sources/`** di seluruh `engine/` dan `apps/`.
- **UI Visual Polish Pass (Selesai):** Tipografi 3 skala `EditorFontSet`, 31 ikon vektor SDF analitis, `KeyCode::Delete`, `Window::setIconRgba8(...)`, global keyboard shortcuts, dan modularisasi `aru.editor:Panels` (detail di [docs/api/ui.md](docs/api/ui.md), [docs/api/editor.md](docs/api/editor.md), dan [docs/ui-polish-spec.md](docs/ui-polish-spec.md)).
- **Refaktor Runtime C++26 GCC (5 Tahap — Selesai):**
  1. **Standar Bahasa & Toolchain:** Beralih ke **C++26 Named Modules** khusus **GCC** (`gcc-x64-debug`, `gcc-x64-release`; opsi `ARU_BUILD_UI=OFF` dan `ARU_BUILD_EDITOR=OFF` secara default selama fokus di runtime).
  2. **Model Kepemilikan `Handle<T>`:** Menghapus `aru.core:base.Owner` (`owner.cppm`), `Owner<T>`, `adoptOwner()`, `PinnedDataClass<T>`, `invalidIndex`, dan `invalidGeneration`. Digantikan **`aru.core:base.Handle`** (`handle.cppm`), **`Handle<T>`** (`std::unique_ptr<T>`), **`adoptHandle()`**, **`PinnedObject<T>`**, **`invalid_index`**, dan **`invalid_generation`**.
  3. **Single Pinned Class (Tanpa `namespace handle`):** Seluruh tipe Hierarki Inti (`Context`, `Window`, `DynLib`, `Loader`, `Instance`, `Surface`, `Device`, `Swapchain`, `CommandPool`, `CommandBuffer`, `BinarySemaphore`, `TimelineSemaphore`, `SpriteBatch`, `Renderer3D`) kini berupa satu `class T` tunggal *pinned* (`= delete("...")`) dengan seluruh method publik langsung pada `class T` serta pelepasan deterministik berbasis `Handle<T>` (*out-of-order parent teardown* aman via `detach*`/`teardownResources()`).
  4. **Parent-Owned Non-Creatable References:** `Instance::adapter()`, `Instance::selectBestAdapter()`, `Device::*Queue()`, dan `Swapchain::renderFinishedSemaphore()` mengembalikan `std::reference_wrapper`.
  5. **Konvensi Penamaan & Inisialisasi:** `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (seluruh variabel, konstanta modul, & field struct publik seperti `*Desc`), serta inisialisasi AAA (`auto x = T{};`).
- **Phase 7D (Selesai — Runtime Engine):**
  - *Upgrade `Play Scene`* (`aru_sandbox.exe --scene`) ke **3D + 2D terpadu** (`--mode auto|3d|2d`), pemetaan penuh **64 `KeyCode`**, perluasan **`BehaviorGraph`** (`OnTimer`, `SetPosition`, `SetRotation`, `SetScale`, `SetVisible`, `SetLightIntensity`, *short-circuit*, deduplikasi per tick, evaluasi *zero-allocation*, helper *dangling target*), serta `FixedStepClock::fixed_elapsed_seconds`.
  - **ECS 2.0 (`aru.engine:Scene`):** `Scene` *move-only*, custom component storage *zero-virtualism* / *zero-RTTI* (`ErasedComponentPool`), API generik seragam (`pool`, `tryPool`, `emplace`, `has`, `get`, `remove`), dan multi-component query `forEach<Ts...>()` / `count<Ts...>()`.
  - **`aru.engine:Collision`:** `ColliderComponent` (`Aabb3D`, `Sphere3D`, `Aabb2D`, `Circle2D`), `computeWorldBounds()`, `testBoundsOverlap()` (MTV), `raycast3D()`, `overlapPoint2D()`, `overlapSphere3D()`, `overlapBox3D()`, `collectOverlaps()`, dan 8 key opsional `ARUCSN 1` (`collider.*`).
  - **Interactive ECS 2.0 + Collision Arena** sebagai mode default `aru_sandbox.exe` (20 entitas, 6 custom pools, 3D + 2D HUD interaktif, **115 MB Debug / 112 MB Release RAM**, 0 validation errors/warnings, 0 leaks); demo 128-sprite lama dipindah ke `--demo-2d`.
- **Phase 8 (Selesai — Rendering 3D & 2D Next-Level):** *Directional Shadow Mapping* (3×3 PCF soft shadow) + 2 point lights (**8A**), material tekstur bindless + loader native glTF 2.0 `.glb`/`.gltf` (**8B**), serta animasi sprite sheet & tilemap batching 1 draw call (**8C**).
- **Phase 9 (Selesai — Gameplay Systems, Kinematics & Audio):** `shapeCast*`, `moveAndSlide*`, `ContactTracker` (`Enter`/`Stay`/`Exit`), & `SpatialGrid` broadphase (**9A**); typed `EventBus` (*zero-virtualism*) & `Prefab` `.arucsn` (**9B**); serta `aru.core:audio.*` berbasis `miniaudio 0.11.26` terisolasi (BGM streaming, SFX spasial 3D, *Null backend*) (**9C**).
- **Phase 10 (Selesai — Particles, Animation & Post-Processing):** `ParticleSystem`/`ParticleRenderer` instanced billboard 2D/3D (**10A**), skeletal animation glTF 2.0 (`aru.renderer:render3d.Animation`) + `CameraFollowRig`/`CameraShakeState` (**10B**), serta HDR offscreen `R16G16B16A16Sfloat` + Bloom + ACES Filmic Tonemapping + FXAA (`aru.renderer:postfx.PostProcessor`) (**10C**).
- **Phase 11 (Selesai — Profiling, Asset Packaging & Showcase Game):** GPU Timestamp Queries (`aru.core:graphics.Query`), `PipelineCache` otomatis pada `Device`, & `FrameProfiler` CPU/GPU per pass (**11A**); bundel biner `.arupak` dengan CRC-32 IEEE & mount LIFO di `AssetRegistry` (**11B**); serta showcase mini-game 3D (*Crystal Sentinel: Wave Survival*), mini-game 2D (*speedrun*), & mode **`--stress-test [frames]`** (**11C**).
- **Langkah Lanjut:** **Phase 12 — Multi-Target Portability** (Linux Wayland/X11 & Web/WASM + WebGPU — disampingkan sementara) di [docs/roadmap.md](docs/roadmap.md). Jalur UI/Editor paralel (`UI-0`–`UI-6`) dikelola di [docs/ui-roadmap.md](docs/ui-roadmap.md).

## Build, Test, dan Run

Prasyarat: **CMake ≥ 3.28**, **Ninja**, **GCC dengan dukungan C++26 Named Modules** (terverifikasi `g++ 16.2.0` MSYS2 UCRT64), **Vulkan SDK** (`find_package(Vulkan REQUIRED)` — header-only `Vulkan::Headers` serta **`slangc`** untuk target `aru_shaders`; `vulkan-1.dll` dimuat dinamis saat runtime tanpa menautkan `vulkan-1.lib`), serta **akses jaringan (Git + HTTPS)** saat *configure* pertama kali untuk mengunduh **VulkanMemoryAllocator `v3.5.0`** dan **`stb`** header-only bersama di root `CMakeLists.txt` via `FetchContent`. Target default menautkan **`aru`** (`aru_core`, `aru_renderer`, `aru_engine`) dengan **0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`. Lihat [Panduan Build](docs/building.md) untuk daftar preset, opsi CMake, dan troubleshooting lengkap.

### GCC (MinGW UCRT64) — Debug

```powershell
cmake --preset gcc-x64-debug
cmake --build --preset build-debug
ctest --preset test-debug
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe                                   # Showcase Mini-Game 3D Wave Survival (default)
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --smoke                           # smoke check lengkap (semua subsistem)
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --stress-test 180                 # long-run stress test & zero VMA drift check
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --pack bundle.arupak              # bungkus aset runtime ke bundel .arupak
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --pak bundle.arupak               # jalankan sandbox dari bundel .arupak
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --scene scene_default.arucsn      # jalankan file scene .arucsn (3D+2D auto)
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --scene <file> --mode 3d          # paksa mode 3d atau 2d
.\build\gcc-x64-debug\apps\sandbox\aru_sandbox.exe --demo-2d                         # mini-game 2D Tilemap + SpriteAnim + Speedrun
```

### GCC (MinGW UCRT64) — Release

```powershell
cmake --preset gcc-x64-release
cmake --build --preset build-release
ctest --preset test-release
```

### Mengaktifkan UI / Editor Opsional

```powershell
# ARU_BUILD_EDITOR=ON otomatis mengaktifkan ARU_BUILD_UI=ON
cmake --preset gcc-x64-debug -DARU_BUILD_EDITOR=ON
cmake --build --preset build-debug
ctest --preset test-debug
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke
```

## Dokumentasi

- [AGENTS.md](AGENTS.md) — Protokol orkestrasi & aturan kerja
- [Visi Produk](docs/vision.md) — 4 pilar keunikan Arunimesta, *Progressive Disclosure*, & strategi multi-target
- [Alur Aplikasi](docs/app-flow.md) — Blueprint Opsi 1 *Flow-First* + Opsi C *Hybrid* (`Editing`, `Preview/Pause/Stop`, `Play Scene`, *Sprite Micro-Editor*, & *Live Shader Hot-Reload*)
- [Arsitektur `aru.ui` & `aru.editor`](docs/ui-editor-architecture.md) — Cetak biru *Custom Zero-Virtualism UI*, wireframe 3 mode, `ThemeTokens`, & modularitas `aru.editor:Panels`
- [Spesifikasi UI Visual Polish Pass](docs/ui-polish-spec.md) — Spesifikasi `EditorFontSet`, 31 ikon SDF, primitif 96 byte, global shortcuts, & `EditorLayoutConfig`
- [Panduan Build](docs/building.md) — Prasyarat, preset CMake GCC-only, target, opsi, & troubleshooting
- [Referensi API Base](docs/api/base.md) — Dokumentasi lengkap `aru.core:base.*` (`Handle<T>`, `PinnedObject`, `Pool`, dll.) & facade `aru`
- [Referensi API Math](docs/api/math.md) — Dokumentasi lengkap `aru.core:math.*`
- [Referensi API Windowing](docs/api/windowing.md) — Dokumentasi lengkap `aru.core:windowing.*` (`DynLib`, `Window`, `Context`)
- [Referensi API Graphics](docs/api/graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–6B, `Handle<T>`, `std::reference_wrapper`, depth & bindless)
- [Referensi API Renderer](docs/api/renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`, *pipeline hot-reload*)
- [Referensi API Engine](docs/api/engine.md) — Dokumentasi lengkap `aru.engine` (`App`, `Behavior`, `Scene` ECS 2.0, `Collision`, `ARUCSN 1`, `Asset`)
- [Referensi API UI](docs/api/ui.md) — Dokumentasi `aru.ui` (opsional, di luar facade `aru`)
- [Referensi API Editor](docs/api/editor.md) — Dokumentasi `aru.editor` & `apps/editor` (opsional, di luar facade `aru`)
- [Arsitektur Besar](docs/architecture.md)
- [Roadmap Engine Runtime (Phase 0–12)](docs/roadmap.md)
- [Roadmap UI & Aplikasi (`UI-0`–`UI-6`)](docs/ui-roadmap.md)
- [Coding Style](docs/coding-style.md)
