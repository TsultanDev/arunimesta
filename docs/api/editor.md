# Referensi API Editor — `aru.editor` & `apps/editor` (`aru_editor.exe`)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.editor`** beserta ringkasan executable shell **`apps/editor` (`aru_editor.exe`)**. Seluruh deklarasi, nilai default, struct, enum, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 5C–5D**.

> **Isolasi Tooling & Konvensi Utama:**
> - Primary module adalah **`aru.editor`** dengan namespace **`aru::editor`**, target pustaka CMake **`aru_editor_lib`**, dan executable **`aru_editor`** (`aru_editor.exe`).
> - **0 byte di build game:** Baik `aru_ui` maupun `aru_editor_lib` **tidak** di-re-export oleh facade publik `aru` ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) dan **tidak** ditautkan oleh `aru_sandbox` ([apps/sandbox/CMakeLists.txt](../../apps/sandbox/CMakeLists.txt)).
> - **100% *headless* & bebas backend:** Seluruh file di `engine/modules/editor/` dan `engine/sources/editor/` memiliki **nol** referensi langsung ke `aru::graphics` maupun tipe/simbol backend OS/GPU — `aru.editor` hanya bergantung pada `aru_core` dan `aru_ui` (`uint64_t viewportTextureId` diteruskan sebagai ID opaque ke `aru::ui::viewportSlot()`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, vtable, RTTI, maupun `std::function`. Seluruh perubahan state editor dikirim melalui `aru::ui::CommandHistory` berbasis *plain function pointer*.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.editor:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.editor` | [engine/modules/editor/lib.cppm](../../engine/modules/editor/lib.cppm) | — (*facade*) | Me-re-export `:Types` dan `:Workspace` |
| `aru.editor:Types` | [types.cppm](../../engine/modules/editor/types.cppm) | — (*interface-only*) | `EditorLayerMode`, `editorLayerModeName()`, `TargetBuildProfile`, `targetBuildProfileName()`, `EditorFrameStats`, `EditorGraphNode`, `cmdSetLayerMode`..`cmdSetWireframe`, `EditorWorkspaceState` |
| `aru.editor:Workspace` | [workspace.cppm](../../engine/modules/editor/workspace.cppm) | [workspace.cpp](../../engine/sources/editor/workspace.cpp) | `EditorBuildResult`, `initEditorWorkspace()`, `setLayerMode()`..`setWireframe()`, `buildEditorWorkspace()` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Ui["aru.ui"]
    Types[":Types"]
    Workspace[":Workspace"]

    Core --> Types
    Ui --> Types
    Core --> Workspace
    Ui --> Workspace
    Types --> Workspace
```

### Cara Mengimpor

Tautkan target CMake **`aru_editor_lib`** (beserta **`aru_ui`** dan **`aru_core`**, atau cukup `aru_editor_lib` karena `aru_core` dan `aru_ui` ditautkan `PUBLIC` oleh `aru_editor_lib`), lalu impor:

```cpp
import aru.editor;
import aru.ui;
import aru.core;
```

---

## 2. `aru.editor:Types`

Sumber: [engine/modules/editor/types.cppm](../../engine/modules/editor/types.cppm) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.ui`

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
    bool                         secPlaybackOpen{true};
    bool                         secTransformOpen{true};
    bool                         secGraphicsOpen{true};
    float                        triangleSpeed{1.0f};
    float                        triangleScale{1.0f};
    float                        leftSplitRatio{0.22f};
    float                        rightSplitRatio{0.76f};
    float                        bottomSplitRatio{0.68f};
    uint32_t                     selectedItemIndex{0u};
    uint32_t                     bottomTabIndex{0u};
    uint32_t                     inspectorTabIndex{0u};
    uint32_t                     activeTransformTool{0u};
    std::array<bool, 4>          itemVisible{true, true, true, true};
    std::string                  sceneSearchFilter{};
    std::vector<EditorGraphNode> behaviorNodes{};
    std::vector<EditorGraphNode> renderGraphNodes{};
    aru::ui::CommandHistory      commandHistory{128u};
    std::vector<std::string>     consoleLogs{};
};
```

- `darkTheme` kini bernilai default **`true`** (memuat **Arunimesta Dark Theme** `darkDefaultTheme()` selaras dengan [assets/UI.jpeg](../../assets/UI.jpeg) & [assets/icon.png](../../assets/icon.png)); pengguna tetap dapat beralih ke `wireframeNeutralTheme()` lewat tombol `Theme`, menu `Edit -> Toggle Theme`, atau `setDarkTheme(state, false)`.
- `gridEnabled`, `secPlaybackOpen`/`secTransformOpen`/`secGraphicsOpen`, `inspectorTabIndex`, `activeTransformTool`, `itemVisible`, dan `sceneSearchFilter` menyimpan state tampilan UI Phase 5D (header lipat, tab inspector, tool transform, toggle visibilitas baris, dan filter pencarian).
- `consoleLogs` dibatasi hingga `64` entri terbaru oleh implementasi internal di [workspace.cpp](../../engine/sources/editor/workspace.cpp).
- `commandHistory` memakai kedalaman default `128u`.

---

## 3. `aru.editor:Workspace`

Sumber: [engine/modules/editor/workspace.cppm](../../engine/modules/editor/workspace.cppm) · Implementasi: [engine/sources/editor/workspace.cpp](../../engine/sources/editor/workspace.cpp) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.ui`, `:Types`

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

EditorBuildResult buildEditorWorkspace(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    uint64_t                    viewportTextureId,
    const EditorFrameStats&     stats
);
```

### Kontrak Lifetime `initEditorWorkspace()` (PENTING)

> **Alamat Stabil Wajib:** `initEditorWorkspace(EditorWorkspaceState& state)` mendaftarkan ketujuh handler perintah (`cmdSetLayerMode` .. `cmdSetWireframe`) ke `state.commandHistory` dengan menyimpan **`&state` sebagai `aru::ui::CommandHandler::userState`**. Oleh karena itu, **`state` wajib tetap berada di alamat memori yang stabil** setelah `initEditorWorkspace(state)` dipanggil (jangan di-`std::move` atau disalin ke lokasi baru yang menghancurkan instance lama).

### Perilaku Dispatcher & `buildEditorWorkspace()`

- **Dispatcher (`setLayerMode` .. `setWireframe`):** Bila nilai baru sama dengan nilai saat ini di `state`, fungsi langsung mengembalikan `{}` tanpa mendorong entri *no-op* ke `commandHistory`. Bila berbeda, fungsi membungkus pasangan `{oldValue, newValue}` via `aru::ui::packCommandPayload()` lalu mengeksekusi perintah lewat `state.commandHistory.execute(...)` sehingga seluruh aksi mendukung **Undo/Redo** deterministik dan mencatat log ke `state.consoleLogs`.
- **Inisialisasi Node Graph:** `initEditorWorkspace()` mengisi 3 node awal pada `behaviorNodes` (`"When: Play"`, `"Rotate Triangle"`, `"Tint RGB"`) dan 3 node awal pada `renderGraphNodes` (`"TrianglePass"`, `"UiComposite"`, `"Swapchain"`), serta 2 baris log awal di `consoleLogs`.
- **Tata Letak 2-Baris *Menu Bar + Grouped Toolbar* & 5 Zona (`assets/UI.jpeg`):**
  1. **Menu Bar (Row 1, `MainMenuBar`, `28px`):** `File` (`New Scene`, `Reset Layout`, `Exit` `Ctrl+Q` → `requestExit = true`), `Edit` (`Undo` `Ctrl+Z`, `Redo` `Ctrl+Y`, `Toggle Theme`), `Scene` (`Play / Pause` `Space`, `Toggle Grid`), `Assets` (`Reload Shaders (Stub)`), `Project` (`Profile: Portable`, `Profile: Dedicated Vulkan`), `Window` (`Creator Mode`, `Builder Mode`, `Systems Mode`), dan `Help` (`About Arunimesta`).
  2. **Grouped Toolbar (Row 2, `TopBar`, `36px`):** dipisahkan `separatorVertical` & `spacer` menjadi grup `Creator | Builder | Systems`, `Portable | Vulkan`, `Sel | Mov | Rot | Scl`, `Play | Pause | Undo | Redo`, `Theme`, serta kebijakan refresh `Auto | 60Hz | Uncapped`.
  3. **Middle Area:** panel kiri kontekstual (`Objects / Scene`, `Hierarchy`, atau `Passes & Resources`) dilengkapi **`SceneSearch`** (`searchBox` filter *case-insensitive* live terhadap `sceneSearchFilter`) dan toggle visibilitas **`[o]` / `[-]`** per baris (`itemVisible[i]`) | `LeftSplitter` | `ViewportColumn` (**`ViewportHeader`** `26px` `"Perspective | Lit | Shaded | Grid [On/Off] | Camera: 1.0x"` + **`MainViewport`** `viewportSlot`) | `RightSplitter` | panel kanan `Properties` dengan `tabBar` **`Inspector | Overrides`**, **`collapsingHeader`** (`State & Playback`, `Transform & Parameters`, serta `Graphics Pass` di mode `Systems` berisi toggle `Wireframe` dan badge `[Vulkan-only] Line fill` / `[Vulkan Active]`), dan **`sliderFloatRow`** (`Speed` `[0.0, 3.0]`, `Scale` `[0.25, 2.0]`).
  4. **Bottom Dock:** dipisah `BottomSplitter`; tab kontekstual (`Creator`: `Visual Behavior`, `Assets`, `Sprite Micro-Editor`; `Builder`: `Console / Logs`, `Shaders`, `Assets`; `Systems`: `Render Graph`, `Memory Budget`). Graph canvas (`BehaviorCanvas` / `RenderGraphCanvas`) merender latar **`DotGrid`** dengan node berwarna (`GraphNodeDesc`: node pertama `accentSecondary` tanpa input port, node tengah `accentPrimary`, node terakhir `accentWarm` tanpa output port).
  5. **Status Bar (`24px`):** menampilkan `Mode`, `Profile`, `Hint`, `FPS`, **`GPU Draws: 2`** (`stats.gpuDrawCalls`), **`UI Prims`** (`stats.drawCommands`), dan `ValErr`.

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

Sumber: [apps/editor/main.cpp](../../apps/editor/main.cpp), [apps/editor/font_ttf.hpp](../../apps/editor/font_ttf.hpp), [apps/editor/stb_truetype_impl.cpp](../../apps/editor/stb_truetype_impl.cpp), [apps/editor/font8x16.hpp](../../apps/editor/font8x16.hpp), [apps/editor/CMakeLists.txt](../../apps/editor/CMakeLists.txt) · Target CMake: **`aru_editor`** (bergantung pada `aru_shaders`, definisi `ARU_SHADERS_DIR="${CMAKE_BINARY_DIR}/shaders"`, link `PRIVATE aru_editor_lib aru_ui aru_core`).

- **Font Atlas Proporsional `stb_truetype` `.ttf` (`font_ttf.hpp` + `stb_truetype_impl.cpp`) & Fallback `font8x16.hpp`:**
  - Dependensi header-only **`stb`** diunduh opsional via `FetchContent` ketat di dalam [apps/editor/CMakeLists.txt](../../apps/editor/CMakeLists.txt) (**0 byte** di luar `aru_editor` — tidak ditautkan maupun di-include oleh `aru`, `aru_core`, `aru_ui`, `aru_editor_lib`, atau `aru_sandbox.exe`).
  - `stb_truetype_impl.cpp` dikompilasi terpisah dengan warning suppression lokal (`-w` / `/w`) dan menghasilkan atlas RGBA8 **`512×512`** dengan **2×2 oversampling** untuk 96 glif ASCII cetak (`0x20..0x7F`), memeriksa kandidat `"assets/fonts/Inter-Regular.ttf"`, `"C:/Windows/Fonts/segoeui.ttf"`, dan `"C:/Windows/Fonts/arial.ttf"`.
  - Bila tidak ada file `.ttf` yang dapat dimuat, `loadEditorFontAtlas()` otomatis jatuh kembali ke bitmap monokrom bawaan `font8x16.hpp` (`128×96`). Sampler font memilih `FilterMode::Linear` untuk TTF dan `FilterMode::Nearest` untuk bitmap fallback.
- **Pipeline 2-Pass Berbasis Vulkan:**
  1. **Pass 1 (*Offscreen Viewport*):** Merender *First Triangle* (`triangle.spv`, mendukung `PolygonMode::Fill` dan `PolygonMode::Line` kondisional untuk mode `Wireframe`) ke `ImageHandle` offscreen `R8G8B8A8Unorm` yang ukurannya mengikuti `built.viewport.bounds` dan didaftarkan ke slot bindless dengan sampler `Linear`.
  2. **Pass 2 (*UI SDF Bindless*):** Mengubah `UiDrawCommand` (termasuk `DotGrid` dengan `kind = 6u` serta glif proporsional `PackedGlyph` / fallback bitmap) menjadi array `GpuUiPrimitive` (`96 byte`, dialamatkan via *Buffer Device Address*) lalu merender seluruh panel, *rounded rect*, *border*, kurva *Bezier*, *dot grid*, glif teks, popup menu overlay, dan slot viewport dengan shader `ui.spv` (`useBindlessTextures = true`, `BlendMode::AlphaBlend`) ke swapchain (2 *frames-in-flight* + `TimelineSemaphore`).
- **3 Mode & Tema Default Gelap:** Mendukung peralihan langsung `Creator`, `Builder`, dan `Systems`, sinkronisasi `applyFontMetrics()` setiap kali `built.themeChanged` bernilai `true`, serta penutupan window bersih saat `built.requestExit` aktif (`File -> Exit`).
- **Kebijakan Refresh Loop Interaktif (`1280×720`, `"Arunimesta Editor — Phase 5D"`):**
  - **`Auto`:** Memanggil `context.waitEvents(250u)` (*idle sleep*) saat `!workspace.playing && ui.refreshHint() == FrameRefreshHint::Idle`; selain itu memakai `pollEvents()`.
  - **`PowerSaver` (`60Hz`):** Menjaga interval frame sekitar `16667 µs` (~60 Hz) dengan `std::this_thread::sleep_until(...)`.
  - **`Uncapped`:** Merender kontinu tanpa tidur antar-frame.
- **Mode Verifikasi `--smoke`:** Membuka window tersembunyi `640×360`, merender **8 frame** (2 frame `Creator` → 2 frame `Builder` → 2 frame `Systems` dengan uji `setDarkTheme(false)` + `undo` + `redo` + `undo`, `setTargetProfile(DedicatedVulkan)`, dan `setWireframe(true)` bila didukung → `swapchain.recreate()` eksplisit + 2 frame), memanggil `device.waitIdle()`, menghancurkan seluruh resource GPU, mencetak ringkasan `font=TTF` (atau `Bitmap8x16` bila fallback), lalu memverifikasi `imageCount()`, `samplerCount()`, `pipelineCount()`, `shaderCount()`, `bufferCount()`, `bindlessTextureCount()`, `memoryStats().allocationCount`, `validationErrorCount()`, dan `validationWarningCount()` seluruhnya bernilai **`0`**.

---

## 6. Status Verifikasi

- **Unit test *headless* ([tests/editor_tests.cpp](../../tests/editor_tests.cpp), `aru_editor_tests`):** **3/3 PASS** tanpa window maupun GPU:
  1. `editor.initEditorWorkspace and CommandHistory Undo/Redo`
  2. `editor.buildEditorWorkspace 3 modes and DrawCommands`
  3. `editor.sceneSearchFilter and File Exit menu flow`
- **Smoke test runtime (`aru_editor.exe --smoke`):** Exit code **`0`**, **`font=TTF`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`).
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada `EditorWorkspaceState`, `EditorFrameStats`, `EditorGraphNode`, dan `EditorBuildResult`.

---

## 7. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Cetak biru Opsi A & wireframe 3 mode
- [Referensi API UI](ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*)
- [Referensi API Graphics](graphics.md) — `aru.core:graphics.Image`, `Sampler`, & bindless textures
- [Referensi API Windowing](windowing.md) — `EventType::TextInput` & `handle::Context::waitEvents()`
- [Panduan Build](../building.md) — Opsi `ARU_BUILD_EDITOR`, target `aru_editor_lib`/`aru_editor`, & shader `ui.spv`
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 5C & rencana Phase 6
