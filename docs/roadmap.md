# Roadmap Pengembangan — Arunimesta Engine

Roadmap ini disusun untuk membangun **Arunimesta Engine** (2D/3D ringan/*stylized*, Vulkan 1.3/1.4 Modern, **C++26 Named Modules (GCC)**) secara bertahap dan terukur — dimulai dari fondasi RHI *graphics-first* hingga **Phase 4B**, arsitektur tooling `aru.ui` & `aru.editor` (**Phase 5A–7C**), konsolidasi **Refaktor C++26 GCC & Phase 7D**, **Roadmap Baru Engine Runtime (`Phase 8 – Phase 11`)**, serta **Roadmap Tahap II (`Phase 12 – Phase 16`)**. Jalur pengembangan UI/Editor paralel (`UI-0`–`UI-6`, branch kolaborasi `interface`) didokumentasikan terpisah di [ui-roadmap.md](ui-roadmap.md). Setiap perpindahan fase dan penambahan dependensi eksternal **wajib mendapat persetujuan pemilik proyek** sesuai [AGENTS.md](../AGENTS.md).

---

## Ringkasan Fase (Phase 0 – Phase 16)

| Fase | Fokus Utama | Primary Module / Partisi Baru | Milestone Verifikasi | Status |
| :--- | :--- | :--- | :--- | :--- |
| **Phase 0** | Fondasi orkestrasi, arsitektur, roadmap, coding style, `.clang-format`, `templates/` | — (dokumen & konfigurasi) | Dokumen lengkap & disetujui user | Selesai |
| **Phase 1** | Build system (`CMakeLists.txt`, cleanup referensi lama, `README.md`) & `base` | `aru.core:base.*`, `aru.core`, `aru` | Build C++23 modules hijau di GCC 16.2.0 + unit test `base` lulus | Selesai |
| **Phase 2** | Platform & Windowing Abstraction (backend Win32 Unicode `...W`) | `aru.core:windowing.*` | `aru_sandbox.exe` buka window, respon resize/input, mode `--smoke`, & `aru_core_windowing_tests` lulus | Selesai |
| **Phase 3A** | Vulkan 1.3/1.4 Bootstrap (dynamic loader, instance, surface, adapter, queue, device) | `aru.core:graphics.*` (`Types`, `Loader`, `Surface`, `Adapter`, `Queue`, `Device`, `Instance`) | `aru_core_graphics_tests` & `aru_sandbox.exe --smoke` lulus, 0 validation errors | Selesai |
| **Phase 3B** | Swapchain, Command, Sync & Animated Clear Screen | `aru.core:graphics.*` (`Sync`, `Swapchain`, `Command`) | `aru_core_graphics_tests` 8/8 & `--smoke` (7 frame + 1× recreate), 0 validation errors/warnings | Selesai |
| **Phase 4A** | Memori GPU (VMA `v3.5.0`), `:graphics.Buffer`, Staging Upload & *Deferred Destruction* | `aru.core:graphics.Buffer` (+ perluasan `Types`, `Command`, `Device`) | `aru_core_graphics_tests` 11/11 lulus, 256B round-trip `mismatches=0`, `allocationCount=0`, 0 validation errors/warnings | Selesai |
| **Phase 4B** | Slang (`slangc` → SPIR-V), `Shader`, Dynamic Rendering `Pipeline`, Push Constants & *First Triangle* *(checkpoint fondasi RHI Vulkan)* | `aru.core:graphics.*` (`Shader`, `Pipeline`) (+ perluasan `Types`, `Command`, `Device`) | *First Triangle* RGB teranimasi, **28/28 unit tests PASS** (`graphics` 13/13), 0 validation errors/warnings | Selesai |
| **Phase 5A** | Blueprint Visi, Arsitektur `aru.ui`/`aru.editor` & Wireframe/Mockup UI/UX | — (dokumen `vision.md`, `ui-editor-architecture.md`, penyelarasan arsitektur & roadmap) | Blueprint & wireframe 3 mode lengkap, tautan valid, nol kebocoran backend | Selesai (Blueprint) |
| **Phase 5B** | Fondasi `aru.core:math.*` & `aru.ui` Headless Core + *Command Bus* / Undo-Redo | `aru.core:math.*`, `aru.ui:*` (di luar facade `aru`) | Build Debug/Release 0 error/0 warning, **40/40 unit tests PASS** (`math` 5/5, `ui` 7/7 100% *headless* tanpa GPU) | Selesai |
| **Phase 5C** | UI Vulkan Renderer & `apps/editor` Wireframe Shell | `aru.core:graphics.Image`, `aru.editor:*`, `apps/editor` (`aru_editor.exe`) | Build Debug/Release 0 error/0 warning, **44/44 unit tests PASS** (`windowing` 8/8, `graphics` 14/14, `editor` 2/2), `aru_editor.exe --smoke` exit `0`, 0 validation errors/warnings, **0 byte** tooling di `aru` | Selesai |
| **Phase 5D** | Editor Visual Polish (`assets/UI.jpeg` Mockup, `stb_truetype` `.ttf`, & Menu Bar Popups) | Perluasan `aru.ui:*` (`DotGrid`, `TextMetrics` proporsional, `overlayDraws`, `MenuBar` popups, widget baru), `aru.editor:*`, `apps/editor` (`stb` header-only terisolasi) | Build Debug/Release 0 error/0 warning, **48/48 unit tests PASS** (`ui` 10/10, `editor` 3/3), `aru_editor.exe --smoke` exit `0` (`font=TTF`), 0 validation errors/warnings, **0 byte** `stb`/tooling di luar targetnya | Selesai |
| **Phase 6A** | `aru.renderer` (*Live Render Graph*, `Camera2D`, `Texture2D` + `stb_image`, & 2D `SpriteBatch`) + integrasi *Systems Mode* | `aru.renderer:graph.RenderGraph`, `aru.renderer:render2d.{Camera2D,Texture2D,SpriteBatch}`, `shaders/sprite2d.slang` | Build Debug/Release 0 error/0 warning, **52/52 unit tests PASS** (`renderer` 4/4 — **1.024 sprite dalam 1 GPU draw call**), `aru_editor.exe --smoke` exit `0` (`frames=10`, `font=TTF`, `totalDrawCalls=3`), 0 validation errors/warnings | Selesai |
| **Phase 6B** | Depth Buffer, Stylized 3D Renderer (`render3d.*`), Infinite 3D Floor Grid, & Axis Gizmo | `aru.renderer:render3d.{Camera3D,Mesh,Renderer3D}`, `shaders/{mesh3d,grid3d,gizmo3d}.slang` (+ dukungan Depth Buffer di `aru.core:graphics.*`) | Build Debug/Release 0 error/0 warning, **56/56 unit tests PASS** (`graphics` 15/15, `renderer` 7/7), 6/6 Slang shaders `spirv-val --target-env vulkan1.3` PASS, `aru_editor.exe --smoke` exit `0` (`dimension=3D`, `frames=14`, `totalDrawCalls=7`, `wireframeSupported=true`), `aru_sandbox.exe --smoke` exit `0`, 0 validation errors/warnings, 0 leaks | Selesai |
| **Phase 7A** | `aru.engine` Core (*Step-Loop*, Sparse-Set ECS, `.arucsn` Serializer, `AssetRegistry`) + Ray-Picking & Draggable 3D Axis Gizmo | `aru.engine:{App,Scene,Serializer,Asset}`, `aru.editor:ViewportInteraction` (+ `Ray3D`, `screenPointToRay()`, `highlightedAxis`) | Build Debug/Release 0 error/0 warning, **8/8 suites / 63/63 unit tests PASS** (`engine` 4/4, `renderer` 8/8, `editor` 5/5), 6/6 Slang shaders `spirv-val`, `aru_editor.exe --smoke` & `aru_sandbox.exe --smoke` exit 0, 0 validation errors/warnings, 0 leaks, 0 new third-party deps | Selesai |
| **Phase 7B** | Live *Visual Behavior* runtime, *Node Editor* interaktif, & Alur Opsi C Hybrid (`Play Scene` + `Preview/Pause/Stop`) | `aru.engine:Behavior` (+ `evaluateBehaviorStep()`, `.arucsn` perilaku, `std::from_chars`), `aru.ui` (`subtitle`, `clicked`), `aru.editor` (`PreviewState`, `cmdAddBehaviorNode`..`cmdUpdateBehaviorNode`), `apps/editor/headers/process_launcher.hpp`, `docs/app-flow.md` | Build Debug/Release 0 error/0 warning, **8/8 suites / 67/67 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 8/8, `engine` 6/6, `ui` 11/11, `editor` 6/6), 6/6 Slang shaders `spirv-val`, 8/8 smoke runs (incl. `aru_sandbox.exe --scene --smoke` Phase 7A & 7B + `aru_editor.exe --smoke`) exit 0, 0 validation errors/warnings, 0 leaks, 0 new third-party deps | Selesai |
| **Phase 7C** | *Sprite Micro-Editor* (`8×8`/`16×16`/`32×32` + PNG export), *3D Material Authoring*, *Live Shader Hot-Reload* (`Reload Shaders` + `Auto-Watch`), & pemisahan `headers/`/`modules/`/`sources/` | `aru.editor:SpriteMicroEditor`, `aru.ui` (`pixelCanvas()`), `aru.renderer` (`reloadPipeline()`, `reloadPipelines()`), `apps/editor/headers/{png_exporter,shader_compiler}.hpp`, `apps/editor/sources/stb_image_write_impl.cpp` | Build Debug/Release 0 error/0 warning, **8/8 suites / 71/71 unit tests PASS** (`base` 8, `windowing` 8, `graphics` 15, `math` 5, `renderer` 9, `engine` 7, `ui` 12, `editor` 7), `6/6` Slang shaders `spirv-val`, `6/6` smoke runs exit 0, 0 validation errors/warnings, 0 leaks, `pendingDestructions=0`, strict `headers/`/`modules/`/`sources/` separation, 0 new third-party repos | Selesai |
| **UI Visual Polish Pass** | **Opsi A + Opsi A + Modular Layout Refactor** — tipografi 3 skala `EditorFontSet`, 31 ikon SDF analitis, primitif GPU 96 byte (`GradientRoundedRect`/`SoftShadow`/`Icon`), widget polish, `KeyCode::Delete` + `setIconRgba8()`, global keyboard shortcuts, & `aru.editor:Panels` + `EditorLayoutConfig` popover `Settings` | `aru.editor:Panels` (`panels.cppm`, `panels.cpp`, `workspace_commands.cpp`), perluasan `aru.ui` (`UiFontStyle`, `UiIconId`, `ThemeTokens`, `ScrollRegionDesc`, overlay/dropdown/segmented), `aru.core:windowing` (`Delete`, `setIconRgba8`) | Build Debug/Release 0 error/0 warning, **8/8 suites / 76/76 unit tests PASS** (`base` 8, `windowing` 10, `graphics` 15, `math` 5, `renderer` 9, `engine` 7, `ui` 14, `editor` 8), `6/6` Slang shaders `spirv-val`, `6/6` smoke runs exit 0, 0 validation errors/warnings, 0 leaks, 0-byte tooling isolation | Selesai |
| **Refaktor C++26 GCC & Kolaborasi** | Migrasi runtime ke **C++26 (GCC-only)**, model `Handle<T>` & single pinned `class T`, konvensi `snake_case`/AAA init, serta pemisahan build kolaborasi `engine` vs `interface` | `aru.core:base.Handle`, `engine/cmake/{ui,editor}.cmake`, `tests/cmake/ui_editor_tests.cmake` | Build runtime & cross-check `UI+Editor` 0 error/0 warning, `aru_editor.exe --smoke` exit 0, branch `main`/`engine`/`interface` terisolasi | Selesai |
| **Phase 7D** | Konsolidasi Runtime: `Play Scene` 3D+2D terpadu (`--mode auto|3d|2d`), perluasan `BehaviorGraph` (Paket A/B/C), **ECS 2.0** (custom components + `forEach<Ts...>`), **`aru.engine:Collision`** 2D+3D + `ARUCSN 1` `collider.*`, & **Interactive ECS 2.0 + Collision Arena** di `aru_sandbox.exe` *(portability dipindah ke Phase 12)* | `aru.engine:Collision`, perluasan `aru.engine:{App,Behavior,Scene,Serializer}`, `apps/sandbox` (Arena 3D+2D) | Build Debug/Release 0 error/0 warning, **6/6** runtime tests & **8/8** UI+Editor cross-check PASS, **5/5** sandbox smoke exit 0, Arena RAM **115 MB/112 MB** (Debug/Release), 0 validation errors/warnings, 0 leaks | Selesai |
| **Phase 8** | **Rendering 3D & 2D Next-Level** (*Graphics-First*): **8A** Directional Shadow Mapping (PCF soft shadow) & Point Lights; **8B** Textured 3D Materials (bindless) & glTF 2.0 Loader minimal; **8C** 2D Sprite Sheet Animation & Tilemap batching | Perluasan `aru.renderer:{render3d,render2d}`, `shaders/` | Arena 3D berbayangan real-time, model `.glb`/`.gltf` bertekstur, & sprite 2D teranimasi di `aru_sandbox.exe` (`0` validation errors) | Selesai |
| **Phase 9** | **Gameplay Systems, Kinematics & Audio**: **9A** `shapeCast` sweep, `moveAndSlide` 2D/3D, *Collision Enter/Stay/Exit*, broadphase grid/BVH; **9B** Typed Event Bus (*zero-virtualism*) & Prefab Instancing `.arucsn`; **9C** Audio Runtime (`aru.core:audio`, SFX polyphonic, BGM streaming, spatial 2D/3D) | `aru.engine:{Collision,Events,Prefab}`, `aru.core:audio` | Gerakan karakter *move-and-slide* mulus, ratusan collider ringan, & SFX/BGM nyata di `aru_sandbox.exe` | Selesai |
| **Phase 10** | **Particles, Animation & Post-Processing**: **10A** Instanced Particle System 2D/3D (1 draw call); **10B** Keyframe/Skeletal Animation (glTF skinning) & Camera Follow/Shake; **10C** RenderGraph Post-Processing (HDR offscreen, Bloom ringan, ACES Tonemapping, FXAA) | `aru.renderer:{particles,postfx}`, perluasan `aru.renderer:render3d` | Visual *stylized* lengkap: bayangan + partikel + animasi + bloom/tonemap di `aru_sandbox.exe` | Selesai |
| **Phase 11** | **Profiling, Asset Packaging & Showcase Game**: **11A** GPU Timestamp Queries, CPU/GPU Pass Profiler & `PipelineCache`; **11B** Asset Bundle (`.arupak`) & cache biner; **11C** Showcase Mini-Game 2D/3D (*long-run stress test*) | Perluasan `aru.core:graphics`, `aru.renderer:graph`, `aru.engine:Asset`, `apps/sandbox` | Rilis standalone ramping + metrik waktu GPU per-pass aktif + uji stabilitas memori jangka panjang | Selesai |
| **Phase 12** | **Data-Driven Scene & Runtime Unification**: **12A** Komponen ECS & ekstensi `ARUCSN 1` (PointLight, Material, Model, SpriteAnim, Tilemap, Particle, Audio, CameraRig, `SceneEnvironment`); **12B** `SceneRuntime` generik; **12C** Ekspansi `BehaviorGraph` | `aru.engine:Components`, `aru.engine:Runtime`, perluasan `Serializer`/`Prefab`/`Behavior` | Fitur Phase 8–11 dimuat murni dari `.arucsn` tanpa hardcode di `main.cpp` | Selesai |
| **Phase 13** | **In-Game Runtime UI / HUD & Text Rendering**: **13A** Font & text rendering ringan di runtime; **13B** `aru.engine:Hud` (anchor, `Text`/`Panel`/`ProgressBar`/`Image`/`Button`); **13C** Terapkan di *Crystal Sentinel* & `--demo-2d` | Perluasan `aru.renderer`, `aru.engine:Hud` | Title screen, HUD skor/HP/Wave/Timer, pause & game over interaktif (**0 byte** kode Editor) | Terencana |
| **Phase 14** | **Project Manifest (`.aruproj`) & Modular Game Export**: **14A** Feature flags CMake (`ARU_ENABLE_2D/3D/AUDIO/PARTICLES/POSTFX`); **14B** `.aruproj` + CLI export (`.arupak` + `.spv` minimal); **14C** Benchmark 2D-only vs 3D-only vs Full | Build CMake modular, CLI export, `aru.engine:Project` | Export game 2D dengan **0 byte** kode/shader 3D (dan sebaliknya) | Terencana |
| **Phase 15** | **Gameplay Physics, Input Action & Save System**: **15A** Input Action Map & Gamepad (XInput); **15B** RigidBody 2D/3D ringan; **15C** Save/Load game state (CRC-32) & A* Pathfinding 2D | `aru.core:windowing`, `aru.engine:{Physics,Save,Pathfinding}` | Fisika responsif, dukungan controller, AI pathfinding, & save progress | Terencana |
| **Phase 16** | **Multi-Target Portability** *(Disampingkan Sementara)*: Backend Linux (`windowing/linux/` Wayland/X11) & Profil Web/WASM + WebGPU (Slang → `WGSL`) | `engine/sources/core/windowing/linux/`, profil CMake Web/WebGPU | Build & smoke lintas target saat dijadwalkan | Disampingkan Sementara |

---

## Rincian Setiap Fase

### Phase 0 — Fondasi Orkestrasi & Arsitektur
- **Deliverable:**
  - [AGENTS.md](../AGENTS.md) (protokol orkestrasi *human-in-the-loop* & Definition of Done).
  - [docs/architecture.md](architecture.md) (5-layer, C++23 module partition, hybrid ownership, desain Vulkan 1.3/1.4).
  - [docs/roadmap.md](roadmap.md) (dokumen ini).
  - [docs/coding-style.md](coding-style.md) (konvensi penamaan, anatomi `.cppm`/`.cpp`, formatting).
  - Penyelarasan [.clang-format](../.clang-format) & perapian syntax [templates/](../templates/).
- **Verifikasi:** Validasi syntax C++23 template dengan `g++ 16.2.0` (`-std=c++23 -fmodules -fsyntax-only`), audit konsistensi konvensi, dan pemeriksaan `git status`.

---

### Phase 1 — Build System & Core Base (`aru.core:base.*`)
- **Partisi Modul:**
  - `aru.core:base.Types` — konstanta & utilitas dasar berbasis `<cstdint>`/`<cstddef>` (`invalidIndex`, `invalidGeneration`, `Platform`, `currentPlatform()`, `platformName()`).
  - `aru.core:base.Owner` — `template <typename T> using Owner = std::unique_ptr<T>;` khusus untuk *data class*.
  - `aru.core:base.Error` — tipe `Error`, `ErrorCode`, helper `std::expected` / `std::unexpected`.
  - `aru.core:base.Log` — logging ringan terlevel (`Trace/Debug/Info/Warn/Error`) memakai `<print>`.
  - `aru.core:base.Flags` — helper bitwise untuk `enum class : uint32_t` + `*FlagBits`.
  - `aru.core:base.Pool` — `GenerationalHandle<Tag>` & `ResourcePool<Data, Tag>`.
  - `aru.core` (`engine/modules/core/lib.cppm`) & `aru` (`engine/modules/aru.cppm`).
- **Deliverable:**
  - Membersihkan referensi folder lama (`winaru`, `renaru`, `aru`) di `CMakeLists.txt` dan memperbarui `README.md`.
  - Menyiapkan `engine/`, `apps/sandbox/`, dan `tests/`.
  - Evaluasi penggunaan test runner ringan (atau harness tes C++ minimal buatan sendiri tanpa dependensi eksternal — dimintakan persetujuan user).
- **Verifikasi:** Configure & build preset GCC Debug + Release berhasil tanpa warning baru; unit test `Owner`, `Error`, `Flags`, dan `ResourcePool`/`GenerationalHandle` lulus 100%.
- **Risiko Teknis:** Perbedaan perilaku *module dependency scanning* CMake 4.x / Ninja pada GCC 16.2.0 vs Clang/MSVC; mitigasi dengan menjaga semua `FILE_SET CXX_MODULES` eksplisit dan memverifikasi sejak unit pertama.

---

### Phase 2 — Platform & Windowing Layer (`aru.core:windowing.*`)
- **Partisi Modul:**
  - `aru.core:windowing.Event` — struktur event OS-agnostic (Close, Resize, Minimize, Focus, Key, Mouse).
  - `aru.core:windowing.Input` — polling state keyboard/mouse sederhana.
  - `aru.core:windowing.DynLib` — pemuat library dinamis (`LoadLibraryW` / `GetProcAddress` di Win32).
  - `aru.core:windowing.Window` — *data class* `Window` (`Owner<Window>`) + `handle::Window` + penyedia `NativeSurfaceHandle`.
  - `aru.core:windowing.Context` — *data class* `Context` (owner seluruh `WindowOwner`) + `handle::Context` (`createWindow`, `destroyWindow`, `pollEvents`, `events`, `windowCount`).
- **Deliverable:**
  - Implementasi backend `engine/sources/core/windowing/win32/` memakai API Unicode `...W` & UTF-8 ↔ `std::wstring`.
  - Penanganan resize, minimize/restore, DPI awareness, dan penutupan window deterministik.
  - Unit test `aru_core_windowing_tests` dan mode CLI `aru_sandbox.exe --smoke` + interaktif.
- **Verifikasi:** `aru_sandbox.exe` membuka window, mencatat event resize/keyboard/mouse ke log, mode `--smoke` lulus, dan keluar bersih tanpa crash atau leak.
- **Risiko Teknis:** Re-entrancy Win32 `WndProc` saat drag-resize atau close; mitigasi dengan menyimpan pointer `Window*` via `GWLP_USERDATA` secara hati-hati dan memisahkan antrean event dari penghancuran objek.

---

### Phase 3A — Vulkan 1.3/1.4 Bootstrap (`aru.core:graphics.*`) — Selesai
- **Partisi Modul:**
  - `aru.core:graphics.Types` — enum/flags/value types backend-agnostic (`ApiVersion`, `AdapterType`, `AdapterPreference`, `QueueFlag`, `FeatureFlag`, `Format`, `PresentMode`, `ImageUsageFlag`, `ClearColor`, `Extent2D`, `QueueFamilyInfo`).
  - `aru.core:graphics.Loader` — dynamic loader `vulkan-1.dll` / `libvulkan.so.1` lewat `aru::windowing::DynLib` (header-only `Vulkan::Headers`, `#define VK_NO_PROTOTYPES`, tanpa link `vulkan-1.lib`).
  - `aru.core:graphics.Surface` — jembatan `NativeSurfaceHandle` → handle surface opaque (`uint64_t`), diisolasi di `surface_vulkan.cpp`.
  - `aru.core:graphics.Adapter` — enumerasi & pemilihan adapter (cek dukungan baseline Vulkan 1.3: Dynamic Rendering, Sync2, Timeline Semaphore, Buffer Device Address, Descriptor Indexing, Swapchain; dukungan presentasi surface; skor `HighPerformance`/`LowPower`/`Any`).
  - `aru.core:graphics.Queue` — handle queue non-owning (`graphics`, `present`, `compute`, `transfer`) dengan `waitIdle()`.
  - `aru.core:graphics.Device` — logical device + ownership `QueueOwner`, deduplikasi queue family & berbagi `QueueOwner`, opt-in Vulkan 1.4 (`enableApi14IfSupported`, tanpa aktivasi spekulatif struct fitur Vulkan 1.4).
  - `aru.core:graphics.Instance` — negosiasi versi API Vulkan 1.3/1.4, `ValidationMode` (`Auto`/`Enabled`/`Disabled`), `requireValidation`, penghitung error/warning atomik, dan kepemilikan deterministik (`devices` → `surfaces` → `adapters` → debug messenger → native instance → `loader`).
- **Deliverable:**
  - Header internal GMF `engine/sources/core/graphics/vulkan/vulkan_internal.hpp` dan 6 unit implementasi `engine/sources/core/graphics/vulkan/*_vulkan.cpp`.
  - Konfigurasi `find_package(Vulkan REQUIRED)` (tanpa `COMPONENTS Headers`) + `PRIVATE Vulkan::Headers` di `engine/CMakeLists.txt`.
  - Unit test `aru_core_graphics_tests` ([tests/core_graphics_tests.cpp](../tests/core_graphics_tests.cpp)), bootstrap graphics di `aru_sandbox.exe` (interaktif & `--smoke`), dan referensi API [docs/api/graphics.md](api/graphics.md).
- **Verifikasi:** `aru_core_graphics_tests` (`ApiVersion`, `Loader`, mode validasi & enumerasi adapter, lifecycle end-to-end `Surface`/`Adapter`/`Device`/`Queue`, siklus berulang teardown `Instance` sebelum `Context`, plus `static_assert` `PinnedDataClass` & non-polimorfik) serta verifikasi `0 validation errors` pada `aru_sandbox.exe --smoke`.

---

### Phase 3B — Swapchain, Command, Sync & Animated Clear Screen (`aru.core:graphics.*`) — Selesai
- **Partisi Modul:**
  - `aru.core:graphics.Sync` — `BinarySemaphore` dan `TimelineSemaphore` (counter 64-bit, `value()`, `wait()`, `signal()`, menggantikan kebutuhan `Fence`) serta `BinarySemaphoreOp` dan `TimelineSemaphoreOp`.
  - `aru.core:graphics.Swapchain` — pembuatan, `acquireNextImage()`, `recreate()` dengan penanganan `oldSwapchainRetired`, `Suboptimal` vs `OutOfDate`, dan semaphore *render-finished* per-swapchain-image (`renderFinishedSemaphore(imageIndex)`).
  - `aru.core:graphics.Command` — `CommandPool` & `CommandBuffer` + transisi layout Synchronization2 (`transitionSwapchainImage()`) dan *Dynamic Rendering* clear (`beginSwapchainRendering()` / `endRendering()`).
  - Perluasan `:graphics.Types` (`infiniteTimeout`, `ImageLayout`, `LoadOp`, `StoreOp`, `PipelineStageFlag`, `SwapchainStatus`), `:graphics.Queue` (`QueueSubmitDesc`, `QueuePresentDesc`, `submit()`, `present()`), dan `:graphics.Device` (factory & counter untuk `Swapchain`, `CommandPool`, `BinarySemaphore`, `TimelineSemaphore`).
- **Deliverable:** Loop *animated clear screen* 2 *frames-in-flight* di `aru_sandbox.exe` (mode interaktif `1280×720` tahan resize/minimize & mode `--smoke`), unit test `aru_core_graphics_tests`, dan pembaruan [docs/api/graphics.md](api/graphics.md).
- **Verifikasi:**
  - Build Debug hijau; **`aru_core_graphics_tests` 8/8** lulus (termasuk `graphics.Sync`, `graphics.Command`, dan `graphics.Swapchain and Clear Screen loop`).
  - `aru_sandbox.exe --smoke` lulus: **7 frame** (5 frame → `recreate()` eksplisit → 2 frame), **0 Vulkan validation errors** & **0 warnings**.
  - Penanganan resize, window minimized (`0×0`), dan urutan destruksi deterministik `~Device()` terverifikasi.

---

### Phase 4A — Memori GPU (VMA `v3.5.0`), Buffer, Staging Upload & *Deferred Destruction* — Selesai
- **Partisi Modul & Perluasan:**
  - `aru.core:graphics.Buffer` — `BufferTag`, `BufferHandle` (`aru::base::GenerationalHandle<BufferTag>`), `BufferDesc`, `BufferInfo`, `BufferCopyRegion`, serta record internal non-ekspor `BufferRecord` dan `PendingBufferDestroy` berbasis `aru::base::ResourcePool`.
  - Perluasan `:graphics.Types` (`PipelineStageFlag::Host`, `MemoryUsage`, `BufferUsageFlag` / `BufferUsageFlagBits`, `MemoryStats`).
  - Perluasan `:graphics.Command` (`copyBuffer()`, `bufferBarrier()` menggunakan Synchronization2 dengan validasi batas, flag `TransferSrc`/`TransferDst`, `size == 0`, dan overlap same-buffer).
  - Perluasan `:graphics.Device` (`createBuffer()`, `isBufferAlive()`, `bufferInfo()`, `writeBuffer()`, `readBuffer()`, `destroyBuffer()`, `deferDestroyBuffer()`, `collectDeferredDestructions()`, `uploadBufferData()`, `bufferCount()`, `pendingDestructionCount()`, `memoryStats()`).
- **Deliverable:**
  - Integrasi **VulkanMemoryAllocator `v3.5.0`** header-only via CMake `FetchContent` (`GIT_SHALLOW TRUE`, `VMA_BUILD_DOCUMENTATION OFF`, include `SYSTEM PRIVATE` tanpa link `vulkan-1.lib`), `vma_internal.hpp`, `vma_impl.cpp` (warning suppression lokal `-w` / `/w`), `buffer_vulkan.cpp`, dan urutan destruksi `~Device()` terbaru (`vmaDestroyBuffer` pada antrean *deferred* & pool aktif → `vmaDestroyAllocator` sebelum `queues`/`destroyDevice`).
  - Smoke buffer Phase 4A di `aru_sandbox.exe --smoke`, pemanggilan `device.collectDeferredDestructions()` di loop mode interaktif, pengujian baru pada `tests/core_graphics_tests.cpp`, dan pembaruan [docs/api/graphics.md](api/graphics.md) serta [docs/building.md](building.md).
- **Verifikasi:**
  - **`aru_core_graphics_tests` 11/11** lulus (termasuk `graphics.Memory and Buffer lifecycle`, `graphics.Buffer GPU staging upload and readback round-trip`, dan `graphics.Buffer deferred destruction via TimelineSemaphore`).
  - Round-trip 256B GPU: **`mismatches=0`**, **`allocationCount=0`**, **0 Vulkan validation errors** & **0 warnings**.

---

### Phase 4B — Slang, Shader, Dynamic Rendering Pipeline, Push Constants & *First Triangle* — Selesai
- **Catatan Checkpoint:** Phase 4B menjadi ***checkpoint* fondasi RHI Vulkan**. Setelah milestone ini lulus, ekspansi rendering 2D/3D di-*pause* sementara agar arsitektur tooling UI & Editor (`Phase 5A–5C`) dibangun di atas fondasi yang bersih terlebih dahulu.
- **Partisi Modul & Perluasan:**
  - `aru.core:graphics.Shader` — `ShaderTag`, `ShaderHandle`, `ShaderDesc`, `ShaderStageDesc` (+ record internal `ShaderRecord`), validasi magic number SPIR-V `0x07230203u`, dan penghancuran aman segera setelah pipeline selesai dikompilasi.
  - `aru.core:graphics.Pipeline` — `PipelineTag`, `PipelineHandle`, `PrimitiveTopology`, `PolygonMode`, `CullMode`, `FrontFace`, `BlendMode`, `PushConstantRange`, `GraphicsPipelineDesc` (+ record internal `PipelineRecord`, `PendingPipelineDestroy`) berbasis Vulkan 1.3 Dynamic Rendering dengan dynamic viewport/scissor dan *vertex input state* kosong untuk **BDA vertex pulling**.
  - Perluasan `:graphics.Types` (`PipelineStageFlag::VertexShader` / `FragmentShader`, `ShaderStageFlag` / `ShaderStageFlagBits`, `IndexType`, `Viewport`, `Rect2D`).
  - Perluasan `:graphics.Command` (`setViewport()`, `setScissor()`, `bindGraphicsPipeline()`, `pushConstants()`, `bindIndexBuffer()`, `draw()`, `drawIndexed()`, dan access mask shader read pada `bufferBarrier()`).
  - Perluasan `:graphics.Device` (`createShader()`, `isShaderAlive()`, `destroyShader()`, `shaderCount()`, `createGraphicsPipeline()`, `isPipelineAlive()`, `destroyPipeline()`, `deferDestroyPipeline()`, `pipelineCount()`, serta `collectDeferredDestructions()` / `pendingDestructionCount()` terpadu untuk buffer & pipeline; fitur kondisional `shaderDrawParameters` dan `fillModeNonSolid`).
- **Deliverable:**
  - Otomasi kompilasi shader **Slang (`slangc` → SPIR-V 1.6)** lewat [shaders/CMakeLists.txt](../shaders/CMakeLists.txt) (`aru_shaders`, `ARU_SHADERS_DIR`) dan [shaders/triangle.slang](../shaders/triangle.slang).
  - Implementasi `shader_vulkan.cpp`, `pipeline_vulkan.cpp`, serta *animated RGB First Triangle* di [apps/sandbox/sources/main.cpp](../apps/sandbox/sources/main.cpp) (judul `"Arunimesta Sandbox — Phase 4B"`, BDA vertex pulling & push constants, mode `--smoke` 7 frame segitiga + 1× recreate).
  - Pembaruan [docs/api/graphics.md](api/graphics.md), [docs/api/base.md](api/base.md), dan [docs/building.md](building.md).
- **Verifikasi:**
  - Build Debug & Release hijau (**0 error, 0 warning**).
  - **3/3 CTest suites, 28/28 unit tests PASS** (`base` 8/8, `windowing` 7/7, `graphics` 13/13 termasuk `graphics.Shader and Pipeline lifecycle` dan `graphics.First Triangle draw and indexed draw`).
  - `aru_sandbox.exe --smoke` lulus: 7 frame segitiga + 1× swapchain recreate, `pipelineCount=0`, `shaderCount=0`, `bufferCount=0`, `allocationCount=0`, **0 Vulkan validation errors** & **0 warnings**.

---

### Phase 5A — Blueprint Visi, Arsitektur `aru.ui`/`aru.editor` & Wireframe/Mockup UI/UX — Selesai (Blueprint)
- **Deliverable:**
  - [docs/vision.md](vision.md) — model produk hybrid (library C++23 + `apps/editor`, 2D+3D non-AAA, tooling UI dulu), 4 pilar keunikan Arunimesta, perbandingan ringkas terhadap engine populer, serta strategi 1 codebase / 1 editor multi-target (*step-based main loop* & I/O siap sinkron/asinkron).
  - [docs/ui-editor-architecture.md](ui-editor-architecture.md) — cetak biru Opsi A (*Custom Zero-Virtualism UI* `aru.ui` & *Modular Workspace Shell* `aru.editor` di luar facade `aru`), 4 lapisan internal `aru.ui`, alur *Wireframe → Mockup → Implementasi*, wireframe ASCII 3 mode (`Creator`, `Builder`, `Systems`), serta kontrak `ThemeTokens`.
  - Penyelarasan [docs/architecture.md](architecture.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md).
- **Catatan Iterasi *Mockup*:** Blueprint dan wireframe arsitektur sudah selesai; iterasi *mockup* visual opsional (nilai final `ThemeTokens` bersama UI/UX designer atau eksplorasi visual) dapat dilakukan sebelum atau paralel dengan **Phase 5B** tanpa menghambat implementasi *headless core*.
- **Verifikasi:** Audit tautan Markdown relatif, kepatuhan konvensi `AGENTS.md`, diagram Mermaid bebas tag HTML, dan nol kebocoran simbol backend/exception/`virtual` pada seluruh contoh kode.

---

### Phase 5B — Fondasi `aru.core:math.*` & `aru.ui` Headless Core — Selesai
- **Partisi Modul:**
  - `aru.core:math.*` — 5 partisi value types matematika 2D/3D (`Types`, `Vec`, `Rect`, `Mat` *column-major* Vulkan NDC depth `[0, 1]` dengan `perspective(..., flipY = true)`/`ortho()`, `Quat` urutan Euler `Y * X * Z` + *shortest-path* `slerp()`), diekspor ulang lewat `aru.core` dan facade `aru`.
  - `aru.ui` *(target terpisah `aru_ui`, **0 byte** di `aru` / build game, nol referensi `aru::graphics`)* — 6 partisi: `:Types` (`WidgetId`, `Color`, `DrawPrimitiveKind`, `UiDrawCommand`, `UiRefreshMode`, `FrameRefreshHint`, `TextMetrics`), `:Theme` (`ThemeTokens` 6 kategori, `wireframeNeutralTheme()`, `darkDefaultTheme()`), `:Layout` (`LayoutTree` *2-pass solver* & *water-fill*), `:Command` (`CommandPayload`, `CommandHandler`, `CommandHistory` *zero-virtualism* Undo/Redo), `:Context` (Opsi A Hybrid *retained state* + *declarative 2-pass*, guard `hasCursorPosition`, dirty flag `setRefreshMode()`), dan `:Widgets` (`beginPanel`/`endPanel`, `label`, `button`, `toggle`, `sliderFloat`, `splitter`, `tabBar`, `viewportSlot`, `beginGraphCanvas`/`graphNode`/`graphEdge`/`endGraphCanvas`).
- **Deliverable:**
  - Referensi API [docs/api/math.md](api/math.md) dan [docs/api/ui.md](api/ui.md), serta pembaruan [docs/api/base.md](api/base.md) dan [docs/building.md](building.md).
  - Unit test [tests/core_math_tests.cpp](../tests/core_math_tests.cpp) (`aru_core_math_tests`) dan [tests/ui_tests.cpp](../tests/ui_tests.cpp) (`aru_ui_tests`).
- **Verifikasi:**
  - Build Debug & Release hijau (**0 error, 0 warning**).
  - **5/5 CTest suites, 40/40 unit tests PASS** (`base` 8/8, `windowing` 7/7, `graphics` 13/13, `math` 5/5, `ui` 7/7 — 100% *headless* tanpa window/GPU).
  - `aru` runtime facade tidak mengekspor maupun menautkan `aru_ui`.

---

### Phase 5C — UI Vulkan Renderer & `apps/editor` Wireframe Shell — Selesai
- **Partisi Modul & Target:**
  - `aru.core:windowing.*` — penambahan `EventType::TextInput` (`uint32_t codepoint` dengan decoding surrogate pair UTF-16 `WM_CHAR`), `infiniteWaitMs`, dan `handle::Context::waitEvents()`.
  - `aru.core:graphics.Image` — `ImageHandle`, `SamplerHandle`, `FilterMode`, `AddressMode`, `ImageDesc`, `ImageInfo`, `SamplerDesc`, staging upload gambar, *offscreen rendering* (`transitionImage()`, `beginRendering()`), serta tabel tekstur bindless global (`maxBindlessTextures = 1024u`, `GraphicsPipelineDesc::useBindlessTextures`, fitur kondisional `shaderDemoteToHelperInvocation`).
  - `aru.editor` (`aru_editor_lib`, **0 byte** di `aru` / `aru_sandbox.exe`, nol referensi `aru::graphics`) — `:Types` (`EditorLayerMode`, `TargetBuildProfile`, `EditorFrameStats`, `EditorGraphNode`, `EditorWorkspaceState`) & `:Workspace` (`initEditorWorkspace()`, dispatcher Undo/Redo `CommandHistory`, `buildEditorWorkspace()`).
  - `shaders/ui.slang` → `ui.spv` (SDF + bindless) dan `apps/editor` (`aru_editor.exe` + font atlas bitmap 8×16 bawaan `font8x16.hpp`).
- **Deliverable:** `aru_editor.exe` interaktif (`1280×720`) dalam mode *Wireframe* 3 mode (`Creator` | `Builder` | `Systems`), *Target Profile Switcher*, docking splitter dasar, mode refresh `Auto` (`waitEvents(250u)`) / `PowerSaver` (~60 Hz) / `Uncapped`, *Viewport Slot* *First Triangle* offscreen, dokumentasi [docs/api/editor.md](api/editor.md), pembaruan [windowing.md](api/windowing.md), [graphics.md](api/graphics.md), & [building.md](building.md), serta unit test [tests/editor_tests.cpp](../tests/editor_tests.cpp).
- **Verifikasi:**
  - Build Debug & Release hijau (**0 error, 0 warning**).
  - **6/6 CTest suites, 44/44 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `ui` 7/7, `editor` 2/2).
  - `aru_editor.exe --smoke` exit **`0`** (8 frame 2-pass + 1× recreate), **0 Vulkan validation errors & warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`).
  - `aru` dan `aru_sandbox.exe` terisolasi penuh (tidak menautkan `aru_ui` maupun `aru_editor_lib`).

---

### Phase 5D — Editor Visual Polish (`assets/UI.jpeg`, `stb_truetype` `.ttf`, & Menu Bar Popups) — Selesai
- **Perluasan `aru.ui:*` & `aru.editor:*`:**
  - `aru.ui:Types` & `:Theme`: `DrawPrimitiveKind::DotGrid = 6`, `TextMetrics` proporsional (`asciiAdvances`, `useProportional`, `advanceOf(char)`), serta perluasan `ThemeTokens` (`accentSecondary`, `accentWarm`, 20 token warna) dan palet **Arunimesta Dark Theme** (`darkDefaultTheme()` selaras `assets/UI.jpeg` & `assets/icon.png`).
  - `aru.ui:Context` & `:Widgets`: layer popup `overlayDraws`, `ActiveMenuPopup`, guard anti *click-through* `closeMenuAtEndOfFrame`, `handle::UiContext::textInputCodepoints()`, `ButtonTone`/`ButtonDesc`, `separatorVertical`/`separatorHorizontal`/`spacer`, `beginMenuBar`/`endMenuBar`/`beginMenu`/`menuItem`/`menuSeparator`/`endMenu`, `collapsingHeader`, `searchBox`, `sliderFloatRow`, `tabBar` dengan bottom accent bar, `GraphNodeDesc` (header berwarna & port), dan latar `DotGrid` pada `beginGraphCanvas`.
  - `aru.editor`: tata letak 2-baris **Menu Bar + Grouped Toolbar**, `darkTheme{true}` default, `EditorFrameStats::gpuDrawCalls{2u}`, `EditorBuildResult::requestExit` (`File -> Exit`), filter live `SceneSearch` + toggle visibilitas `[o]`/`[-]`, `ViewportHeader`, tab `Inspector | Overrides`, serta status bar `GPU Draws: 2` / `UI Prims`.
- **Tipografi `stb_truetype` `.ttf` Terisolasi (`apps/editor`):** Integrasi opsional `stb` header-only via `FetchContent` ketat di [apps/editor/CMakeLists.txt](../apps/editor/CMakeLists.txt) (`stb_truetype_impl.cpp` dengan `-w`/`/w`, `font_ttf.hpp`, atlas `512×512` 2×2 oversampled, fallback `font8x16.hpp`) — **0 byte** di `aru`, `aru_core`, `aru_ui`, `aru_editor_lib`, maupun `aru_sandbox.exe`.
- **Deliverable:** Pembaruan visual `aru_editor.exe` (`"Arunimesta Editor — Phase 5D"`), perluasan [tests/ui_tests.cpp](../tests/ui_tests.cpp) & [tests/editor_tests.cpp](../tests/editor_tests.cpp), serta pembaruan [docs/api/ui.md](api/ui.md), [docs/api/editor.md](api/editor.md), dan [docs/building.md](building.md).
- **Verifikasi:**
  - Build Debug & Release hijau (**0 error, 0 warning**).
  - **6/6 CTest suites, 48/48 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `ui` 10/10, `editor` 3/3).
  - `aru_editor.exe --smoke` exit **`0`** (**`font=TTF`**, 8 frame 2-pass + `DotGrid` + popup overlay + 1× recreate), **0 Vulkan validation errors & warnings**, **0 leaks**.

---

### Phase 6A — `aru.renderer` (*Live Render Graph*, `Camera2D`, `Texture2D` + `stb_image`, & 2D `SpriteBatch`) — Selesai
- **Partisi Modul & Shader:**
  - Primary module **`aru.renderer`** (target **`aru_renderer`**, diekspor ulang oleh facade **`aru`**; **0 byte** `aru_ui`, `aru_editor_lib`, & `stb_truetype` di dalam `aru`).
  - `aru.renderer:graph.RenderGraph` (`namespace aru::renderer`) — *live pass registry* (`RenderPassId`, `RenderPassKind`, `RenderPassDesc`, `RenderPassInfo`, `RenderGraph`) dan agregasi `totalDrawCalls()`/`totalPrimitives()` khusus pass aktif.
  - `aru.renderer:render2d.Camera2D` (`namespace aru::render2d`) — kamera ortografis Vulkan 2D *trivially copyable* (`safeZoom()`, `viewMatrix()`, `projectionMatrix()`, `viewProjectionMatrix()`, `screenToWorld()`/`worldToScreen()`, `pan()`, `panByScreenDelta()`, `zoomAt()`).
  - `aru.renderer:render2d.Texture2D` (`namespace aru::render2d`) — `DecodedImage`, `Texture2D`, `decodeImageFile()`, `decodeImageMemory()`, `makeCheckerboardImage()`, `createTexture2D()`, `loadTexture2D()`, `destroyTexture2D()` dengan `stb_image.h` terisolasi penuh di `engine/sources/renderer/stb_image_impl.cpp` (`-w`/`/w`, `stbi_set_flip_vertically_on_load(0)`).
  - `aru.renderer:render2d.SpriteBatch` (`namespace aru::render2d`) — *pinned data class* + `handle::SpriteBatch`, layout GPU `80 byte` (`GpuSpriteInstance` + `PushConstants` kolom vektor eksplisit cocok dengan [shaders/sprite2d.slang](../shaders/sprite2d.slang)), *dynamic buffer growth*, *stable sort* berdasarkan `sortLayer`, dan emisi **1 GPU draw call**.
- **Integrasi Editor & Build:**
  - Root [CMakeLists.txt](../CMakeLists.txt) menyatukan `FetchContent(stb)` tunggal untuk `stb_image` (`aru_renderer`) dan `stb_truetype` (`aru_editor`); **0 byte** `stb_image`/`stb_truetype` di `aru_core` & `aru_ui`.
  - `aru.editor` & `apps/editor` mengintegrasikan **3 pass live** (`Sprite2DPass`, `TrianglePass`, `UiComposite`), `cmdSetPassEnabled = 8u` Undo/Redo, panel kiri `Systems` (`[ON]`/`[OFF]`), toggle `Pass Enabled`, pewarnaan/peredupan node `Render Graph`, interaksi `Camera2D` pan/zoom & `Scene -> Reset Camera2D`, slider `Sprites` (`1..1024`), showcase `assets/icon.png` (`hasIconTexture`), serta pembacaan `GPU Draws` live dari `renderGraph.totalDrawCalls()`.
- **Deliverable:** Dokumentasi [docs/api/renderer.md](api/renderer.md), unit test [tests/renderer_tests.cpp](../tests/renderer_tests.cpp) (`aru_renderer_tests`), serta pembaruan [docs/api/editor.md](api/editor.md) dan [docs/building.md](building.md).
- **Verifikasi:**
  - Build Debug & Release hijau (**0 error, 0 warning**).
  - **7/7 CTest suites, 52/52 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 14/14, `math` 5/5, `renderer` 4/4, `ui` 10/10, `editor` 3/3).
  - `aru_renderer_tests`: **1.024 sprite dalam 1 GPU draw call** (pertumbuhan dinamis buffer `256 → 1024`), **0 Vulkan validation errors & warnings**, **0 leaks**.
  - `aru_editor.exe --smoke`: exit **`0`** (**`frames=10, spriteCountTarget=1024, hasIconTexture=true, font=TTF, totalDrawCalls=3`**), **0 Vulkan validation errors & warnings**, **0 leaks**.

---

### Phase 6B — Depth Buffer, Stylized 3D Renderer (`render3d.*`), Infinite 3D Floor Grid, & Axis Gizmo — Selesai
- **Partisi Modul & Shader:**
  - Perluasan RHI `aru.core:graphics.*`: `CompareOp`, `ClearDepthStencil`, `PipelineStageFlag::{EarlyFragmentTests,LateFragmentTests}`, `isDepthFormat()`, `isStencilFormat()`, validasi usage format depth `D32Sfloat`/`D24UnormS8Uint` pada `createImage()` (penolakan `uploadImageData()` untuk format depth; view `D24UnormS8Uint` dengan `Sampled | DepthStencilAttachment` bersifat depth-only), `GraphicsPipelineDesc::{depthTestEnable,depthWriteEnable,depthCompareOp}`, `DepthAttachmentDesc`, overload depth `beginRendering()`/`beginSwapchainRendering()`, transisi depth Sync2 pada `transitionImage()`, dan perbaikan urutan cek error `beginRendering()` (`InvalidHandle` → `InvalidArgument` → `InvalidState`).
  - `aru.renderer:render3d.Camera3D` (`namespace aru::render3d`) — kamera orbit 3D *trivially copyable* (orbit/pan/zoom, basis ortonormal, proyeksi perspektif Vulkan NDC `[0, 1]` Y-flip).
  - `aru.renderer:render3d.Mesh` (`namespace aru::render3d`) — `Vertex3D` (48B `alignas(16)`), `MeshData`, `GpuMesh`, builder prosedural bawaan (`makePyramidMesh`, `makeCubeMesh`, `makePlaneMesh`, `makeUvSphereMesh`), `uploadMesh()`, `destroyMesh()`.
  - `aru.renderer:render3d.Renderer3D` (`namespace aru::render3d`) — *pinned data class* + `handle::Renderer3D`, pencahayaan *stylized* directional + hemisphere + Fresnel rim (`shaders/mesh3d.slang`), *infinite 3D floor grid* analitis `fwidth` (`shaders/grid3d.slang`, `depthWriteEnable = false`, tanpa `discard`), dan *3D transform gizmo* + *corner orientation triad* (`shaders/gizmo3d.slang`, `depthTestEnable = false`).
- **Integrasi Editor & Kebijakan Dependensi:**
  - **0 dependensi pihak ketiga baru** di Phase 6B (seluruh geometri 3D bersifat prosedural bawaan).
  - `aru.editor` & `apps/editor`: `ViewportDimension` (`Mode3D` default, switcher `3D | 2D` di `ViewportHeader`), `cmdSetViewportDimension = 9u`, 5 pass live `RenderGraph` (`Scene3DPass`, `Grid3DPass`, `Gizmo3DPass`, `Sprite2DPass`, `UiComposite`), sinkronisasi `gridEnabled`/`gizmoEnabled` via `setPassEnabled()` + Undo/Redo, kontrol hover 3D (Right-drag Orbit, Middle-drag Pan, Scroll Zoom), dan item scene `Creator` (`Pyramid3D`, `PedestalCube`, `OrbitSphere`, `Camera`, `Light`).
- **Deliverable:** Pembaruan [docs/api/graphics.md](api/graphics.md), [docs/api/renderer.md](api/renderer.md), [docs/api/editor.md](api/editor.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md); pengujian depth pada [tests/core_graphics_tests.cpp](../tests/core_graphics_tests.cpp) dan 3 unit test 3D baru pada [tests/renderer_tests.cpp](../tests/renderer_tests.cpp).
- **Verifikasi:**
  - Build Debug & Release: **0 errors, 0 warnings**.
  - **7/7 CTest suites, 56/56 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 7/7, `ui` 10/10, `editor` 3/3).
  - **6/6 Slang shaders** lulus `spirv-val --target-env vulkan1.3`.
  - `aru_editor.exe --smoke`: exit **`0`** (**`dimension=3D, font=TTF, hasIconTexture=true, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true, valErrors=0, valWarnings=0`**, **0 leaks**).
  - `aru_sandbox.exe --smoke`: exit **`0`** (**0 validation errors/warnings**, **0 leaks**).

---

### Phase 7A — `aru.engine` Core, Migrasi ECS Editor, Ray-Picking & Gizmo 3D — Selesai
- **Partisi Modul & Fitur Baru:**
  - Primary module **`aru.engine`** (target **`aru_engine`**, diekspor ulang oleh facade **`aru`** bersama `aru.core` dan `aru.renderer`; **0 byte** `aru_ui`, `aru_editor_lib`, & `stb_truetype` di dalam `aru`):
    - `aru.engine:App` — `StepStatus`, `FrameContext`, `FixedStepClock` (sanitasi NaN/Inf/negatif, clamping `maxFrameDeltaSeconds`, cap `maxSubStepsPerFrame = 4u`, `alpha()`, `reset()`), `AppCallbacks` (*plain function pointer*, tanpa `virtual`/`std::function`), dan `StepApp`.
    - `aru.engine:Scene` — Sparse-Set `ComponentPool<T>` (*swap-and-pop* $O(1)$ + validasi generasi), 6 komponen (`NameComponent`, `TransformComponent`, `MeshRendererComponent`, `SpriteRendererComponent`, `CameraComponent`, `LightComponent`), `PrimitiveMeshKind`, `Scene` (hierarki anti-siklus kedalaman `64u`, `worldMatrix` kedalaman `32u`, `destroyEntity()` melepas anak, `clear()` menaikkan generasi, `swap()`), dan `seedDefaultShowcaseScene()` (6 entitas).
    - `aru.engine:Serializer` — format teks **`ARUCSN 1`** (`.arucsn`), `serializeSceneToArucsn()`, deserialisasi transaksional `deserializeSceneFromArucsn()`, `saveSceneFile()`, `loadSceneFile()`.
    - `aru.engine:Asset` — `AssetRegistry` berbasis `ResourcePool<AssetRecord, AssetTag>` (`requestLoad()` deduplikasi & `forceReload`, `pollPending()`, `loadSync()`, `unload()`, `clear()`).
  - Perluasan `aru.renderer`: `Ray3D` & `Camera3D::screenPointToRay()`, serta `Gizmo3DDesc::highlightedAxis` (`0=None, 1=X, 2=Y, 3=Z`) dengan highlight kuning `float4(1.0, 0.92, 0.28, 1.0)` di [shaders/gizmo3d.slang](../shaders/gizmo3d.slang).
  - Partisi **`aru.editor:ViewportInteraction`** (`GizmoAxis`, `gizmoAxisDirection()`, `pickEntity3D()`, `pickEntity2D()`, `hitTestGizmoAxis()`, `projectRayOntoAxis()`).
  - Migrasi penuh `aru.editor` & `apps/editor` ke `aru::engine::Scene` + `FixedStepClock`, command ID `cmdAddEntity = 10u`..`cmdSetEntityVisible = 13u` dengan Undo/Redo berbasis UID stabil, menu `File` (`New Scene`, `Save Scene (.arucsn)`, `Open Scene (.arucsn)`), baris `+Cube`/`+Pyr`/`+Sph`/`Del`, *ray-picking* klik kiri 3D/2D, serta *drag* gizmo sumbu X/Y/Z untuk `Sel`/`Mov`/`Rot`/`Scl` dengan satu commit Undo saat tombol dilepas.
- **Deliverable:** Dokumentasi [docs/api/engine.md](api/engine.md), pembaruan [docs/api/renderer.md](api/renderer.md), [docs/api/editor.md](api/editor.md), [docs/architecture.md](architecture.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md); unit test [tests/engine_tests.cpp](../tests/engine_tests.cpp) (`aru_engine_tests`) serta perluasan [tests/renderer_tests.cpp](../tests/renderer_tests.cpp) dan [tests/editor_tests.cpp](../tests/editor_tests.cpp).
- **Verifikasi:**
  - **0 dependensi pihak ketiga baru** di Phase 7A.
  - Build Debug & Release: **0 errors, 0 warnings**.
  - **8/8 CTest suites, 63/63 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 8/8, `engine` 4/4, `ui` 10/10, `editor` 5/5).
  - **6/6 Slang shaders** lulus `spirv-val --target-env vulkan1.3`.
  - `aru_editor.exe --smoke`: exit **`0`** (**`dimension=3D, font=TTF, hasIconTexture=true, entities=6, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true`**, **0 validation errors/warnings**, **0 leaks**).
  - `aru_sandbox.exe --smoke`: exit **`0`** (**0 validation errors/warnings**, **0 leaks**).

---

### Phase 7B — Live *Visual Behavior* Runtime, Node Editor & Alur Opsi C Hybrid — Selesai
- **Partisi Modul & Fitur Baru:**
  - **`aru.engine:Behavior`** (`BehaviorNodeKind`, trigger/kind/key helpers, `BehaviorNode`, `BehaviorEdge`, `BehaviorInputState`, `BehaviorGraph` DAG bebas siklus), `Scene::behaviorGraph()`, `evaluateBehaviorStep()` di `scene.cppm`, dan `seedDefaultShowcaseScene()` terbaru (**6 entitas, 7 behavior nodes, 4 edges**).
  - Perluasan format **`ARUCSN 1`** (`.arucsn`): bagian **`[behavior_node <id>]`** dan **`[behavior_edge]`** (**100% kompatibel mundur** dengan file Phase 7A), plus parsing angka *locale-independent* via **`std::from_chars`** (menggantikan `std::strtof`).
  - Perluasan **`aru.ui:Widgets`**: `GraphNodeDesc::subtitle` dan `GraphNodeResult::clicked`.
  - **Alur Aplikasi Opsi 1 (*Flow-First*) + Opsi C (*Hybrid*)** ([docs/app-flow.md](app-flow.md)):
    - Mode default **`Editing`** dengan viewport **beku** (~0% idle di `Auto` via `waitEvents(250u)`).
    - **`Play Scene` / `Stop Game`** (`TopBar` & menu `Scene`): menyimpan scene ke `%TEMP%\aru_editor_play.arucsn` dan meluncurkan proses standalone **`aru_sandbox.exe --scene "<path.arucsn>"`** lewat [apps/editor/headers/process_launcher.hpp](../apps/editor/headers/process_launcher.hpp) (`RuntimeProcessLauncher`, **0 byte** tooling, *crash-isolated*).
    - **`Preview` / `Pause` / `Stop`**: mengeksekusi `BehaviorGraph` live di Editor Viewport dengan snapshot in-memory `.arucsn` dan restore otomatis saat `Stop`.
    - Perintah *Visual Behavior* live `cmdAddBehaviorNode = 14u`..`cmdUpdateBehaviorNode = 18u` (**17 handler aktif** di `initEditorWorkspace()`), `BehaviorCanvas` interaktif + seksi `Inspector -> Behavior Node`, serta *dirty flag* (`*`).
- **Deliverable:** Blueprint [docs/app-flow.md](app-flow.md), pembaruan [docs/api/engine.md](api/engine.md), [docs/api/ui.md](api/ui.md), [docs/api/editor.md](api/editor.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md); perluasan [tests/engine_tests.cpp](../tests/engine_tests.cpp), [tests/ui_tests.cpp](../tests/ui_tests.cpp), dan [tests/editor_tests.cpp](../tests/editor_tests.cpp).
- **Verifikasi:**
  - **0 dependensi pihak ketiga baru** di Phase 7B.
  - Build Debug & Release: **0 errors, 0 warnings**.
  - **8/8 CTest suites, 67/67 unit tests PASS** (`base` 8/8, `windowing` 8/8, `graphics` 15/15, `math` 5/5, `renderer` 8/8, `engine` 6/6, `ui` 11/11, `editor` 6/6).
  - **6/6 Slang shaders** lulus `spirv-val --target-env vulkan1.3`.
  - **8/8 smoke runs** lulus (termasuk `aru_sandbox.exe --scene --smoke` pada scene Phase 7A & Phase 7B serta `aru_editor.exe --smoke` exit `0` — **`entities=6, behaviorNodes=7, behaviorEdges=4, spriteCountTarget=1024, frames=19, totalDrawCalls=7, wireframeSupported=true`**), **0 validation errors/warnings**, **0 leaks**.

---

### Phase 7C — *Sprite Micro-Editor*, *3D Material Authoring*, *Live Shader Hot-Reload*, & Pemisahan Direktori — Selesai
- **Partisi Modul, Fitur & Tooling Baru:**
  - **`aru.editor:SpriteMicroEditor`** (`spritePaletteColorCount = 12u`, `packRgba8()`, `SpritePixelCanvas` untuk `8×8`/`16×16`/`32×32` dengan `Brush`/`Erase`/`MirrorX`/`Fill`/`Clear`, `gpuDirty`, & `revision`) serta **`aru.ui:Widgets`** (`PixelCanvasResult`, `pixelCanvas()` **100% GPU-agnostic**).
  - **Command & Undo/Redo (`aru.editor` — 19 handler aktif):** **`cmdPaintSpriteStroke = 19u`** (`commitSpriteStroke()`), **`cmdSetEntityMaterial = 20u`** (`setEntityMaterial()`), **`ShaderHotReloadEntry`**, **`recordShaderReloadResult()`**, parameter trailing `customSpriteTextureId = 0u` pada `buildEditorWorkspace()`, serta `EditorBuildResult::{requestReloadShaders, requestExportSpritePng}`.
  - **Safe Pipeline Hot-Reload (`aru.renderer`):** `handle::SpriteBatch::reloadPipeline()`, `Renderer3DReloadDesc`, dan `handle::Renderer3D::reloadPipelines()` (kompilasi penuh terlebih dahulu, pipeline lama tetap utuh saat gagal, dan dipensiunkan via `deferDestroyPipeline()` berbasis `TimelineSemaphore`).
  - **Integrasi `apps/editor` & Pemisahan Ketat `headers/` | `modules/` | `sources/`:** `engine/{headers,modules,sources}/`, `apps/editor/{headers,sources}/`, dan `apps/sandbox/sources/`; tambahan `headers/{png_exporter,shader_compiler}.hpp` dan `sources/stb_image_write_impl.cpp` (`-w`/`/w`, **0 byte** di luar `aru_editor`); tab `Creator -> Sprite Micro-Editor` (`Use 2D` & `Export PNG`), seksi `Inspector -> Material`, tab `Builder -> Shaders` (`Reload Shaders` + `Auto-Watch` `0.5s`), dan menu `Assets -> Reload Shaders`.
- **Deliverable:** Pembaruan [docs/architecture.md](architecture.md), [docs/api/renderer.md](api/renderer.md), [docs/api/ui.md](api/ui.md), [docs/api/editor.md](api/editor.md), [docs/app-flow.md](app-flow.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md); perluasan unit test di [tests/renderer_tests.cpp](../tests/renderer_tests.cpp), [tests/ui_tests.cpp](../tests/ui_tests.cpp), dan [tests/editor_tests.cpp](../tests/editor_tests.cpp).
- **Verifikasi:**
  - **0 repo dependensi pihak ketiga baru** di Phase 7C (`stb_image_write.h` berasal dari `FetchContent(stb)` yang sudah ada).
  - Build Debug & Release: **0 errors, 0 warnings**.
  - **8/8 CTest suites, 71/71 unit tests PASS** (`base` 8, `windowing` 8, `graphics` 15, `math` 5, `renderer` 9, `engine` 7, `ui` 12, `editor` 7).
  - **`6/6` Slang shaders** lulus `spirv-val --target-env vulkan1.3`.
  - **`6/6` smoke runs** exit **`0`** (termasuk `aru_editor.exe --smoke`: `spriteExportOk=true, meshReloads=1, spriteReloads=1, frames=21, totalDrawCalls=7, pendingDestructions=0`), **0 validation errors/warnings**, **0 leaks**.
  - Pemisahan direktori ketat **`headers/` | `modules/` | `sources/`** di seluruh `engine/` dan `apps/`.

---

### UI Visual Polish Pass (Opsi A + Opsi A + Modular Layout Refactor) — Selesai
- **Tipografi, Ikon & Primitif SDF (`aru.ui` + `shaders/ui.slang` + `apps/editor`):**
  - `UiFontStyle` (`Body`, `Heading`, `MonoSmall`) + **`EditorFontSet`** 3 slot atlas bindless (`stb_truetype` terisolasi di `apps/editor`, fallback `font8x16.hpp`).
  - Katalog **31 ikon vektor SDF analitis** (`UiIconId::None=0..Check=31`) dan primitif GPU tetap **96 byte** (`GradientRoundedRect`, `SoftShadow`, `Icon`).
  - Token `ThemeTokens` baru (`bgTopBar`, `bgPanelHeader`, `bgSegmented`, `shadowColor`, `nodeTrigger*`, `nodeTransform*`, `nodeMaterial*`) + `fontMetrics(UiFontStyle)`.
  - Widget baru (`labelStyled`, `icon`, `tooltip`, `badge`, `segmentedControl`, `dropdown`, `beginScrollRegion`/`endScrollRegion`, `beginOverlayPanel`/`endOverlayPanel`, `shouldCloseOverlay`) serta upgrade visual widget eksisting (`beginMenu`, `button`, `toggle`, `collapsingHeader`, `searchBox`, `sliderFloatRow`, `tabBar`, `graphNode`).
- **Windowing & Global Shortcuts (`aru.core:windowing` + `apps/editor`):**
  - `KeyCode::Delete = 64` (`VK_DELETE`) dan `handle::Window::setIconRgba8(...)` (validasi overflow-safe, *box-downsample* maks `64×64`, cleanup GDI & `DestroyIcon`) diterapkan dari `assets/icon.png`.
  - Global keyboard shortcuts di `apps/editor/sources/main.cpp`: `Ctrl+Z`, `Ctrl+Y`/`Ctrl+Shift+Z`, `Ctrl+S`, `F5`, `Q`/`W`/`E`/`R`, `Delete`.
- **Modular Layout Refactor (`aru.editor:Panels`):**
  - Pemecahan implementasi editor menjadi [panels.cppm](../engine/modules/editor/panels.cppm), [panels.cpp](../engine/sources/editor/panels.cpp) (9 fungsi modular), [workspace_commands.cpp](../engine/sources/editor/workspace_commands.cpp), dan [workspace.cpp](../engine/sources/editor/workspace.cpp) (`65` baris).
  - `ControlPlacement` & `EditorLayoutConfig` memindahkan `Refresh Rate` dan `Theme` secara default ke popover **`Settings`** (ikon gear kanan `TopBar`) dengan toggle langsung ke `TopBar`.
- **Deliverable:** Pembaruan [docs/ui-polish-spec.md](ui-polish-spec.md), [docs/api/windowing.md](api/windowing.md), [docs/api/ui.md](api/ui.md), [docs/api/editor.md](api/editor.md), [docs/ui-editor-architecture.md](ui-editor-architecture.md), [docs/app-flow.md](app-flow.md), [docs/roadmap.md](roadmap.md), dan [README.md](../README.md).
- **Verifikasi:**
  - Build Debug & Release: **0 errors, 0 warnings**.
  - **8/8 CTest suites, 76/76 unit tests PASS** (`base` 8, `windowing` 10, `graphics` 15, `math` 5, `renderer` 9, `engine` 7, `ui` 14, `editor` 8).
  - **`6/6` Slang shaders** lulus `spirv-val --target-env vulkan1.3`.
  - **`6/6` smoke runs** exit **`0`**, **0 validation errors/warnings**, **0 leaks**, isolasi tooling **0 byte**.

---

### Phase 7D — Konsolidasi Runtime, ECS 2.0, `aru.engine:Collision` & Interactive Arena — Selesai
- **Deliverable Inti:**
  - **Refaktor C++26 GCC-only & Isolasi Kolaborasi:** migrasi ke `Handle<T>` / single pinned `class T`, penamaan `snake_case` & AAA init, serta pemisahan build `engine/cmake/{ui,editor}.cmake` (jalur UI paralel dilanjutkan di [ui-roadmap.md](ui-roadmap.md)).
  - **Phase 7B Audit & Expansion (Paket A, B, C):** pemetaan penuh 64 `KeyCode`, evaluasi `BehaviorGraph` *zero-allocation*, `FixedStepClock::fixed_elapsed_seconds` & `substepElapsedSeconds()`, kedalaman hierarki transform `64u`, `BehaviorNodeKind` baru (`OnTimer`, `SetPosition`, `SetRotation`, `SetScale`, `SetVisible`, `SetLightIntensity`), *short-circuit* rantai aksi gagal, deduplikasi lintas trigger per tick, helper *dangling target*, serta `aru_sandbox.exe --scene` **3D + 2D terpadu** (`--mode auto|3d|2d`).
  - **ECS 2.0 (`aru.engine:Scene`):** `Scene` *move-only*, `ErasedComponentPool` (*zero-virtualism*, *zero-RTTI*, function pointers `noexcept`), API generik seragam (`pool<T>()`, `tryPool<T>()`, `emplace<T>()`, `has<T>()`, `get<T>()`, `remove<T>()`, `customPoolCount()`), serta multi-component query `forEach<Ts...>()` & `count<Ts...>()` (*smallest-pool driver*).
  - **Collision & Spatial Query (`aru.engine:Collision`):** `ColliderShape` (`Aabb3D`, `Sphere3D`, `Aabb2D`, `Circle2D`), `ColliderComponent`, `computeWorldBounds()` (hierarki `parent → child`, *Arvo's method*), `testBoundsOverlap()` (MTV normal `a → b`), `raycast3D()`, `overlapPoint2D()`, `overlapSphere3D()`, `overlapBox3D()`, `collectOverlaps()`, dan 8 key opsional `ARUCSN 1` (`collider.*`, 100% kompatibel mundur).
  - **Interactive ECS 2.0 + Collision Arena ([apps/sandbox/sources/main.cpp](../apps/sandbox/sources/main.cpp)):** mode default `aru_sandbox.exe` (20 entitas, 6 custom pools, kontrol `WASD`+`Space`, solid wall/pillar MTV, orb emas + score bar 2D, hazard piramid merah, `raycast3D` pick klik kiri, `overlapPoint2D` hover/klik badge reset 2D, orbit/zoom kamera); demo 128-sprite lama dipindah ke `--demo-2d`.
- **Verifikasi:**
  - Build Debug & Release: **0 error, 0 warning**.
  - **6/6** runtime CTest suites PASS (`Debug` & `Release`), **8/8** cross-check `build/gcc-x64-ui-debug` PASS (tanpa menyentuh file `interface`).
  - **5/5** smoke check `aru_sandbox.exe` (Arena default, `--scene` `auto`/`3d`/`2d`, `--demo-2d`) exit `0`, **0 Vulkan validation errors/warnings**, **0 leaks**.
  - Uji manual pengguna pada Arena interaktif: pemakaian RAM **115 MB (Debug) / 112 MB (Release)**.

---

## Roadmap Baru Engine Runtime (`Phase 8 – Phase 12`)

> Seluruh fase berikut berfokus pada wilayah runtime (`aru.core`, `aru.renderer`, `aru.engine`, `apps/sandbox`, shader non-UI) dan **setiap fase wajib menyertakan demo visual/interaktif langsung di `aru_sandbox.exe`**. Jalur UI/Editor (`UI-0`–`UI-6`, termasuk *Project Hub*) berjalan paralel pada branch `interface` sesuai [ui-roadmap.md](ui-roadmap.md).

### Phase 8 — Rendering 3D & 2D Next-Level (*Graphics-First*) — Selesai
- **8A — Directional Shadow Mapping & Point Lights:** Shadow pass offscreen (`D32Sfloat`) + *3×3 PCF soft shadow* dan dukungan **2 lampu titik (`max_point_lights = 2u`)** pada `Renderer3D` (`shaders/shadow3d.slang`, `shaders/mesh3d.slang`), toggle live `B` & `L` di Arena.
- **8B — Textured 3D Materials & glTF 2.0 Loader Minimal:** Material berbasis tekstur bindless (*albedo*/*normal*/*roughness* dengan *cotangent normal mapping*) dan loader native C++26 *zero-dependency* `.glb`/`.gltf` (`aru.renderer:render3d.Gltf`), toggle live `T` & CLI `--gltf <path>` di Arena.
- **8C — 2D Sprite Sheet Animation & Tilemap Batching:** Partisi **`aru.renderer:render2d.SpriteAnim`** (`SpriteAtlasGrid`, `SpriteAnimClip`, `SpriteAnimator` kompatibel ECS 2.0) dan **`aru.renderer:render2d.Tilemap`** (`TilemapLayer`, `computeTilemapVisibleBounds()` tahan pan/zoom/rotasi, `submitTilemapToBatch()` **1 GPU draw call**), tanpa perubahan shader maupun dependensi baru.
- **Demo & Verifikasi:** Arena default menampilkan bayangan real-time, 2 point light, model `.glb`/`.gltf` bertekstur, dan emblem koin 2D teranimasi; `--demo-2d` menampilkan showcase 2-layer `32×24` tilemap + karakter & koin teranimasi (toggle culling `C`) dalam **1 GPU draw call**. Diverifikasi bersih di Debug, Release, dan cross-check `build/gcc-x64-ui-debug` (`0` validation errors/warnings & `0` leaks).

---

### Phase 9 — Gameplay Systems, Kinematics & Audio — Selesai
- **9A — Collision & Broadphase Lanjut (Selesai):** `shapeCastSphere3D`/`shapeCastBox3D`/`shapeCastCircle2D`/`shapeCastBox2D`, `moveAndSlide3D`/`moveAndSlide2D` (pre-depenetration + slide + crease check), `ContactTracker` (`Enter`/`Stay`/`Exit` aman generasi `EntityId`), dan `SpatialGrid` uniform spatial hash broadphase (*stress-test* `G` di Arena).
- **9B — Typed Event Bus & Prefab Instancing (Selesai):** Partisi **`aru.engine:EventBus`** (*zero-virtualism*, *re-entrant safe* queued + immediate callback) dan **`aru.engine:Prefab`** (berbasis **`ARUCSN 1`** dengan *remapping* hierarki, collider & `BehaviorGraph`, plus `captureSubtreeAsPrefab()`); tombol **`P`** spawn prefab monumen & counter event live di Arena.
- **9C — Audio Runtime (`aru.core:audio.*`, Selesai):** Backend **`miniaudio 0.11.26`** terisolasi (`miniaudio_impl.cpp` `-w`, **0 kebocoran header** di `.cppm`), mendukung *Null backend* untuk test/`--smoke`, dekoding **MP3/WAV/FLAC**, *polyphonic voice pool* + *stealing*, BGM streaming (`assets/T-KT.mp3`, toggle **`N`** pause/resume & **`M`** mute), dan SFX prosedural spasial 3D terhubung ke `EventBus` Arena.
- **Verifikasi:** Build Debug, Release & cross-check `build/gcc-x64-ui-debug` bersih (`0` error, `0` warning), seluruh CTest termasuk **`aru_core_audio_tests`** lulus, dan seluruh smoke check exit `0` (`0` validation errors/warnings, `0` leaks).

---

### Phase 10 — Particles, Animation & Post-Processing — Selesai
- **10A — Particle System 2D/3D (Selesai):** `BlendMode::Additive`, shader [shaders/particle.slang](../shaders/particle.slang) (`SoftCircle`/`Spark`/`Quad` + bindless), serta **`aru.renderer:particles.ParticleSystem`** (`ParticleSystem` *swap-and-pop* deterministik + `ParticleRenderer` *instanced billboard* BDA). Efek debu langkah, percikan *dash*, ledakan orb/hazard/prefab live di Arena + percikan koin di `--demo-2d`.
- **10B — Keyframe / Skeletal Animation & Camera Polish (Selesai):** Partisi **`aru.renderer:render3d.Animation`** (`SkeletonData`, `AnimationClip`, `AnimationPlayer`, `evaluateSkeletonPose()`, `applySkinningToMesh()` *4-bone LBS* tanpa mengubah `Vertex3D` 48B), ekstensi loader glTF 2.0 (`skins`, `JOINTS_0`/`WEIGHTS_0`, `animations`), API vertex dinamis (`uploadDynamicMesh()`/`updateDynamicMeshVertices()`), dan partisi **`aru.engine:CameraRig`** (`CameraShakeState`, `CameraFollowRig3D`, `CameraFollowRig2D`). Live di Arena (kristal spire 2-tulang beranimasi, toggle kamera **`V`**, *screen shake* dari `EventBus`) & `--demo-2d` (*smooth follow* + *coin shake*).
- **10C — RenderGraph Post-Processing (Selesai):** `Format::R16G16B16A16Sfloat`, `RenderPassKind::PostProcess`, shader [shaders/postfx.slang](../shaders/postfx.slang) (*Bloom soft-knee extract*, *5-tap bilinear 9-tap separable blur*, *Narkowicz ACES Filmic Tonemapping*, *FXAA*), dan partisi **`aru.renderer:postfx.PostProcessor`**. Live di Arena (toggle **`O`** PostFX, **`K`** Bloom, **`F`** FXAA; HUD 2D dirender tajam di atas hasil post-processing).
- **Demo & Verifikasi:** Showcase *stylized* lengkap di `aru_sandbox.exe` dengan bayangan + partikel + animasi + bloom/ACES/FXAA, **9/9** shader lulus `spirv-val`, Debug/Release/UI-Debug bersih (`0` validation errors/warnings, `0` leaks).

---

### Phase 11 — Profiling, Asset Packaging & Showcase Game — Selesai
- **11A — GPU Timestamp Queries, Pass Profiler & PipelineCache (Selesai):** Partisi **`aru.core:graphics.Query`** (`TimestampQueryPoolDesc`, `QueryPoolHandle`, `resetQueryPool()`, `writeTimestamp()`), **`PipelineCache` Vulkan** pada `Device` (`hasPipelineCache()`, `load/savePipelineCacheData()`, `load/savePipelineCacheFile()` terhubung otomatis ke `createGraphicsPipelines()`), perluasan `RenderGraph` (`cpu_time_ms`, `gpu_time_ms`), serta partisi **`aru.renderer:graph.FrameProfiler`**. Live di Arena (metrik `CPU/GPU ms` pada title bar, tombol **`F3`** untuk breakdown per pass, penyimpanan cache ke `%TEMP%`).
- **11B — Asset Bundle (`.arupak`) & Cache Biner (Selesai):** Partisi **`aru.engine:Pak`** (`ARUPAK1\0`, FNV-1a 64-bit, **CRC-32 IEEE**, `PakBuilder`, `PakArchive` *seek-on-read*), integrasi mount **LIFO** di `AssetRegistry`, serta CLI `--pack <out.arupak>` & `--pak <in.arupak>` di `aru_sandbox.exe`.
- **11C — Showcase Mini-Game 2D/3D & Long-Run Stress Test (Selesai):** Arena 3D ditingkatkan menjadi mini-game *Crystal Sentinel: Wave Survival* (`5` gelombang, `3` HP, combo `x1–x4`, *best score*, kembang api *Victory*, pip HUD HP/Wave 1 draw call) + `--demo-2d` (*speedrun timer*, *best time*, selebrasi partikel) + CLI **`--stress-test [frames]`** (verifikasi *zero steady-state VMA memory drift*, 2× swapchain recreate, prefab/particle/collider churn, `0` leaks, `0` validation errors).
- **Demo & Verifikasi:** Rilis standalone ramping dengan metrik waktu GPU per-pass aktif dan 0 memory/resource leak pada sesi bermain panjang.

---

## Roadmap Tahap II (`Phase 12 – Phase 16`)

### Phase 12 — Data-Driven Scene & Runtime Unification — Selesai
- **12A — Komponen ECS & Ekstensi `ARUCSN 1` (Selesai):** Partisi **`aru.engine:Components`** (`SceneEnvironment` pada `Scene::environment()`, plus 8 komponen data-driven: `PointLightComponent`, `MeshMaterialComponent`, `ModelComponent`, `SpriteAnimComponent`, `TilemapComponent`, `ParticleEmitterComponent`, `AudioSourceComponent`, `CameraRigComponent`), ekstensi transaksional `ARUCSN 1` (100% kompatibel mundur; `env.*` hanya ditulis bila non-default), dukungan copy & remap UID `CameraRigComponent` di `Prefab`, serta unit test #19 (`aru_engine_tests`).
- **12B — `SceneRuntime` Generik (Selesai):** Runner scene terpadu **`aru.engine:Runtime`** (`RuntimeRenderMode`, `SceneRuntimeDesc`, `SceneRuntimeStats`, *pinned* `SceneRuntime` / `SceneRuntimeHandle`, `createSceneRuntime()`) yang membangun resource GPU, renderer 3D/2D, animasi skeletal/sprite, tilemap, partikel, PostFX, rig kamera, dan audio langsung dari komponen ECS `.arucsn`, termasuk showcase data-driven `scene_showcase_12b.arucsn`, refactor `runSceneRuntimeMode()` di `aru_sandbox.exe`, serta unit test #20 (`aru_engine_tests`).
- **12C — Ekspansi `BehaviorGraph` (Selesai):** 5 node aksi baru (`PlayAudio`, `EmitParticles`, `SetAnimation`, `CameraShake`, `SpawnPrefab`), `BehaviorNode::string_param` (`text` opsional di `ARUCSN 1`), *zero-virtualism* `BehaviorRuntimeHooks` terintegrasi di `SceneRuntime::fixedStep()` (invarian aman `include_behavior = false` untuk `SpawnPrefab`), aksi live di `scene_showcase_12b.arucsn` (`OnPlay`, `E`, `P`, `G`, `Q`), serta unit test #21 (`aru_engine_tests`).

### Phase 13 — In-Game Runtime UI / HUD & Text Rendering — Terencana
- **13A:** Font & text rendering ringan di runtime (atlas 2D minimal draw call, **0 byte** kode Editor).
- **13B:** `aru.engine:Hud` (anchor responsif, `Text`, `Panel`, `ProgressBar`, `Image`, `Button` mouse/keyboard).
- **13C:** Terapkan di *Crystal Sentinel* & `--demo-2d` (title screen, HUD nyata, pause menu, victory/game over).

### Phase 14 — Project Manifest (`.aruproj`) & Modular Game Export — Terencana
- **14A:** Pemisahan fitur CMake (`ARU_ENABLE_2D`, `ARU_ENABLE_3D`, `ARU_ENABLE_AUDIO`, `ARU_ENABLE_PARTICLES`, `ARU_ENABLE_POSTFX`) tanpa mematahkan facade `aru` & `aru_editor`.
- **14B:** Format `.aruproj` + CLI export (`.arupak`, salin hanya `.spv` yang dipakai, build biner standalone ramping).
- **14C:** Benchmark ukuran biner, shader, & RAM untuk profil **2D-only vs 3D-only vs Full**.

### Phase 15 — Gameplay Physics, Input Action & Save System — Terencana
- **15A:** Input Action Mapping (`"Jump"`, `"Move"`, `"Dash"`) + dukungan Gamepad (Win32 XInput).
- **15B:** RigidBody 2D/3D ringan (gravitasi, impuls, gesekan, pantulan, *one-way platform*) di atas `Collision` + `SpatialGrid`.
- **15C:** Save/Load game state (CRC-32) & Grid A* Pathfinding 2D.

### Phase 16 — Multi-Target Portability — Disampingkan Sementara
- **Cakupan:** Backend **Linux** (`engine/sources/core/windowing/linux/` — Wayland/X11) dan **profil Web/WASM + WebGPU** terpisah lewat CMake *compile/link-time* + target shader Slang `WGSL`.
- **Verifikasi:** Build & smoke lintas target ketika fase ini resmi dijadwalkan oleh pemilik proyek.
