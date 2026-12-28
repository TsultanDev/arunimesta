# Referensi API Editor — `aru.editor` & `apps/editor` (`aru_editor.exe`)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.editor`** beserta ringkasan executable shell **`apps/editor` (`aru_editor.exe`)**. Seluruh deklarasi, nilai default, struct, enum, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 5C–6A**.

> **Isolasi Tooling & Konvensi Utama:**
> - Primary module adalah **`aru.editor`** dengan namespace **`aru::editor`**, target pustaka CMake **`aru_editor_lib`**, dan executable **`aru_editor`** (`aru_editor.exe`).
> - **0 byte di build game:** Baik `aru_ui` maupun `aru_editor_lib` **tidak** di-re-export oleh facade publik `aru` ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) dan **tidak** ditautkan oleh `aru_sandbox` ([apps/sandbox/CMakeLists.txt](../../apps/sandbox/CMakeLists.txt)).
> - **Bebas backend langsung:** Seluruh file di `engine/modules/editor/` dan `engine/sources/editor/` hanya bergantung pada `aru_core`, `aru_renderer`, dan `aru_ui` (untuk *live* `RenderGraph` dan `Camera2D`), **tanpa** memanggil API device/command buffer maupun simbol backend OS/GPU (`uint64_t viewportTextureId` tetap diteruskan sebagai ID opaque ke `aru::ui::viewportSlot()`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, vtable, RTTI, maupun `std::function`. Seluruh perubahan state editor dikirim melalui `aru::ui::CommandHistory` berbasis *plain function pointer*.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.editor:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.editor` | [engine/modules/editor/lib.cppm](../../engine/modules/editor/lib.cppm) | — (*facade*) | Me-re-export `:Types` dan `:Workspace` |
| `aru.editor:Types` | [types.cppm](../../engine/modules/editor/types.cppm) | — (*interface-only*) | `EditorLayerMode`, `editorLayerModeName()`, `TargetBuildProfile`, `targetBuildProfileName()`, `EditorFrameStats`, `EditorGraphNode`, `cmdSetLayerMode`..`cmdSetPassEnabled`, `EditorWorkspaceState` |
| `aru.editor:Workspace` | [workspace.cppm](../../engine/modules/editor/workspace.cppm) | [workspace.cpp](../../engine/sources/editor/workspace.cpp) | `EditorBuildResult`, `initEditorWorkspace()`, `setLayerMode()`..`setPassEnabled()`, `buildEditorWorkspace()` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Renderer["aru.renderer"]
    Ui["aru.ui"]
    Types[":Types"]
    Workspace[":Workspace"]

    Core --> Types
    Renderer --> Types
    Ui --> Types
    Core --> Workspace
    Renderer --> Workspace
    Ui --> Workspace
    Types --> Workspace
```

### Cara Mengimpor

Tautkan target CMake **`aru_editor_lib`** (`aru_core`, `aru_renderer`, dan `aru_ui` diteruskan `PUBLIC` oleh `aru_editor_lib`), lalu impor:

```cpp
import aru.editor;
import aru.renderer;
import aru.ui;
import aru.core;
```

---

## 2. `aru.editor:Types`

Sumber: [engine/modules/editor/types.cppm](../../engine/modules/editor/types.cppm) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.renderer`, `aru.ui`

### Enum Mode Lapisan & Profil Target

```cpp
enum class EditorLayerMode : uint32_t {
    Creator = 0,
    Builder = 1,
    Systems = 2
};

[[nodiscard]] constexpr std::string_view editorLayerModeName(EditorLayerMode mode) noexcept;

enum class TargetBuildProfile : uint32_t {
    Portable        = 0,
    DedicatedVulkan = 1
};

[[nodiscard]] constexpr std::string_view targetBuildProfileName(TargetBuildProfile profile) noexcept;
```

- `editorLayerModeName()` mengembalikan `"Creator"`, `"Builder"`, `"Systems"`, atau `"Unknown"`.
- `targetBuildProfileName()` mengembalikan `"Portable"`, `"Vulkan"`, atau `"Unknown"`.

### `EditorFrameStats` & `EditorGraphNode`

```cpp
struct EditorFrameStats {
    float                     fps{0.0f};
    uint32_t                  drawCommands{0u};
    uint32_t                  gpuDrawCalls{2u};
    uint32_t                  layoutNodes{0u};
    uint64_t                  vramAllocatedBytes{0u};
    uint64_t                  allocationCount{0u};
    uint64_t                  validationErrors{0u};
    uint64_t                  validationWarnings{0u};
    aru::ui::FrameRefreshHint lastHint{aru::ui::FrameRefreshHint::Idle};
};

struct EditorGraphNode {
    std::string     id{};
    std::string     title{};
    aru::math::Vec2 position{};
};
```

### ID Perintah (`aru::ui::CommandTypeId`)

```cpp
inline constexpr aru::ui::CommandTypeId cmdSetLayerMode     = 1u;
inline constexpr aru::ui::CommandTypeId cmdSetTargetProfile = 2u;
inline constexpr aru::ui::CommandTypeId cmdSetPlaying       = 3u;
inline constexpr aru::ui::CommandTypeId cmdSetTriangleSpeed = 4u;
inline constexpr aru::ui::CommandTypeId cmdSetTriangleScale = 5u;
inline constexpr aru::ui::CommandTypeId cmdSetDarkTheme     = 6u;
inline constexpr aru::ui::CommandTypeId cmdSetWireframe     = 7u;
inline constexpr aru::ui::CommandTypeId cmdSetPassEnabled   = 8u;
```

### `EditorWorkspaceState`

```cpp
struct EditorWorkspaceState {
    EditorLayerMode              layerMode{EditorLayerMode::Creator};
    TargetBuildProfile           targetProfile{TargetBuildProfile::Portable};
    bool                         darkTheme{true};
    bool                         playing{true};
    bool                         wireframePipeline{false};
    bool                         gridEnabled{true};
    bool                         hasIconTexture{false};
    bool                         secPlaybackOpen{true};
    bool                         secTransformOpen{true};
    bool                         secGraphicsOpen{true};
    float                        triangleSpeed{1.0f};
    float                        triangleScale{1.0f};
    float                        leftSplitRatio{0.22f};
    float                        rightSplitRatio{0.76f};
    float                        bottomSplitRatio{0.68f};
    uint32_t                     selectedItemIndex{0u};
    uint32_t                     selectedPassIndex{0u};
    uint32_t                     spriteCountTarget{64u};
    uint32_t                     bottomTabIndex{0u};
    uint32_t                     inspectorTabIndex{0u};
    uint32_t                     activeTransformTool{0u};
    std::array<bool, 4>          itemVisible{true, true, true, true};
    std::string                  sceneSearchFilter{};
    aru::renderer::RenderGraph   renderGraph{};
    aru::render2d::Camera2D      camera2D{};
    aru::renderer::RenderPassId  sprite2dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId  trianglePassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId  uiPassId{aru::renderer::invalidRenderPassId};
    std::vector<EditorGraphNode> behaviorNodes{};
    std::vector<EditorGraphNode> renderGraphNodes{};
    aru::ui::CommandHistory      commandHistory{128u};
    std::vector<std::string>     consoleLogs{};
};
```

- `darkTheme` bernilai default **`true`** (memuat **Arunimesta Dark Theme** `darkDefaultTheme()` selaras dengan [assets/UI.jpeg](../../assets/UI.jpeg) & [assets/icon.png](../../assets/icon.png)); pengguna tetap dapat beralih ke `wireframeNeutralTheme()` lewat tombol `Theme`, menu `Edit -> Toggle Theme`, atau `setDarkTheme(state, false)`.
- `renderGraph`, `sprite2dPassId`, `trianglePassId`, dan `uiPassId` menyimpan *live pass registry* `aru::renderer::RenderGraph` untuk 3 pass aktif editor (`Sprite2DPass`, `TrianglePass`, `UiComposite`), sementara `camera2D`, `spriteCountTarget` (default `64u`, slider `1..1024`), dan `hasIconTexture` mengendalikan scene sprite 2D dan kamera viewport.
- `gridEnabled`, `secPlaybackOpen`/`secTransformOpen`/`secGraphicsOpen`, `selectedPassIndex`, `inspectorTabIndex`, `activeTransformTool`, `itemVisible`, dan `sceneSearchFilter` menyimpan state tampilan UI (header lipat, tab inspector, tool transform, toggle visibilitas baris/pass, dan filter pencarian).
- `consoleLogs` dibatasi hingga `64` entri terbaru oleh implementasi internal di [workspace.cpp](../../engine/sources/editor/workspace.cpp).
- `commandHistory` memakai kedalaman default `128u`.

---

## 3. `aru.editor:Workspace`

Sumber: [engine/modules/editor/workspace.cppm](../../engine/modules/editor/workspace.cppm) · Implementasi: [engine/sources/editor/workspace.cpp](../../engine/sources/editor/workspace.cpp) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.renderer`, `aru.ui`, `:Types`

### `EditorBuildResult`

```cpp
struct EditorBuildResult {
    aru::ui::ViewportSlotResult viewport{};
    bool                        themeChanged{false};
    bool                        requestExit{false};
};
```

- `viewport` mengembalikan area dan status interaksi dari slot `MainViewport` (`bounds`, `hovered`, `focused`, `localMousePos`) agar aplikasi host dapat menyesuaikan ukuran target render offscreen.
- `themeChanged` bernilai `true` bila `buildEditorWorkspace()` menyinkronkan perubahan tema `ui.setTheme(...)` mengikuti `state.darkTheme` (`darkDefaultTheme()` vs `wireframeNeutralTheme()`).
- `requestExit` bernilai `true` saat pengguna memilih item menu **`File -> Exit`** sehingga aplikasi host dapat menutup window secara bersih (`window.requestClose()`).

### Fungsi Inisialisasi, Dispatcher & Workspace Builder

```cpp
[[nodiscard]] aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state);

[[nodiscard]] aru::base::Result<void> setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode);
[[nodiscard]] aru::base::Result<void> setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile);
[[nodiscard]] aru::base::Result<void> setPlaying(EditorWorkspaceState& state, bool playing);
[[nodiscard]] aru::base::Result<void> setTriangleSpeed(EditorWorkspaceState& state, float speed);
[[nodiscard]] aru::base::Result<void> setTriangleScale(EditorWorkspaceState& state, float scale);
[[nodiscard]] aru::base::Result<void> setDarkTheme(EditorWorkspaceState& state, bool dark);
[[nodiscard]] aru::base::Result<void> setWireframe(EditorWorkspaceState& state, bool wireframe);
[[nodiscard]] aru::base::Result<void> setPassEnabled(EditorWorkspaceState& state, aru::renderer::RenderPassId passId, bool enabled);

EditorBuildResult buildEditorWorkspace(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    uint64_t                    viewportTextureId,
    const EditorFrameStats&     stats
);
```

### Kontrak Lifetime `initEditorWorkspace()` (PENTING)

> **Alamat Stabil Wajib:** `initEditorWorkspace(EditorWorkspaceState& state)` mendaftarkan kedelapan handler perintah (`cmdSetLayerMode` .. `cmdSetPassEnabled`) ke `state.commandHistory` dengan menyimpan **`&state` sebagai `aru::ui::CommandHandler::userState`**. Oleh karena itu, **`state` wajib tetap berada di alamat memori yang stabil** setelah `initEditorWorkspace(state)` dipanggil (jangan di-`std::move` atau disalin ke lokasi baru yang menghancurkan instance lama).

### Perilaku Dispatcher & `buildEditorWorkspace()`

- **Dispatcher (`setLayerMode` .. `setPassEnabled`):** Bila nilai baru sama dengan nilai saat ini di `state` (atau di `state.renderGraph` untuk `setPassEnabled`), fungsi langsung mengembalikan `{}` tanpa mendorong entri *no-op* ke `commandHistory`. Bila `passId` tidak ditemukan pada `setPassEnabled()`, fungsi mengembalikan `ErrorCode::InvalidHandle`. Perubahan valid membungkus transisi via `aru::ui::packCommandPayload()` lalu mengeksekusi perintah lewat `state.commandHistory.execute(...)` sehingga seluruh aksi (termasuk *toggle* pass *RenderGraph*) mendukung **Undo/Redo** deterministik dan mencatat log ke `state.consoleLogs`.
- **Inisialisasi *Live* `RenderGraph` & Node Graph:** `initEditorWorkspace()` mendaftarkan **3 pass live** ke `state.renderGraph`: **`Sprite2DPass`** (`RenderPassKind::Scene2D`), **`TrianglePass`** (`RenderPassKind::Custom`), dan **`UiComposite`** (`RenderPassKind::UiOverlay`); mengisi 3 node awal `behaviorNodes` (`"When: Play"`, `"Rotate Triangle"`, `"Tint RGB"`) dan 3 node `renderGraphNodes` (`"Sprite2DPass"`, `"TrianglePass"`, `"UiComposite"`); serta 2 log awal (mencantumkan `triangle.slang`, `sprite2d.slang`, `ui.slang`).
- **Tata Letak 2-Baris *Menu Bar + Grouped Toolbar* & 5 Zona (`assets/UI.jpeg`):**
  1. **Menu Bar (Row 1, `MainMenuBar`, `28px`):** `File` (`New Scene`, `Reset Layout`, `Exit` `Ctrl+Q` → `requestExit = true`), `Edit` (`Undo` `Ctrl+Z`, `Redo` `Ctrl+Y`, `Toggle Theme`), `Scene` (`Play / Pause` `Space`, `Toggle Grid`, **`Reset Camera2D`**), `Assets` (`Reload Shaders (Stub)`), `Project` (`Profile: Portable`, `Profile: Dedicated Vulkan`), `Window` (`Creator Mode`, `Builder Mode`, `Systems Mode`), dan `Help` (`About Arunimesta`).
  2. **Grouped Toolbar (Row 2, `TopBar`, `36px`):** dipisahkan `separatorVertical` & `spacer` menjadi grup `Creator | Builder | Systems`, `Portable | Vulkan`, `Sel | Mov | Rot | Scl`, `Play | Pause | Undo | Redo`, `Theme`, serta kebijakan refresh `Auto | 60Hz | Uncapped`.
  3. **Middle Area:**
     - **Panel Kiri:** pada mode `Creator`/`Builder` menampilkan `Objects / Scene` atau `Hierarchy` dengan filter `SceneSearch` dan toggle `[o]`/`[-]`. Pada mode **`Systems`** menampilkan **`Passes & Resources`** berisi daftar pass live dari `state.renderGraph` dengan format **`<PassName> [ON]` / `<PassName> [OFF]`**, filter `"Search passes..."`, dan tombol `[o]`/`[-]` yang memanggil `setPassEnabled()` (*Undo/Redo*).
     - **Viewport Column:** **`ViewportHeader`** (`26px`) menampilkan `"2D/Triangle | Zoom: <x>x | Grid [On/Off] | Sprites: <n>"` + **`MainViewport`** `viewportSlot`.
     - **Panel Kanan (`Properties`):** tab **`Inspector | Overrides`**, `collapsingHeader` `State & Playback`, `Transform & Parameters` (`Speed` `[0.0, 3.0]`, `Scale` `[0.25, 2.0]`, **`Sprites`** `[1, 1024]`, dan label `Camera2D Zoom: <x>x`), serta `Graphics Pass` di mode `Systems` berisi `Pass`, `Kind`, `Draws`/`Prims`, toggle **`Pass Enabled`** (*Undo/Redo*), toggle `Wireframe`, dan badge `[Vulkan-only] Line fill` / `[Vulkan Active]`.
  4. **Bottom Dock:** dipisah `BottomSplitter`; tab kontekstual (`Creator`: `Visual Behavior`, `Assets`, `Sprite Micro-Editor`; `Builder`: `Console / Logs`, `Shaders`, `Assets`; `Systems`: **`Render Graph`**, `Memory Budget`). Graph canvas (`BehaviorCanvas` / `RenderGraphCanvas`) merender latar **`DotGrid`** dengan node berwarna (`GraphNodeDesc`). Di `RenderGraphCanvas`, node pass **aktif** memakai `accentSecondary` / `accentPrimary` / `accentWarm`, sedangkan node pass **nonaktif** otomatis diredupkan ke `theme.borderStrong`.
  5. **Status Bar (`24px`):** menampilkan `Mode`, `Profile`, `Hint`, `FPS`, **`GPU Draws: <n>`** (nilai live dari **`stats.gpuDrawCalls`** / `renderGraph.totalDrawCalls()`), **`UI Prims`** (`stats.drawCommands`), dan `ValErr`.

---

## 4. Contoh Penggunaan *Headless* C++23

```cpp
#include <cstdint>
#include <utility>

import aru.editor;
import aru.ui;
import aru.core;

int main() {
    aru::editor::EditorWorkspaceState state{};
    if (!aru::editor::initEditorWorkspace(state).has_value()) {
        return 1;
    }

    auto uiOwnerResult = aru::ui::createUiContext(aru::ui::darkDefaultTheme());
    if (!uiOwnerResult.has_value()) {
        return 1;
    }

    aru::ui::UiContextOwner    uiOwner = std::move(uiOwnerResult.value());
    aru::ui::handle::UiContext ui{*uiOwner};

    // Perubahan state lewat dispatcher otomatis tercatat di CommandHistory (Undo/Redo).
    if (!aru::editor::setLayerMode(state, aru::editor::EditorLayerMode::Systems).has_value()) {
        return 1;
    }
    if (!aru::editor::setDarkTheme(state, false).has_value()) {
        return 1;
    }

    const aru::math::Rect viewport{0.0f, 0.0f, 1280.0f, 720.0f};
    const aru::editor::EditorFrameStats stats{
        .fps          = 60.0f,
        .gpuDrawCalls = 2u,
        .lastHint     = ui.refreshHint()
    };

    ui.beginFrame(viewport, 1.0f / 60.0f);
    const aru::editor::EditorBuildResult built = aru::editor::buildEditorWorkspace(ui, state, 1u, stats);
    ui.endFrame();

    const bool undone = state.commandHistory.undo().value_or(false);
    return (built.themeChanged && !built.requestExit && undone && state.darkTheme) ? 0 : 1;
}
```

---

## 5. Ringkasan Executable `apps/editor` (`aru_editor.exe`)

Sumber: [apps/editor/main.cpp](../../apps/editor/main.cpp), [apps/editor/font_ttf.hpp](../../apps/editor/font_ttf.hpp), [apps/editor/stb_truetype_impl.cpp](../../apps/editor/stb_truetype_impl.cpp), [apps/editor/font8x16.hpp](../../apps/editor/font8x16.hpp), [apps/editor/CMakeLists.txt](../../apps/editor/CMakeLists.txt) · Target CMake: **`aru_editor`** (bergantung pada `aru_shaders`, definisi `ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"` & `ARU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"`, link `PRIVATE aru_editor_lib aru_ui aru_core`).

- **Font Atlas Proporsional `stb_truetype` `.ttf` (`font_ttf.hpp` + `stb_truetype_impl.cpp`) & Fallback `font8x16.hpp`:**
  - Dependensi header-only **`stb`** diunduh sekali di root [CMakeLists.txt](../../CMakeLists.txt) via `FetchContent` dan dipakai oleh `aru_renderer` (`stb_image`) serta `aru_editor` (`stb_truetype`). **0 byte `stb_truetype`** di luar `aru_editor` — tidak ditautkan maupun di-include oleh `aru`, `aru_core`, `aru_renderer`, `aru_ui`, `aru_editor_lib`, atau `aru_sandbox.exe`.
  - `stb_truetype_impl.cpp` dikompilasi terpisah dengan warning suppression lokal (`-w` / `/w`) dan menghasilkan atlas RGBA8 **`512×512`** dengan **2×2 oversampling** untuk 96 glif ASCII cetak (`0x20..0x7F`), memeriksa kandidat `"assets/fonts/Inter-Regular.ttf"`, `"C:/Windows/Fonts/segoeui.ttf"`, dan `"C:/Windows/Fonts/arial.ttf"`.
  - Bila tidak ada file `.ttf` yang dapat dimuat, `loadEditorFontAtlas()` otomatis jatuh kembali ke bitmap monokrom bawaan `font8x16.hpp` (`128×96`). Sampler font memilih `FilterMode::Linear` untuk TTF dan `FilterMode::Nearest` untuk bitmap fallback.
- **Pipeline 2-Pass Berbasis `RenderGraph` + `SpriteBatch`:**
  1. **Pass 1 (*Offscreen Viewport*):** Mengeksekusi pass `RenderGraph` yang aktif ke `ImageHandle` offscreen `R8G8B8A8Unorm` (ukurannya mengikuti `built.viewport.bounds`):
     - **`TrianglePass`:** merender *First Triangle* (`triangle.spv`, mendukung `PolygonMode::Fill` dan `PolygonMode::Line` kondisional untuk `Wireframe`) bila `trianglePass->enabled == true`.
     - **`Sprite2DPass`:** memuat **`assets/icon.png`** lewat `aru::render2d::loadTexture2D()` (`ARU_ASSETS_DIR "/icon.png"`, fallback `"assets/icon.png"` → `makeCheckerboardImage(64, 64)`, tercatat pada `workspace.hasIconTexture`), lalu merender `workspace.spriteCountTarget` sprite (`1..1024`, kombinasi *icon.png* + quad berwarna berputar) dalam **1 GPU draw call** melalui `aru::render2d::SpriteBatch` (`sprite2d.spv`).
  2. **Pass 2 (`UiComposite` — *UI SDF Bindless*):** Mengubah `UiDrawCommand` (termasuk `DotGrid` dengan `kind = 6u` serta glif proporsional `PackedGlyph` / fallback bitmap) menjadi array `GpuUiPrimitive` (`96 byte`, dialamatkan via *Buffer Device Address*) lalu merender seluruh panel, *rounded rect*, *border*, kurva *Bezier*, *dot grid*, glif teks, popup menu overlay, dan slot viewport dengan shader `ui.spv` (`useBindlessTextures = true`, `BlendMode::AlphaBlend`) ke swapchain (2 *frames-in-flight* + `TimelineSemaphore`).
  - Statistik `GPU Draws` di status bar dibaca langsung secara live dari **`workspace.renderGraph.totalDrawCalls()`**.
- **Interaksi `Camera2D` di Viewport:** Saat `built.viewport.hovered == true`, *scroll wheel* memanggil `workspace.camera2D.zoomAt((scrollY > 0) ? 1.12f : 0.89f, built.viewport.localMousePos)`, sedangkan drag tombol mouse **kanan** atau **tengah** memanggil `workspace.camera2D.panByScreenDelta({dx, dy})`. Menu **`Scene -> Reset Camera2D`** mengembalikan posisi `(0, 0)`, zoom `1.0f`, dan rotasi `0.0f`.
- **3 Mode & Tema Default Gelap:** Mendukung peralihan langsung `Creator`, `Builder`, dan `Systems`, sinkronisasi `applyFontMetrics()` setiap kali `built.themeChanged` bernilai `true`, serta penutupan window bersih saat `built.requestExit` aktif (`File -> Exit`).
- **Kebijakan Refresh Loop Interaktif (`1280×720`):**
  - **`Auto`:** Memanggil `context.waitEvents(250u)` (*idle sleep*) saat `!workspace.playing && ui.refreshHint() == FrameRefreshHint::Idle`; selain itu memakai `pollEvents()`.
  - **`PowerSaver` (`60Hz`):** Menjaga interval frame sekitar `16667 µs` (~60 Hz) dengan `std::this_thread::sleep_until(...)`.
  - **`Uncapped`:** Merender kontinu tanpa tidur antar-frame.
- **Mode Verifikasi `--smoke`:** Membuka window tersembunyi `640×360`, mengatur `spriteCountTarget = 1024u`, merender **10 frame** (2 `Creator` → 2 `Builder` → 2 `Systems` dengan uji `setDarkTheme(false)` Undo/Redo, `DedicatedVulkan`, & `setWireframe(true)` → 1 frame dengan `Sprite2DPass` dinonaktifkan lewat `setPassEnabled()` → 1 frame setelah `commandHistory.undo()` mengaktifkan kembali `Sprite2DPass` → `swapchain.recreate()` eksplisit + 2 frame), memanggil `device.waitIdle()`, menghancurkan seluruh resource GPU (termasuk `SpriteBatch` & `iconTexture`), mencetak ringkasan `font=TTF, hasIconTexture=true, spriteCountTarget=1024, frames=10, totalDrawCalls=3`, lalu memverifikasi `imageCount()`, `samplerCount()`, `pipelineCount()`, `shaderCount()`, `bufferCount()`, `bindlessTextureCount()`, `memoryStats().allocationCount`, `validationErrorCount()`, dan `validationWarningCount()` seluruhnya bernilai **`0`**.

---

## 6. Status Verifikasi

- **Unit test *headless* ([tests/editor_tests.cpp](../../tests/editor_tests.cpp), `aru_editor_tests`):** **3/3 PASS** tanpa window maupun GPU:
  1. `editor.initEditorWorkspace and CommandHistory Undo/Redo` (mencakup 3 pass *live* `RenderGraph` & `setPassEnabled()` Undo/Redo)
  2. `editor.buildEditorWorkspace 3 modes and DrawCommands` (mencakup status `Sprite2DPass [ON]` / `[OFF]`, `DotGrid`, `BezierEdge`, & toggle tema)
  3. `editor.sceneSearchFilter and File Exit menu flow`
- **Smoke test runtime (`aru_editor.exe --smoke`):** Exit code **`0`**, **`frames=10, spriteCountTarget=1024, hasIconTexture=true, font=TTF, totalDrawCalls=3`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`).
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada `EditorWorkspaceState`, `EditorFrameStats`, `EditorGraphNode`, dan `EditorBuildResult`.

---

## 7. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Cetak biru Opsi A & wireframe 3 mode
- [Referensi API Renderer](renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `Camera2D`, `Texture2D`, `SpriteBatch`)
- [Referensi API UI](ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*)
- [Referensi API Graphics](graphics.md) — `aru.core:graphics.Image`, `Sampler`, & bindless textures
- [Referensi API Windowing](windowing.md) — `EventType::TextInput` & `handle::Context::waitEvents()`
- [Panduan Build](../building.md) — Opsi `ARU_BUILD_EDITOR`, `ARU_ASSETS_DIR`, target `aru_editor_lib`/`aru_editor`, & shader `sprite2d.spv`/`ui.spv`
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 6A & rencana Phase 6B
