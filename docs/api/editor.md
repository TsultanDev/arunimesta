# Referensi API Editor — `aru.editor` & `apps/editor` (`aru_editor.exe`)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.editor`** beserta ringkasan executable shell **`apps/editor` (`aru_editor.exe`)**. Seluruh deklarasi, nilai default, struct, enum, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 5C–7C** beserta **UI Visual Polish Pass & Modular Layout Refactor**.

> **Isolasi Tooling & Konvensi Utama:**
> - Primary module adalah **`aru.editor`** dengan namespace **`aru::editor`**, target pustaka CMake **`aru_editor_lib`**, dan executable **`aru_editor`** (`aru_editor.exe`).
> - **0 byte di build game:** Baik `aru_ui` maupun `aru_editor_lib` **tidak** di-re-export oleh facade publik `aru` ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) dan **tidak** ditautkan oleh `aru_sandbox` ([apps/sandbox/CMakeLists.txt](../../apps/sandbox/CMakeLists.txt)).
> - **Bebas backend langsung:** Seluruh file di `engine/modules/editor/` dan `engine/sources/editor/` hanya bergantung pada `aru_core`, `aru_renderer`, `aru_engine`, dan `aru_ui`, **tanpa** memanggil API device/command buffer maupun simbol backend OS/GPU (`uint64_t viewportTextureId` diteruskan sebagai ID opaque ke `aru::ui::viewportSlot()`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, vtable, RTTI, maupun `std::function`. Seluruh perubahan state editor dikirim melalui `aru::ui::CommandHistory` berbasis *plain function pointer*.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.editor:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.editor` | [engine/modules/editor/lib.cppm](../../engine/modules/editor/lib.cppm) | — (*facade*) | Me-re-export `:Types`, `:SpriteMicroEditor`, `:ViewportInteraction`, `:Workspace`, dan `:Panels` |
| `aru.editor:Types` | [types.cppm](../../engine/modules/editor/types.cppm) | — (*interface-only*) | `EditorLayerMode`, `TargetBuildProfile`, `ViewportDimension`, `PreviewState` + `previewStateName()`, `ControlPlacement`, `EditorLayoutPreset` (`Classic`/`Wide`/`Focus`/`NodeStudio`), `EditorThemePreset` (`ObsidianSlate`/`GraphitePro`/`LightStudio`/`Wireframe`), `EditorLayoutConfig`, `EditorToast`, `EditorFrameStats`, `EditorGraphNode`, `cmdSetLayerMode`..`cmdSetEntityMaterial`, record undo ECS/*Visual Behavior*/sprite/material, `ShaderHotReloadEntry`, `EditorWorkspaceState` (`uiAnimationsEnabled{false}`, `toasts`, `themePreset`, `themeCrossFade*`, `commandPalette*`, `materialPicker*`, `settingsPopover*`) |
| `aru.editor:SpriteMicroEditor` | [sprite_micro_editor.cppm](../../engine/modules/editor/sprite_micro_editor.cppm) | [sprite_micro_editor.cpp](../../engine/sources/editor/sprite_micro_editor.cpp) | `spritePaletteColorCount = 12u`, `packRgba8()`, `SpritePixelCanvas` (`8×8`/`16×16`/`32×32`, palet 12 warna, `MirrorX`, `Fill`, `Clear`) |
| `aru.editor:ViewportInteraction` | [viewport_interaction.cppm](../../engine/modules/editor/viewport_interaction.cppm) | [viewport_interaction.cpp](../../engine/sources/editor/viewport_interaction.cpp) | `GizmoAxis`, `gizmoAxisDirection()`, `pickEntity3D()`, `pickEntity2D()`, `hitTestGizmoAxis()`, `projectRayOntoAxis()` |
| `aru.editor:Workspace` | [workspace.cppm](../../engine/modules/editor/workspace.cppm) | [workspace_commands.cpp](../../engine/sources/editor/workspace_commands.cpp), [workspace.cpp](../../engine/sources/editor/workspace.cpp) | `EditorBuildResult` (`requestLaunchRuntime`, `requestStopRuntime`, `requestReloadShaders`, `requestExportSpritePng`), handler command & Undo/Redo (`workspace_commands.cpp`), serta koordinator `buildEditorWorkspace()` (`workspace.cpp`) dengan 4 layout preset, `Ctrl+K` toggle, `ui.setReducedMotion(!state.uiAnimationsEnabled)`, & theme cross-fade |
| `aru.editor:Panels` | [panels.cppm](../../engine/modules/editor/panels.cppm) | [panels.cpp](../../engine/sources/editor/panels.cpp) | Helper `themeTokensForPreset()`, `applyLayoutPreset()`, `applyThemePreset()`, `focusCameraOnSelectedEntity()`, `pushEditorToast()`, plus 13 fungsi builder UI (`buildMainMenuBar`, `buildTopBar`, `buildEditorSettingsSection`, `buildSettingsPopover`, `buildMaterialColorPickerPopover`, `buildCommandPaletteOverlay`, `buildGraphContextMenuOverlay`, `buildToastOverlay`, `buildLeftPanel`, `buildViewportPanel`, `buildInspectorPanel`, `buildBottomDockPanel`, `buildStatusBar`) |

Pemecahan unit implementasi di `engine/sources/editor/` menjaga tanggung jawab terpisah tanpa mengubah kontrak `aru_editor_lib`:
- [workspace_commands.cpp](../../engine/sources/editor/workspace_commands.cpp): registrasi & handler `CommandHistory`, `initEditorWorkspace()`, `startPreview()`/`pausePreview()`/`stopPreview()`, mutasi ECS/*Visual Behavior*/sprite/material, serta `saveActiveScene()`/`loadActiveScene()`.
- [panels.cpp](../../engine/sources/editor/panels.cpp): implementasi 9 builder panel visual (`Creator`, `Builder`, `Systems`) dan popover `Settings`.
- [workspace.cpp](../../engine/sources/editor/workspace.cpp): orkestrator `buildEditorWorkspace()` (`65` baris) yang merangkai panel, splitter, `buildSettingsPopover()`, serta sinkronisasi tema aktif.

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Renderer["aru.renderer"]
    Engine["aru.engine"]
    Ui["aru.ui"]
    Types[":Types"]
    Sprite[":SpriteMicroEditor"]
    Viewport[":ViewportInteraction"]
    Workspace[":Workspace"]
    Panels[":Panels"]

    Core --> Sprite
    Core --> Types
    Renderer --> Types
    Engine --> Types
    Ui --> Types
    Sprite --> Types
    Core --> Viewport
    Renderer --> Viewport
    Engine --> Viewport
    Core --> Workspace
    Renderer --> Workspace
    Engine --> Workspace
    Ui --> Workspace
    Types --> Workspace
    Core --> Panels
    Renderer --> Panels
    Engine --> Panels
    Ui --> Panels
    Types --> Panels
    Workspace --> Panels
```

### Cara Mengimpor

Tautkan target CMake **`aru_editor_lib`** (`aru_core`, `aru_renderer`, `aru_engine`, dan `aru_ui` diteruskan `PUBLIC` oleh `aru_editor_lib`), lalu impor:

```cpp
import aru.editor;
import aru.engine;
import aru.renderer;
import aru.ui;
import aru.core;
```

---

## 2. `aru.editor:Types`

Sumber: [engine/modules/editor/types.cppm](../../engine/modules/editor/types.cppm) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.renderer`, `aru.engine`, `aru.ui`, `:SpriteMicroEditor`

### Enum Mode Lapisan, Profil Target, & Dimensi Viewport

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

enum class ViewportDimension : uint32_t {
    Mode3D = 0,
    Mode2D = 1
};

[[nodiscard]] constexpr std::string_view viewportDimensionName(ViewportDimension dim) noexcept;

enum class PreviewState : uint32_t {
    Editing    = 0,
    Previewing = 1,
    Paused     = 2
};

[[nodiscard]] constexpr std::string_view previewStateName(PreviewState state) noexcept;
```

- `editorLayerModeName()` mengembalikan `"Creator"`, `"Builder"`, `"Systems"`, atau `"Unknown"`.
- `targetBuildProfileName()` mengembalikan `"Portable"`, `"Vulkan"`, atau `"Unknown"`.
- `viewportDimensionName()` mengembalikan `"3D"`, `"2D"`, atau `"Unknown"`.
- `previewStateName()` *(Phase 7B)* mengembalikan `"EDIT"`, `"PREVIEW"`, `"PAUSED"`, atau `"Unknown"`.

### Penempatan Kontrol Modular (`ControlPlacement` & `EditorLayoutConfig`)

```cpp
enum class ControlPlacement : uint32_t {
    SettingsPopover = 0,
    TopBar          = 1,
    Both            = 2
};

struct EditorLayoutConfig {
    ControlPlacement refreshModePlacement{ControlPlacement::SettingsPopover};
    ControlPlacement themePlacement{ControlPlacement::SettingsPopover};
    ControlPlacement profilePlacement{ControlPlacement::TopBar};
    bool             showStatusBar{true};
    bool             showViewportHeader{true};
};
```

Secara default, kontrol **`Refresh Rate` (`Auto / 60Hz / Uncapped`)** dan **`Theme` (`Dark / Wireframe`)** ditempatkan di popover **`Settings`** (tombol ikon gear di kanan `TopBar`), sedangkan pemilih profil **`Portable / Vulkan`** tetap di `TopBar`. Pengguna dapat memindahkan `Refresh` atau `Theme` ke `TopBar` secara langsung lewat toggle *Show Refresh in TopBar* dan *Show Theme in TopBar* di dalam popover `Settings`.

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

### ID Perintah (`aru::ui::CommandTypeId`) & Record Undo ECS / *Visual Behavior*

```cpp
inline constexpr aru::ui::CommandTypeId cmdSetLayerMode            = 1u;
inline constexpr aru::ui::CommandTypeId cmdSetTargetProfile        = 2u;
inline constexpr aru::ui::CommandTypeId cmdSetPlaying              = 3u; // konstanta legacy; tidak didaftarkan di initEditorWorkspace()
inline constexpr aru::ui::CommandTypeId cmdSetTriangleSpeed        = 4u;
inline constexpr aru::ui::CommandTypeId cmdSetTriangleScale        = 5u;
inline constexpr aru::ui::CommandTypeId cmdSetDarkTheme            = 6u;
inline constexpr aru::ui::CommandTypeId cmdSetWireframe            = 7u;
inline constexpr aru::ui::CommandTypeId cmdSetPassEnabled          = 8u;
inline constexpr aru::ui::CommandTypeId cmdSetViewportDimension    = 9u;
inline constexpr aru::ui::CommandTypeId cmdAddEntity               = 10u;
inline constexpr aru::ui::CommandTypeId cmdDeleteEntity            = 11u;
inline constexpr aru::ui::CommandTypeId cmdSetEntityTransform      = 12u;
inline constexpr aru::ui::CommandTypeId cmdSetEntityVisible        = 13u;
inline constexpr aru::ui::CommandTypeId cmdAddBehaviorNode         = 14u;
inline constexpr aru::ui::CommandTypeId cmdRemoveBehaviorNode      = 15u;
inline constexpr aru::ui::CommandTypeId cmdConnectBehaviorNodes    = 16u;
inline constexpr aru::ui::CommandTypeId cmdDisconnectBehaviorNodes = 17u;
inline constexpr aru::ui::CommandTypeId cmdUpdateBehaviorNode      = 18u;
inline constexpr aru::ui::CommandTypeId cmdPaintSpriteStroke       = 19u;
inline constexpr aru::ui::CommandTypeId cmdSetEntityMaterial       = 20u;

struct EntityTransformRecord {
    uint64_t                        entityUid{0u};
    aru::engine::TransformComponent oldTransform{};
    aru::engine::TransformComponent newTransform{};
};

struct EntityVisibilityRecord {
    uint64_t entityUid{0u};
    bool     oldVisible{true};
    bool     newVisible{true};
};

struct EntitySnapshotRecord {
    uint64_t                             uid{0u};
    std::string                          name{};
    uint64_t                             parentUid{0u};
    aru::engine::TransformComponent      transform{};
    bool                                 hasMesh{false};
    aru::engine::MeshRendererComponent   mesh{};
    bool                                 hasSprite{false};
    aru::engine::SpriteRendererComponent sprite{};
    bool                                 hasCamera{false};
    aru::engine::CameraComponent         camera{};
    bool                                 hasLight{false};
    aru::engine::LightComponent          light{};
};

struct BehaviorNodeSnapshotRecord {
    aru::engine::BehaviorNode              node{};
    std::vector<aru::engine::BehaviorEdge> incidentEdges{};
};

struct BehaviorEdgeRecord {
    aru::engine::BehaviorEdge edge{};
};

struct BehaviorNodeEditRecord {
    aru::engine::BehaviorNode oldNode{};
    aru::engine::BehaviorNode newNode{};
};

struct SpriteStrokeRecord {
    uint32_t              oldWidth{16u};
    uint32_t              oldHeight{16u};
    std::vector<uint32_t> oldPixels{};
    uint32_t              newWidth{16u};
    uint32_t              newHeight{16u};
    std::vector<uint32_t> newPixels{};
};

struct EntityMaterialRecord {
    uint64_t        entityUid{0u};
    aru::math::Vec4 oldColor{};
    aru::math::Vec4 oldRimColor{};
    float           oldRimPower{3.0f};
    aru::math::Vec4 newColor{};
    aru::math::Vec4 newRimColor{};
    float           newRimPower{3.0f};
};

struct ShaderHotReloadEntry {
    std::string name{};
    std::string status{"Ready"};
    std::string lastDiagnostic{};
    bool        ok{true};
    uint32_t    reloadCount{0u};
};
```

### `EditorWorkspaceState`

```cpp
struct EditorWorkspaceState {
    EditorLayerMode                         layerMode{EditorLayerMode::Creator};
    TargetBuildProfile                      targetProfile{TargetBuildProfile::Portable};
    ViewportDimension                       viewportDimension{ViewportDimension::Mode3D};
    PreviewState                            previewState{PreviewState::Editing};
    bool                                    darkTheme{true};
    bool                                    sceneDirty{false};
    bool                                    runtimeGameRunning{false};
    bool                                    justEnteredPreview{false};
    bool                                    wireframePipeline{false};
    bool                                    gridEnabled{true};
    bool                                    gizmoEnabled{true};
    bool                                    hasIconTexture{false};
    bool                                    secPlaybackOpen{true};
    bool                                    secTransformOpen{true};
    bool                                    secMaterialOpen{true};
    bool                                    secGraphicsOpen{true};
    bool                                    secBehaviorOpen{true};
    bool                                    spriteStrokeActive{false};
    bool                                    autoWatchShaders{false};
    float                                   triangleSpeed{1.0f};
    float                                   triangleScale{1.0f};
    float                                   leftSplitRatio{0.22f};
    float                                   rightSplitRatio{0.76f};
    float                                   bottomSplitRatio{0.68f};
    uint32_t                                selectedPassIndex{0u};
    uint32_t                                spriteCountTarget{64u};
    uint32_t                                bottomTabIndex{0u};
    uint32_t                                inspectorTabIndex{0u};
    uint32_t                                activeTransformTool{0u};
    uint32_t                                hoveredGizmoAxis{0u};
    uint32_t                                draggingGizmoAxis{0u};
    uint32_t                                selectedBehaviorNodeId{0u};
    uint32_t                                pendingLinkFromNodeId{0u};
    uint32_t                                spriteStrokeStartW{16u};
    uint32_t                                spriteStrokeStartH{16u};
    float                                   gizmoDragStartParam{0.0f};
    aru::engine::TransformComponent         gizmoDragStartTransform{};
    aru::engine::Scene                      scene{};
    aru::engine::EntityId                   selectedEntity{};
    SpritePixelCanvas                       spriteCanvas{};
    std::string                             spriteExportPath{"sprite_custom.png"};
    std::vector<uint32_t>                   spriteStrokeStartPixels{};
    std::array<ShaderHotReloadEntry, 5>     shaderStatuses{};
    std::string                             sceneName{"Default Showcase"};
    std::string                             activeScenePath{"scene_default.arucsn"};
    std::string                             previewSnapshotArucsn{};
    aru::engine::FixedStepClock             stepClock{};
    std::vector<EntityTransformRecord>      transformUndoRecords{};
    std::vector<EntityVisibilityRecord>     visibilityUndoRecords{};
    std::vector<EntitySnapshotRecord>       entityUndoRecords{};
    std::vector<BehaviorNodeSnapshotRecord> behaviorNodeUndoRecords{};
    std::vector<BehaviorEdgeRecord>         behaviorEdgeUndoRecords{};
    std::vector<BehaviorNodeEditRecord>     behaviorEditUndoRecords{};
    std::vector<SpriteStrokeRecord>         spriteUndoRecords{};
    std::vector<EntityMaterialRecord>       materialUndoRecords{};
    std::string                             sceneSearchFilter{};
    aru::renderer::RenderGraph              renderGraph{};
    aru::render3d::Camera3D                 camera3D{};
    aru::render2d::Camera2D                 camera2D{};
    aru::renderer::RenderPassId             scene3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId             grid3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId             gizmo3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId             sprite2dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId             uiPassId{aru::renderer::invalidRenderPassId};
    std::vector<EditorGraphNode>            renderGraphNodes{};
    aru::ui::CommandHistory                 commandHistory{128u};
    std::vector<std::string>                consoleLogs{};
    EditorLayoutConfig                      layoutConfig{};
    bool                                    settingsPopoverOpen{false};
    aru::math::Rect                         settingsButtonRect{};
};
```

- **State Opsi C Hybrid & *Visual Behavior* (Phase 7B):**
  - `previewState` bernilai default **`PreviewState::Editing`** (viewport beku); `previewSnapshotArucsn` menyimpan snapshot `.arucsn` in-memory selama `Previewing`/`Paused` untuk dipulihkan persis saat `stopPreview()`.
  - `sceneDirty` menandai perubahan belum tersimpan **hanya ketika mutasi terjadi di mode `Editing`** (ditampilkan sebagai `*` di `ViewportHeader`).
  - `runtimeGameRunning` melacak status proses eksternal `aru_sandbox.exe --scene` yang dikelola oleh [apps/editor/headers/process_launcher.hpp](../../apps/editor/headers/process_launcher.hpp).
  - Node dan edge *Visual Behavior* tidak lagi memakai vector tiruan `behaviorNodes`, melainkan langsung hidup di `state.scene.behaviorGraph()` dengan 3 arena record undo (`behaviorNodeUndoRecords`, `behaviorEdgeUndoRecords`, `behaviorEditUndoRecords`).
- **State *Sprite Micro-Editor*, *Material* & *Shader Hot-Reload* (Phase 7C):**
  - `spriteCanvas` (`SpritePixelCanvas`, default `16×16` ikon kristal/bintang prosedural) menyimpan `gpuDirty` & `revision` untuk sinkronisasi langsung ke tekstur GPU bindless, ditambah `spriteExportPath` (`"sprite_custom.png"` default) dan `spriteUndoRecords` untuk Undo/Redo per sapuan.
  - `materialUndoRecords` menyimpan perubahan `color`, `rimColor`, dan `rimPower` pada `MeshRendererComponent`.
  - `shaderStatuses` (`std::array<ShaderHotReloadEntry, 5>`) melacak status reload (`"Ready"` / `"OK"` / `"ERR"`), cuplikan diagnostik tersanitasi (maks. `120` karakter), dan `reloadCount` untuk `mesh3d.slang`, `grid3d.slang`, `gizmo3d.slang`, `sprite2d.slang`, dan `ui.slang`, sedangkan `autoWatchShaders` mengaktifkan polling file otomatis (default `false`).

- **Migrasi ECS Phase 7A:** Array statis `itemVisible` dan `selectedItemIndex` telah digantikan oleh `aru::engine::Scene scene`, `aru::engine::EntityId selectedEntity`, `sceneName`, `activeScenePath`, `stepClock` (`aru::engine::FixedStepClock`), serta 3 arena record undo (`transformUndoRecords`, `visibilityUndoRecords`, `entityUndoRecords`) yang dirujuk oleh payload indeks ringan di `CommandHistory` berbasis UID stabil (`entityUid`).
- **State Interaksi Gizmo:** `hoveredGizmoAxis`, `draggingGizmoAxis`, `gizmoDragStartParam`, dan `gizmoDragStartTransform` menyimpan status *hover/drag* sumbu `0 = None, 1 = X, 2 = Y, 3 = Z`.
- `viewportDimension` bernilai default **`ViewportDimension::Mode3D`**.
- `darkTheme` bernilai default **`true`** (**Arunimesta Dark Theme** `darkDefaultTheme()` selaras [assets/UI.jpeg](../../assets/UI.jpeg) & [assets/icon.png](../../assets/icon.png)).
- `renderGraph` menyimpan **5 pass aktif** (`Scene3DPass`, `Grid3DPass`, `Gizmo3DPass`, `Sprite2DPass`, `UiComposite`); `gridEnabled`/`gizmoEnabled` disinkronkan dua arah terhadap `grid3dPassId` dan `gizmo3dPassId`.
- `consoleLogs` dibatasi hingga `64` entri terbaru; `commandHistory` memakai kedalaman default `128u`.

---

## 3. `aru.editor:SpriteMicroEditor` *(Phase 7C)*

Sumber: [sprite_micro_editor.cppm](../../engine/modules/editor/sprite_micro_editor.cppm) · Implementasi: [sprite_micro_editor.cpp](../../engine/sources/editor/sprite_micro_editor.cpp) · Namespace: `aru::editor`

Model data kanvas piksel *headless* bebas backend GPU untuk mengedit sprite `8×8`, `16×16`, atau `32×32` langsung di dalam editor.

```cpp
inline constexpr size_t spritePaletteColorCount = 12u;

[[nodiscard]] constexpr uint32_t packRgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept;

struct SpritePixelCanvas {
    uint32_t              width{16u};
    uint32_t              height{16u};
    std::vector<uint32_t> pixels{};
    uint32_t              selectedColorIndex{0u};
    bool                  eraserMode{false};
    bool                  mirrorX{false};
    bool                  useInViewport{true};
    bool                  gpuDirty{true};
    uint64_t              revision{1u};

    void resetDefaultArt(uint32_t size = 16u);
    void resize(uint32_t newSize);
    bool setPixel(uint32_t x, uint32_t y, uint32_t rgba) noexcept;
    [[nodiscard]] uint32_t getPixel(uint32_t x, uint32_t y) const noexcept;
    void fill(uint32_t rgba) noexcept;
    void clearTransparent() noexcept;
    [[nodiscard]] uint32_t activeColorRgba() const noexcept;
    [[nodiscard]] std::span<const std::byte> byteSpan() const noexcept;
    [[nodiscard]] static std::span<const uint32_t> palette() noexcept;
    [[nodiscard]] static std::string_view paletteName(size_t index) noexcept;
};
```

- `palette()` menyediakan **12 warna** bernama: `Cyn`, `Blu`, `Gld`, `Crl`, `Emr`, `Vlt`, `Wht`, `Gry`, `Slt`, `Nvy`, `Blk`, dan `Clr` (transparan `RGBA(0, 0, 0, 0)`).
- `resize()` menormalisasi ukuran ke `8u`, `16u`, atau `32u`, menyalin piksel kiri-atas yang muat ke buffer baru, dan menyetel `gpuDirty = true` + menaikkan `revision`.
- `setPixel()` mendukung `mirrorX` (mencerminkan otomatis ke `width - 1u - x`), menolak koordinat di luar batas tanpa crash, dan hanya menaikkan `revision` / `gpuDirty` bila piksel benar-benar berubah.
- `activeColorRgba()` mengembalikan `0u` ketika `eraserMode == true`, atau warna palet terpilih.

---

## 4. `aru.editor:ViewportInteraction` *(Phase 7A)*

Sumber: [viewport_interaction.cppm](../../engine/modules/editor/viewport_interaction.cppm) · Implementasi: [viewport_interaction.cpp](../../engine/sources/editor/viewport_interaction.cpp) · Namespace: `aru::editor`

Matematika interaksi viewport murni (*headless*, tanpa dependensi GPU/windowing) untuk *ray-picking* entitas 3D/2D dan manipulasi sumbu gizmo 3D.

```cpp
enum class GizmoAxis : uint32_t {
    None = 0,
    X    = 1,
    Y    = 2,
    Z    = 3
};

[[nodiscard]] aru::math::Vec3       gizmoAxisDirection(GizmoAxis axis) noexcept;
[[nodiscard]] aru::engine::EntityId pickEntity3D(
    const aru::engine::Scene&      scene,
    const aru::render3d::Camera3D& camera,
    aru::math::Vec2                localMousePos
) noexcept;
[[nodiscard]] aru::engine::EntityId pickEntity2D(
    const aru::engine::Scene&      scene,
    const aru::render2d::Camera2D& camera,
    aru::math::Vec2                localMousePos
) noexcept;
[[nodiscard]] GizmoAxis             hitTestGizmoAxis(
    const aru::render3d::Camera3D& camera,
    const aru::math::Vec3&         gizmoOrigin,
    aru::math::Vec2                localMousePos,
    float                          worldScaleFactor = 0.16f
) noexcept;
[[nodiscard]] float                 projectRayOntoAxis(
    const aru::render3d::Ray3D& ray,
    const aru::math::Vec3&      axisOrigin,
    const aru::math::Vec3&      axisDir
) noexcept;
```

- `gizmoAxisDirection()` mengembalikan vektor satuan `(1,0,0)`, `(0,1,0)`, `(0,0,1)`, atau `(0,0,0)` untuk `GizmoAxis::None`.
- `pickEntity3D()` menembakkan `camera.screenPointToRay(localMousePos)` lalu melakukan uji *ray-sphere* terhadap semua entitas ber-`MeshRendererComponent` yang `visible == true` dan `meshKind != None` (radius dasar: `Pyramid = 0.95f` dengan offset pusat `+0.8f * |scale.y|`, `Cube = 0.86f`, `Sphere = 0.36f`, `Plane = 1.20f`, dikali `max(|scale.x|, |scale.y|, |scale.z|)`). Mengembalikan entitas terdekat di depan kamera.
- `pickEntity2D()` mengonversi koordinat via `camera.screenToWorld(localMousePos)` lalu menguji *AABB hit* terhadap semua entitas ber-`SpriteRendererComponent` yang `visible == true`, memilih entitas dengan `sortLayer` tertinggi.
- `hitTestGizmoAxis()` menghitung jarak terdekat *ray-to-segment* ke panah sumbu X, Y, dan Z dari `gizmoOrigin` (rentang segmen `[0.10, 1.05] * scale`, radius toleransi `0.15 * scale`, dengan `scale = max(camera.safeDistance() * worldScaleFactor, 0.1f)`).
- `projectRayOntoAxis()` memproyeksikan titik terdekat sinar kamera ke garis sumbu dunia (`axisOrigin + s * axisDir`) dan mengembalikan parameter skalar `s` (fallback `0.0f` bila sejajar/degenerat atau non-finite).

---

## 5. `aru.editor:Workspace`

Sumber: [engine/modules/editor/workspace.cppm](../../engine/modules/editor/workspace.cppm) · Implementasi: [workspace_commands.cpp](../../engine/sources/editor/workspace_commands.cpp) & [workspace.cpp](../../engine/sources/editor/workspace.cpp) · Namespace: `aru::editor`

### `EditorBuildResult`

```cpp
struct EditorBuildResult {
    aru::ui::ViewportSlotResult viewport{};
    bool                        themeChanged{false};
    bool                        requestExit{false};
    bool                        requestLaunchRuntime{false};
    bool                        requestStopRuntime{false};
    bool                        requestReloadShaders{false};
    bool                        requestExportSpritePng{false};
};
```

### Fungsi Inisialisasi, Dispatcher & Persistensi

```cpp
[[nodiscard]] aru::base::Result<void> initEditorWorkspace(EditorWorkspaceState& state);

[[nodiscard]] aru::base::Result<void>     setLayerMode(EditorWorkspaceState& state, EditorLayerMode mode);
[[nodiscard]] aru::base::Result<void>     setTargetProfile(EditorWorkspaceState& state, TargetBuildProfile profile);
[[nodiscard]] aru::base::Result<void>     startPreview(EditorWorkspaceState& state);
void                                      pausePreview(EditorWorkspaceState& state) noexcept;
[[nodiscard]] aru::base::Result<void>     stopPreview(EditorWorkspaceState& state);
[[nodiscard]] aru::base::Result<uint32_t> addBehaviorNode(EditorWorkspaceState& state, aru::engine::BehaviorNodeKind kind);
[[nodiscard]] aru::base::Result<void>     removeBehaviorNode(EditorWorkspaceState& state, uint32_t nodeId);
[[nodiscard]] aru::base::Result<void>     connectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId);
[[nodiscard]] aru::base::Result<void>     disconnectBehaviorNodes(EditorWorkspaceState& state, uint32_t fromNodeId, uint32_t toNodeId);
[[nodiscard]] aru::base::Result<void>     updateBehaviorNode(
    EditorWorkspaceState&            state,
    const aru::engine::BehaviorNode& oldNode,
    const aru::engine::BehaviorNode& newNode
);
[[nodiscard]] aru::base::Result<void>     setTriangleSpeed(EditorWorkspaceState& state, float speed);
[[nodiscard]] aru::base::Result<void>     setTriangleScale(EditorWorkspaceState& state, float scale);
[[nodiscard]] aru::base::Result<void>     setDarkTheme(EditorWorkspaceState& state, bool dark);
[[nodiscard]] aru::base::Result<void>     setWireframe(EditorWorkspaceState& state, bool wireframe);
[[nodiscard]] aru::base::Result<void>     setPassEnabled(EditorWorkspaceState& state, aru::renderer::RenderPassId passId, bool enabled);
[[nodiscard]] aru::base::Result<void>     setViewportDimension(EditorWorkspaceState& state, ViewportDimension dimension);
[[nodiscard]] aru::base::Result<void>     addPrimitiveEntity(EditorWorkspaceState& state, aru::engine::PrimitiveMeshKind kind);
[[nodiscard]] aru::base::Result<void>     deleteEntity(EditorWorkspaceState& state, aru::engine::EntityId entity);
[[nodiscard]] aru::base::Result<void>     setEntityTransform(
    EditorWorkspaceState&                  state,
    aru::engine::EntityId                  entity,
    const aru::engine::TransformComponent& oldTransform,
    const aru::engine::TransformComponent& newTransform
);
[[nodiscard]] aru::base::Result<void>     setEntityVisible(EditorWorkspaceState& state, aru::engine::EntityId entity, bool visible);
[[nodiscard]] aru::base::Result<void>     commitSpriteStroke(
    EditorWorkspaceState&     state,
    uint32_t                  oldWidth,
    uint32_t                  oldHeight,
    std::span<const uint32_t> oldPixels
);
[[nodiscard]] aru::base::Result<void>     setEntityMaterial(
    EditorWorkspaceState&  state,
    aru::engine::EntityId  entity,
    const aru::math::Vec4& oldColor,
    const aru::math::Vec4& oldRimColor,
    float                  oldRimPower,
    const aru::math::Vec4& newColor,
    const aru::math::Vec4& newRimColor,
    float                  newRimPower
);
void                                      recordShaderReloadResult(
    EditorWorkspaceState& state,
    std::string_view      shaderName,
    bool                  ok,
    std::string_view      diagnostic
);
[[nodiscard]] aru::base::Result<void>     saveActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});
[[nodiscard]] aru::base::Result<void>     loadActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});

EditorBuildResult buildEditorWorkspace(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    uint64_t                    viewportTextureId,
    const EditorFrameStats&     stats,
    uint64_t                    customSpriteTextureId = 0u
);
```

### Kontrak Lifetime `initEditorWorkspace()` (PENTING)

> **Alamat Stabil Wajib:** `initEditorWorkspace(EditorWorkspaceState& state)` mendaftarkan **19 handler perintah aktif** (`cmdSetLayerMode`, `cmdSetTargetProfile`, `cmdSetTriangleSpeed`..`cmdSetEntityMaterial`; konstanta legacy `cmdSetPlaying = 3u` tidak didaftarkan) ke `state.commandHistory` dengan menyimpan **`&state` sebagai `aru::ui::CommandHandler::userState`**. Oleh karena itu, **`state` wajib tetap berada di alamat memori yang stabil** setelah `initEditorWorkspace(state)` dipanggil (jangan di-`std::move` atau disalin ke lokasi baru yang menghancurkan instance lama).

### Perilaku Preview Opsi C, Dispatcher, Mutasi ECS/*Visual Behavior* & Persistensi `.arucsn`

- **Kontrol Preview Opsi C Hybrid (`startPreview()`, `pausePreview()`, `stopPreview()`):**
  - `startPreview()` dari `Editing`: menyerialisasi `state.scene` ke `state.previewSnapshotArucsn` (in-memory `.arucsn`), mereset `stepClock`, menyetel `previewState = Previewing` dan `justEnteredPreview = true`. Dari `Paused`: melanjutkan ke `Previewing`.
  - `pausePreview()`: mengubah `Previewing` → `Paused` tanpa mereset scene.
  - `stopPreview()`: mendeserialisasi `previewSnapshotArucsn` ke `Scene` sementara lalu `state.scene.swap(...)`, mempertahankan `selectedEntity` berdasarkan UID bila masih hidup, mengosongkan `previewSnapshotArucsn`, mereset drag gizmo & `stepClock`, serta kembali ke `Editing`.
- **Dispatcher Pengaturan (`setLayerMode` .. `setViewportDimension`):** Mengembalikan `{}` tanpa mendorong *no-op* bila nilai tidak berubah; selain itu mencatat transisi via `state.commandHistory.execute(...)` sehingga seluruh aksi mendukung Undo/Redo deterministik.
- **Mutasi *Visual Behavior* Undo/Redo (`cmdAddBehaviorNode = 14u` .. `cmdUpdateBehaviorNode = 18u`):**
  - `addBehaviorNode(state, kind)` menempatkan node baru tanpa tumpang tindih, menautkan `targetEntityUid` ke `selectedEntity` bila bertipe aksi, dan mencatat `BehaviorNodeSnapshotRecord`.
  - `removeBehaviorNode(state, nodeId)` menyimpan node beserta seluruh *incident edge* agar Undo memulihkan koneksi secara utuh.
  - `connectBehaviorNodes(state, fromNodeId, toNodeId)` menolak ID nol, *self-loop*, node tidak ada, edge duplikat, dan siklus (BFS), lalu mencatat `BehaviorEdgeRecord`.
  - `disconnectBehaviorNodes(state, fromNodeId, toNodeId)` menghapus edge yang ada dengan Undo/Redo.
  - `updateBehaviorNode(state, oldNode, newNode)` mengabaikan *no-op*, lalu menyimpan `BehaviorNodeEditRecord`.
  - Seluruh mutasi di atas memanggil `markSceneDirtyIfEditing()`.
- **Mutasi ECS Undo/Redo (`cmdAddEntity` .. `cmdSetEntityVisible`):**
  - `addPrimitiveEntity(state, kind)` menolak `PrimitiveMeshKind::None` (`InvalidArgument`), membuat snapshot `EntitySnapshotRecord` ber-UID stabil dengan nama unik (`Cube 1`, `Pyramid 1`, dst.), menyimpannya ke `entityUndoRecords`, lalu mengeksekusi `cmdAddEntity` (Undo menghancurkan entitas, Redo memulihkan snapshot beserta komponen & parent).
  - `deleteEntity(state, entity)` menolak entitas mati/invalid (`InvalidHandle`), menyimpan snapshot penuh ke `entityUndoRecords`, lalu mengeksekusi `cmdDeleteEntity` (Undo memulihkan entitas beserta UID & komponennya).
  - `setEntityTransform(state, entity, oldTransform, newTransform)` mengabaikan *no-op* bila transform identik, menyimpan `EntityTransformRecord` ke `transformUndoRecords`, lalu mengeksekusi `cmdSetEntityTransform`.
  - `setEntityVisible(state, entity, visible)` menolak entitas tanpa `MeshRendererComponent`/`SpriteRendererComponent` (`InvalidState`), menyimpan `EntityVisibilityRecord` ke `visibilityUndoRecords`, lalu mengeksekusi `cmdSetEntityVisible`.
- **Mutasi *Sprite Micro-Editor*, Material & Pelacakan Hot-Reload (Phase 7C):**
  - `commitSpriteStroke(state, oldWidth, oldHeight, oldPixels)` mengabaikan *no-op* bila dimensi dan seluruh piksel identik; selain itu mencatat `SpriteStrokeRecord` ke `spriteUndoRecords` dan mengeksekusi **`cmdPaintSpriteStroke = 19u`** (Undo/Redo memulihkan dimensi + piksel serta menyetel `gpuDirty = true` + menaikkan `revision`).
  - `setEntityMaterial(state, entity, oldColor, oldRimColor, oldRimPower, newColor, newRimColor, newRimPower)` memvalidasi entitas hidup dan memiliki `MeshRendererComponent`, mengabaikan *no-op*, mencatat `EntityMaterialRecord` ke `materialUndoRecords`, dan mengeksekusi **`cmdSetEntityMaterial = 20u`** (menandai `sceneDirty = true` saat di mode `Editing`).
  - `recordShaderReloadResult(state, shaderName, ok, diagnostic)` memperbarui entri yang cocok di `state.shaderStatuses`, menyetel `status` ke `"OK"`/`"ERR"`, menyimpan cuplikan diagnostik tersanitasi (maks. `120` karakter), menaikkan `reloadCount` saat sukses, serta mencatat log `[Shader]` ke `consoleLogs`.
- **Persistensi Scene (`saveActiveScene()` / `loadActiveScene()`):**
  - Memakai `pathOverride` bila tidak kosong (sekaligus memperbarui `state.activeScenePath` bila berhasil), atau `state.activeScenePath` (`"scene_default.arucsn"` default). `saveActiveScene()` mereset `sceneDirty = false` bila berhasil.
  - `loadActiveScene()` membaca ke `Scene` sementara terlebih dahulu (*transactional*), lalu `state.scene.swap(loadedScene)`, membersihkan riwayat undo & state drag gizmo, mereset `previewState` ke `Editing`, menyetel `sceneDirty = false`, dan memilih entitas default (`Pyramid3D` bila ada atau entitas pertama).

### Tata Letak Workspace & Menu (`buildEditorWorkspace()`)

`buildEditorWorkspace()` merangkai ke-9 builder modular pada partisi `aru.editor:Panels`:

1. **Menu Bar (Row 1, `MainMenuBar`, `28px`):**
   - `File`: **`New Scene`**, **`Save Scene (.arucsn)`**, **`Open Scene (.arucsn)`**, `Reset Layout`, `Exit` (`Ctrl+Q` → `requestExit = true`).
   - `Edit`: `Undo` (`Ctrl+Z`), `Redo` (`Ctrl+Y`), `Toggle Theme`.
   - `Scene`: **`Play Scene (Window)`** (`requestLaunchRuntime = true`), **`Preview / Pause`** (`Space`), **`Stop Preview`**, `Toggle Grid`, `Toggle Gizmo`, `Switch 3D / 2D`, `Reset Camera`.
   - `Assets`: **`Reload Shaders`** (`result.requestReloadShaders = true`).
   - `Project`: `Profile: Portable`, `Profile: Dedicated Vulkan`.
   - `Window`: `Creator Mode`, `Builder Mode`, `Systems Mode`.
   - `Help`: `About Arunimesta` (`Phase 7C`).
2. **Grouped Toolbar (Row 2, `TopBar`, `36px`):** `Creator | Builder | Systems`, `Portable | Vulkan` (default via `profilePlacement`), **`Sel | Mov | Rot | Scl`**, **`Play Scene`** / **`Stop Game`**, **`Preview | Pause | Stop`**, `Undo | Redo`, opsional `Theme` & `Auto / 60Hz / Uncapped` (bila toggle `TopBar` diaktifkan), serta tombol ikon gear **`Settings`** di kanan untuk membuka/menutup popover pengaturan.
3. **Middle Area:**
   - **Panel Kiri:**
     - Pada mode `Creator` (`Objects / Scene`) dan `Builder` (`Hierarchy`): baris tombol **`+Cube` | `+Pyr` | `+Sph` | `Del`** di atas `SceneSearch`, daftar entitas live dari `state.scene.entities()` (klik untuk memilih `state.selectedEntity`, tombol `[o]`/`[-]` untuk `setEntityVisible()`), dan footer `Entities: <n>`.
     - Pada mode `Systems` (`Passes & Resources`): daftar 5 pass live `state.renderGraph` dengan status `[ON]`/`[OFF]`, filter `"Search passes..."`, dan toggle `setPassEnabled()`.
   - **Viewport Column:** `ViewportHeader` (`26px`, switcher **`3D | 2D`** + `[EDIT|PREVIEW|PAUSED] <sceneName>[*]` + status kamera/grid/gizmo/sprites) + `MainViewport` `viewportSlot`.
   - **Panel Kanan (`Properties`):** tab **`Inspector | Overrides`**.
     - `Inspector`: nama & UID entitas terpilih, toggle `Visible`, `State & Playback` (`State`, toggle `Preview`), `Transform` (`Pos X/Y/Z`, `Rot Y`, `Scale` → `setEntityTransform()`), label `Mesh: <kind>`, seksi **`Material`** (6 swatch warna: `White`/`Cyan`/`Gold`/`Coral`/`Green`/`Slate` + slider `Rim Power` `0.5..8.0` → `setEntityMaterial()` Undo/Redo), slider `Intensity` untuk `LightComponent`, seksi **`Behavior Node`** (bila node dipilih: `Enabled`, tombol toggle **`Mode: Hold` / `Mode: Press`** untuk beralih antara `OnKeyHeld` & `OnKeyPressed` dan siklus `Key:` `Space`/`W`/`A`/`S`/`D` untuk trigger tombol, `Target` + `Bind Selected`, & `Param A` → dicatat via `updateBehaviorNode()` Undo/Redo), kontrol `Camera3D`/`Gizmo`/`Grid` (`Mode3D`) atau `Sprites` `1..1024` & `Camera2D Zoom` (`Mode2D`), plus `Graphics Pass` di mode `Systems`.
     - `Overrides`: menampilkan `Active Profile`, `Viewport Mode`, `Wireframe Override`, **`Scene: <activeScenePath>`**, **`Hidden Entities: <n>`**, `Viewport Grid`, dan `Viewport Gizmo`.
4. **Bottom Dock:** tab kontekstual `Creator` (**`Visual Behavior`** dengan action bar `Preview | Pause | Stop | +Tick | +Hold | +Press | +Rot | +Mov | +Clr | +Vis | Link | Unlink | Del` — **`+Hold`** menambah `OnKeyHeld` dan **`+Press`** menambah `OnKeyPressed` — + `BehaviorCanvas` live ber-header gradien `GradientRoundedRect`, ikon `UiIconId`, & `subtitle`, `Assets`, **`Sprite Micro-Editor`** dengan tombol ukuran `8x8` / `16x16` / `32x32`, tool `Brush` / `Erase` / `MirrorX` / `Fill` / `Clear`, toggle `Use 2D`, `Export PNG` → `requestExportSpritePng`, kanvas `pixelCanvas()` memakai `customSpriteTextureId`, dan palet 12 warna), `Builder` (`Console / Logs`, **`Shaders`** dengan tombol `Reload Shaders` → `requestReloadShaders`, toggle `Auto-Watch`, dan daftar status 5 shader, `Assets`), dan `Systems` (`Render Graph`, `Memory Budget`).
5. **Status Bar (`24px`):** `Mode`, `Profile`, `Hint`, `FPS`, `GPU Draws` (`stats.gpuDrawCalls`), `UI Prims` (`stats.drawCommands`), dan `ValErr`.
6. **Settings Popover (`buildSettingsPopover()`):** Dibangun terakhir sebagai overlay melayang (`beginOverlayPanel` / `endOverlayPanel`) dengan `SoftShadow`, memuat `buildEditorSettingsSection()` (**`Refresh Rate`** `Auto / 60Hz / Uncapped`, **`Theme`** `Dark / Wireframe`, **`Target Profile`** dropdown `Portable / Vulkan`, serta toggle **`Show Refresh in TopBar`** & **`Show Theme in TopBar`**), dan ditutup otomatis via `shouldCloseOverlay()` saat klik di luar area maupun tombol `Escape`.

---

## 6. `aru.editor:Panels` *(Modular Layout, Themes, Palette & Overlays)*

Sumber: [engine/modules/editor/panels.cppm](../../engine/modules/editor/panels.cppm) · Implementasi: [engine/sources/editor/panels.cpp](../../engine/sources/editor/panels.cpp) · Namespace: `aru::editor`

Antarmuka deklaratif **5 helper preset/kamera/notifikasi + 13 fungsi builder panel/overlay**:

```cpp
[[nodiscard]] aru::ui::ThemeTokens themeTokensForPreset(EditorThemePreset preset) noexcept;
void applyLayoutPreset(EditorWorkspaceState& state, EditorLayoutPreset preset) noexcept;
void applyThemePreset(EditorWorkspaceState& state, EditorThemePreset preset);
void focusCameraOnSelectedEntity(EditorWorkspaceState& state) noexcept;
void pushEditorToast(EditorWorkspaceState& state, std::string message, bool isError = false);

void buildMainMenuBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
void buildTopBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
void buildEditorSettingsSection(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
void buildSettingsPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
void buildMaterialColorPickerPopover(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
void buildCommandPaletteOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, EditorBuildResult& result);
void buildGraphContextMenuOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
void buildToastOverlay(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state);
void buildLeftPanel(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    aru::ui::SizeSpec           widthOverride  = aru::ui::SizeSpec::fit(),
    aru::ui::SizeSpec           heightOverride = aru::ui::SizeSpec::fill(),
    bool                        useOverrides   = false
);
void buildViewportPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, uint64_t viewportTextureId, EditorBuildResult& result);
void buildInspectorPanel(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    aru::ui::SizeSpec           widthOverride  = aru::ui::SizeSpec::fit(),
    aru::ui::SizeSpec           heightOverride = aru::ui::SizeSpec::fill(),
    bool                        useOverrides   = false
);
void buildBottomDockPanel(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats, uint64_t customSpriteTextureId, EditorBuildResult& result);
void buildStatusBar(aru::ui::handle::UiContext& ui, EditorWorkspaceState& state, const EditorFrameStats& stats);
```

- **Preset Layout (`EditorLayoutPreset`):** `Classic`, `Wide`, `Focus`, dan `Node Studio` (via menu `Window`, dropdown `LayoutPresetDropdown` di `Settings`, chip cycle di `ViewportHeader`, dan Command Palette).
- **Preset Tema (`EditorThemePreset`) & Cross-Fade:** `Obsidian Slate` (default), `Graphite Pro`, `Light Studio`, dan `Wireframe` (via `ThemePresetDropdown` di `Settings` dan Command Palette). Ketika `uiAnimationsEnabled == true`, transisi tema di-cross-fade mulus lewat `aru::ui::lerpThemeTokens()`.
- **Animasi Default OFF:** `EditorWorkspaceState::uiAnimationsEnabled` bernilai **`false`** secara default; diaktifkan lewat toggle **`"UI Animations"`** di `Editor Settings` atau Command Palette.
- **Command Palette (`Ctrl+K`):** Dibuka via `Ctrl+K`, tombol **`Search (Ctrl+K)`** di `TopBar`, maupun `Edit -> Command Palette`, menyediakan 24 perintah (layout, tema, mode, scene/viewport, shader reload, animasi, settings) dengan pencarian substring & subsequence *case-insensitive*, navigasi `Up`/`Down`, eksekusi `Enter`, dan penutupan `Escape` / klik luar.
- **Direct-Wiring Visual Behavior & Context Menu:** Tarik kabel langsung dari port `Output` node ke node target (dengan preview Bezier aktif), klik-kanan port `Output`/`Input` untuk memutus link seketika, klik-kanan canvas/node untuk `GraphContextMenu` (tambah node di kursor, `Fit View`, enable/disable, bind entity, unlink, delete), double-click trigger untuk toggle `Hold <-> Press`, double-click canvas kosong / tombol `Fit` untuk reset view.
- **UX Praktis Seluruh Aplikasi:** Shortcut global (`Q/W/E/R`, `F` Focus Camera, `G` Grid, `Space` Preview/Pause, `Delete` node/entitas, `Ctrl+N`/`Ctrl+O`/`Ctrl+S`) memakai `!ui.wantsTextInput()` agar tidak terblokir fokus tombol/viewport. Double-click entitas di Outliner atau tombol kamera di `SelectedCard` mengarahkan kamera ke entitas; `Transform` memiliki tombol `Reset Transform`; `Inspector` memprioritaskan `Behavior Node` saat sedang dipilih dan menyembunyikan duplikat toggle `Grid`/`Gizmo` bila `ViewportHeader` tampil; `Sprite Micro-Editor` mendukung klik-kanan hapus instan dan readout koordinat `(x, y)` hover.
- **Color Picker Popover & Toast Overlay:** `MaterialColorPickerPopover` menyediakan preview live + slider RGB + 6 preset swatch (transisi FLIP dari `BaseColorSwatch` saat animasi aktif). `buildToastOverlay()` menumpuk maks 3 notifikasi non-blocking (`blocksInput = false`) di kanan bawah di atas `StatusBar` dengan auto-expiry kembali ke `Idle`.

---

## 7. Contoh Penggunaan *Headless* C++23

```cpp
#include <cstdint>
#include <utility>

import aru.editor;
import aru.engine;
import aru.ui;
import aru.core;

int main() {
    aru::editor::EditorWorkspaceState state{};
    if (!aru::editor::initEditorWorkspace(state).has_value()) {
        return 1;
    }

    const size_t initialCount = state.scene.entityCount();
    if (!aru::editor::addPrimitiveEntity(state, aru::engine::PrimitiveMeshKind::Cube).has_value()) {
        return 1;
    }

    const bool added  = (state.scene.entityCount() == initialCount + 1u);
    const bool undone = state.commandHistory.undo().value_or(false);
    const bool redone = state.commandHistory.redo().value_or(false);

    return (added && undone && redone && state.scene.entityCount() == initialCount + 1u) ? 0 : 1;
}
```

---

## 8. Ringkasan Executable `apps/editor` (`aru_editor.exe`)

Sumber (pemisahan tegas `headers/` | `sources/`): [apps/editor/sources/main.cpp](../../apps/editor/sources/main.cpp), [apps/editor/headers/process_launcher.hpp](../../apps/editor/headers/process_launcher.hpp), [apps/editor/headers/shader_compiler.hpp](../../apps/editor/headers/shader_compiler.hpp), [apps/editor/headers/png_exporter.hpp](../../apps/editor/headers/png_exporter.hpp), [apps/editor/headers/font_ttf.hpp](../../apps/editor/headers/font_ttf.hpp), [apps/editor/headers/font8x16.hpp](../../apps/editor/headers/font8x16.hpp), [apps/editor/sources/stb_truetype_impl.cpp](../../apps/editor/sources/stb_truetype_impl.cpp), [apps/editor/sources/stb_image_write_impl.cpp](../../apps/editor/sources/stb_image_write_impl.cpp), [apps/editor/CMakeLists.txt](../../apps/editor/CMakeLists.txt) · Target CMake: **`aru_editor`** (bergantung pada `aru_shaders` dan `aru_sandbox`, definisi `ARU_SHADERS_DIR`, `ARU_SHADERS_SOURCE_DIR`, `ARU_SLANGC_EXECUTABLE`, `ARU_ASSETS_DIR`, & `ARU_RUNTIME_EXECUTABLE`, link `PRIVATE aru_editor_lib aru_ui aru_core`).

- **Peluncur Proses Runtime (`RuntimeProcessLauncher`):** Header [apps/editor/headers/process_launcher.hpp](../../apps/editor/headers/process_launcher.hpp) meluncurkan **`aru_sandbox.exe --scene "<path.arucsn>"`** (Win32 `CreateProcessW`, polling `WaitForSingleObject(..., 0u)`, stop via `TerminateProcess`) ketika `built.requestLaunchRuntime == true` — terlebih dahulu menyimpan `workspace.scene` ke **`%TEMP%\aru_editor_play.arucsn`** (fallback `aru_editor_play.arucsn`). Saat `built.requestStopRuntime == true`, proses dihentikan dan file sementara dihapus.
- **Kompiler Hot-Reload Shader (`shader_compiler.hpp`):** Header [apps/editor/headers/shader_compiler.hpp](../../apps/editor/headers/shader_compiler.hpp) menyediakan `queryFileTimestamp()` (`GetFileAttributesExW`) dan `compileSlangShader()` (`CreateProcessW` memanggil `slangc -target spirv -profile spirv_1_6 -emit-spirv-directly -fvk-use-entrypoint-name` + pipe capture diagnostik → `aru::engine::AssetRegistry::loadSync()` → verifikasi magic SPIR-V `0x07230203u`). Ketika `built.requestReloadShaders == true` atau saat `workspace.autoWatchShaders == true` (polling setiap **`0.5s`**), `reloadEditorShaders()` mengganti pipeline aman via `Renderer3D::reloadPipelines()`, `SpriteBatch::reloadPipeline()`, dan `deferDestroyPipeline()` (`TimelineSemaphore`) lalu mencatat hasil lewat `recordShaderReloadResult()`.
- **Ekspor PNG Terisolasi (`png_exporter.hpp` & `stb_image_write_impl.cpp`):** Header [apps/editor/headers/png_exporter.hpp](../../apps/editor/headers/png_exporter.hpp) mendeklarasikan `writeRgba8PngFile()`, diimplementasikan oleh [apps/editor/sources/stb_image_write_impl.cpp](../../apps/editor/sources/stb_image_write_impl.cpp) (`-w`/`/w`, **0 byte** di luar `aru_editor`). Dipicu oleh `built.requestExportSpritePng == true` untuk menulis `workspace.spriteExportPath`.
- **Tipografi 3 Skala `EditorFontSet` (`stb_truetype` `.ttf` & Fallback `font8x16.hpp`):** `loadEditorFontSet()` memuat 3 atlas RGBA8 `512×512` 2×2 oversampled (`Body`, `Heading`, `MonoSmall`) ke 3 slot bindless GPU (`fontAtlases[3]` / `fontBindlessIndices[3]`), sementara `stb_truetype_impl.cpp` terisolasi `-w`/`/w` dengan fallback bitmap `128×96`. **0 byte `stb_truetype`** maupun **`stb_image_write`** di luar `aru_editor`.
- **Ikon Jendela & Taskbar:** `applyEditorWindowIcon()` mendekode `assets/icon.png` menjadi piksel RGBA8 lalu memanggil `window.setIconRgba8(...)` (validasi overflow-safe & *box-downsample* maks `64×64`).
- **Global Keyboard Shortcuts:** Ditangani terpusat di [apps/editor/sources/main.cpp](../../apps/editor/sources/main.cpp) — `Ctrl+Z` (Undo), `Ctrl+Y`/`Ctrl+Shift+Z` (Redo), `Ctrl+S` (Save Scene), `F5` (toggle `Play Scene` / `Stop Game`), `Q`/`W`/`E`/`R` (tool `Select`/`Move`/`Rotate`/`Scale` saat `Editing` & `!ui.focusedId().isValid()`), dan `Delete` (hapus entitas terpilih saat `Editing` & `!ui.focusedId().isValid()`).
- **Simulasi `Preview` Berbasis `FixedStepClock` & `BehaviorGraph` (`stepBehaviorSimulation`):** Di mode `Editing` dan `Paused`, viewport **beku** (0 evaluasi node perilaku) dan `previewInputLatch.clear()` dijalankan. Hanya saat `workspace.previewState == PreviewState::Previewing`, `stepBehaviorSimulation()` memanggil `previewInputLatch.latchFromInputState(ui.input())` setiap frame (termasuk frame `0` sub-step pada >60 Hz), memajukan `workspace.stepClock`, lalu pada tiap sub-step memanggil `aru::engine::evaluateBehaviorStep()` diikuti `justEnteredPreview = false` dan `previewInputLatch.clearPressed()` agar *edge* `OnKeyPressed` dikonsumsi tepat satu kali.
- **Pipeline 2-Pass Berbasis `RenderGraph` & ECS Live:**
  1. **Pass 1 (*Offscreen Viewport*):**
     - `Mode3D`: `Scene3DPass` merender semua entitas `MeshRendererComponent` visible dari `workspace.scene` memakai `workspace.scene.worldMatrix(entity)` dan `LightComponent` aktif pertama; `Grid3DPass` merender *infinite 3D floor grid*; `Gizmo3DPass` merender gizmo dunia di `worldPosition(workspace.selectedEntity)` dengan `highlightedAxis = draggingGizmoAxis != 0 ? draggingGizmoAxis : hoveredGizmoAxis` serta *corner orientation triad*.
     - `Mode2D`: `Sprite2DPass` merender semua entitas `SpriteRendererComponent` visible (termasuk `HeroSprite` memakai `assets/icon.png` atau checkerboard fallback) lalu menambahkan sprite pengisi hingga `workspace.spriteCountTarget` (`1..1024`) dalam **1 GPU draw call**.
  2. **Pass 2 (`UiComposite`):** merender `UiDrawCommand` (`ui.spv` SDF + bindless) ke swapchain (2 *frames-in-flight* + `TimelineSemaphore`).
- **Kontrol Viewport Interaktif (`built.viewport.hovered == true`):**
  - **Left-click (`Mode3D`):** jika cursor mengenai panah gizmo X/Y/Z (`hitTestGizmoAxis()`), memulai sesi drag sumbu dan menyimpan `gizmoDragStartTransform` + `gizmoDragStartParam`; bila tidak, memanggil `pickEntity3D()` untuk memilih entitas terdekat.
  - **Left-drag gizmo (`Mode3D`, tool `Sel`/`Mov`/`Rot`/`Scl`):** memproyeksikan sinar lewat `projectRayOntoAxis()` — `Sel`/`Mov` menggeser `position` sepanjang sumbu, `Rot` memutar `rotationEuler` (`deltaS * 1.5f`), `Scl` menskalakan `scale` (clamp `>= 0.1f`). Saat tombol kiri dilepas (`leftReleased`), **satu transaksi Undo** dicatat lewat `setEntityTransform()`.
  - **Left-click (`Mode2D`):** memilih entitas sprite teratas via `pickEntity2D()`.
  - **Right-drag:** Orbit kamera 3D (`camera3D.orbit(...)`) / Pan kamera 2D (`camera2D.panByScreenDelta(...)`).
  - **Middle-drag:** Pan kamera 3D (`camera3D.pan(...)`) / Pan kamera 2D (`camera2D.panByScreenDelta(...)`).
  - **Scroll wheel:** Zoom kamera 3D (`0.90f`/`1.11f`) / Zoom menuju kursor 2D (`camera2D.zoomAt(...)`).
- **Judul Window & Kebijakan Refresh:** `"Arunimesta Editor — Phase 7C"` (`1280×720`), mendukung `Auto` (`waitEvents(250u)` saat `ui.refreshHint() == Idle` dan tidak sedang `Previewing` maupun menyeret gizmo; `requestContinuousRefresh()` aktif saat `previewState == Previewing` atau `draggingGizmoAxis != 0u`), `PowerSaver` (~60 Hz), dan `Uncapped`.
- **Mode Verifikasi `--smoke`:** Membuka window tersembunyi `640×360`, merender **21 frame** lintas mode `Creator`/`Builder`/`Systems`, `Mode3D`/`Mode2D`, + 1× `swapchain.recreate()`, sekaligus menguji **mutasi ECS + Undo/Redo**, **`pickEntity3D()`**, **siklus `startPreview()` → `pausePreview()` → `stopPreview()` auto-restore**, **validasi & Undo/Redo `BehaviorGraph`**, **round-trip `.arucsn`**, **`SpritePixelCanvas` + `commitSpriteStroke()` Undo/Redo + GPU upload + ekspor PNG**, **`setEntityMaterial()` Undo/Redo**, serta **live shader hot-reload `mesh3d.slang` & `sprite2d.slang`** diikuti `collectDeferredDestructions()`. Ringkasan log terverifikasi: **`spriteExportOk=true, meshReloads=1, spriteReloads=1, entities=6, behaviorNodes=7, behaviorEdges=4, spriteCountTarget=1024, frames=21, totalDrawCalls=7, wireframeSupported=true, pendingDestructions=0`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks**.

---

## 9. Status Verifikasi

- **Unit test *headless* ([tests/editor_tests.cpp](../../tests/editor_tests.cpp), `aru_editor_tests`):** **16/16 PASS** tanpa window maupun GPU (mencakup Phase 7A–7C, `SettingsPopover`, 4 layout presets, `LayoutPresetDropdown` Z-order/click-through, `MaterialColorPickerPopover` Undo/Redo, UI-4 BottomDock, UI-5 default-OFF `"UI Animations"` & toast auto-expiry, UI-6 Command Palette `Ctrl+K` & preset tema/cross-fade, serta UX drag-to-wire, port right-click unlink, `GraphContextMenu`, `focusCameraOnSelectedEntity()`, dan `Search (Ctrl+K)` TopBar).
- **Smoke test runtime (`aru_editor.exe --smoke`):** Exit code **`0`**, **`dimension=3D, font=TTF, hasIconTexture=true, spriteExportOk=true, meshReloads=1, spriteReloads=1, entities=6, behaviorNodes=7, behaviorEdges=4, spriteCountTarget=1024, frames=21, totalDrawCalls=7, wireframeSupported=true, pendingDestructions=0`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`, `pendingDestructions=0`).
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada `EditorWorkspaceState`, `EditorFrameStats`, `EditorGraphNode`, dan `EditorBuildResult`.

---

## 10. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Blueprint Alur Aplikasi](../app-flow.md) — Alur resmi Opsi 1 *Flow-First* + Opsi C *Hybrid*
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Cetak biru Opsi A & wireframe 3 mode
- [Referensi API Engine](engine.md) — Dokumentasi lengkap `aru.engine` (`StepApp`, `Scene`, `ARUCSN 1`, `AssetRegistry`)
- [Referensi API Renderer](renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`, `Ray3D`, `highlightedAxis`)
- [Referensi API UI](ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*)
- [Referensi API Graphics](graphics.md) — `aru.core:graphics.Image`, `Sampler`, *depth buffer*, & bindless textures
- [Referensi API Windowing](windowing.md) — `EventType::TextInput` & `handle::Context::waitEvents()`
- [Panduan Build](../building.md) — Opsi `ARU_BUILD_EDITOR`, `ARU_ASSETS_DIR`, target `aru_editor_lib`/`aru_editor`, & 6 shader Slang
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 7A & rencana Phase 7B–7D
