# Referensi API Editor — `aru.editor` & `apps/editor` (`aru_editor.exe`)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.editor`** beserta ringkasan executable shell **`apps/editor` (`aru_editor.exe`)**. Seluruh deklarasi, nilai default, struct, enum, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 5C–7A**.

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
| `aru.editor` | [engine/modules/editor/lib.cppm](../../engine/modules/editor/lib.cppm) | — (*facade*) | Me-re-export `:Types`, `:ViewportInteraction`, dan `:Workspace` |
| `aru.editor:Types` | [types.cppm](../../engine/modules/editor/types.cppm) | — (*interface-only*) | `EditorLayerMode`, `TargetBuildProfile`, `ViewportDimension`, `EditorFrameStats`, `EditorGraphNode`, `cmdSetLayerMode`..`cmdSetEntityVisible`, record undo ECS (`EntityTransformRecord`, `EntityVisibilityRecord`, `EntitySnapshotRecord`), `EditorWorkspaceState` |
| `aru.editor:ViewportInteraction` | [viewport_interaction.cppm](../../engine/modules/editor/viewport_interaction.cppm) | [viewport_interaction.cpp](../../engine/sources/editor/viewport_interaction.cpp) | `GizmoAxis`, `gizmoAxisDirection()`, `pickEntity3D()`, `pickEntity2D()`, `hitTestGizmoAxis()`, `projectRayOntoAxis()` |
| `aru.editor:Workspace` | [workspace.cppm](../../engine/modules/editor/workspace.cppm) | [workspace.cpp](../../engine/sources/editor/workspace.cpp) | `EditorBuildResult`, `initEditorWorkspace()`, `setLayerMode()`..`setViewportDimension()`, `addPrimitiveEntity()`, `deleteEntity()`, `setEntityTransform()`, `setEntityVisible()`, `saveActiveScene()`, `loadActiveScene()`, `buildEditorWorkspace()` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Renderer["aru.renderer"]
    Engine["aru.engine"]
    Ui["aru.ui"]
    Types[":Types"]
    Viewport[":ViewportInteraction"]
    Workspace[":Workspace"]

    Core --> Types
    Renderer --> Types
    Engine --> Types
    Ui --> Types
    Core --> Viewport
    Renderer --> Viewport
    Engine --> Viewport
    Core --> Workspace
    Renderer --> Workspace
    Engine --> Workspace
    Ui --> Workspace
    Types --> Workspace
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

Sumber: [engine/modules/editor/types.cppm](../../engine/modules/editor/types.cppm) · Namespace: `aru::editor` · Impor internal: `aru.core`, `aru.renderer`, `aru.engine`, `aru.ui`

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
```

- `editorLayerModeName()` mengembalikan `"Creator"`, `"Builder"`, `"Systems"`, atau `"Unknown"`.
- `targetBuildProfileName()` mengembalikan `"Portable"`, `"Vulkan"`, atau `"Unknown"`.
- `viewportDimensionName()` mengembalikan `"3D"`, `"2D"`, atau `"Unknown"`.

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

### ID Perintah (`aru::ui::CommandTypeId`) & Record Undo ECS

```cpp
inline constexpr aru::ui::CommandTypeId cmdSetLayerMode         = 1u;
inline constexpr aru::ui::CommandTypeId cmdSetTargetProfile     = 2u;
inline constexpr aru::ui::CommandTypeId cmdSetPlaying           = 3u;
inline constexpr aru::ui::CommandTypeId cmdSetTriangleSpeed     = 4u;
inline constexpr aru::ui::CommandTypeId cmdSetTriangleScale     = 5u;
inline constexpr aru::ui::CommandTypeId cmdSetDarkTheme         = 6u;
inline constexpr aru::ui::CommandTypeId cmdSetWireframe         = 7u;
inline constexpr aru::ui::CommandTypeId cmdSetPassEnabled       = 8u;
inline constexpr aru::ui::CommandTypeId cmdSetViewportDimension = 9u;
inline constexpr aru::ui::CommandTypeId cmdAddEntity            = 10u;
inline constexpr aru::ui::CommandTypeId cmdDeleteEntity         = 11u;
inline constexpr aru::ui::CommandTypeId cmdSetEntityTransform   = 12u;
inline constexpr aru::ui::CommandTypeId cmdSetEntityVisible     = 13u;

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
```

### `EditorWorkspaceState`

```cpp
struct EditorWorkspaceState {
    EditorLayerMode                     layerMode{EditorLayerMode::Creator};
    TargetBuildProfile                  targetProfile{TargetBuildProfile::Portable};
    ViewportDimension                   viewportDimension{ViewportDimension::Mode3D};
    bool                                darkTheme{true};
    bool                                playing{true};
    bool                                wireframePipeline{false};
    bool                                gridEnabled{true};
    bool                                gizmoEnabled{true};
    bool                                hasIconTexture{false};
    bool                                secPlaybackOpen{true};
    bool                                secTransformOpen{true};
    bool                                secGraphicsOpen{true};
    float                               triangleSpeed{1.0f};
    float                               triangleScale{1.0f};
    float                               leftSplitRatio{0.22f};
    float                               rightSplitRatio{0.76f};
    float                               bottomSplitRatio{0.68f};
    uint32_t                            selectedPassIndex{0u};
    uint32_t                            spriteCountTarget{64u};
    uint32_t                            bottomTabIndex{0u};
    uint32_t                            inspectorTabIndex{0u};
    uint32_t                            activeTransformTool{0u};
    uint32_t                            hoveredGizmoAxis{0u};
    uint32_t                            draggingGizmoAxis{0u};
    float                               gizmoDragStartParam{0.0f};
    aru::engine::TransformComponent     gizmoDragStartTransform{};
    aru::engine::Scene                  scene{};
    aru::engine::EntityId               selectedEntity{};
    std::string                         sceneName{"Default Showcase"};
    std::string                         activeScenePath{"scene_default.arucsn"};
    aru::engine::FixedStepClock         stepClock{};
    std::vector<EntityTransformRecord>  transformUndoRecords{};
    std::vector<EntityVisibilityRecord> visibilityUndoRecords{};
    std::vector<EntitySnapshotRecord>   entityUndoRecords{};
    std::string                         sceneSearchFilter{};
    aru::renderer::RenderGraph          renderGraph{};
    aru::render3d::Camera3D             camera3D{};
    aru::render2d::Camera2D             camera2D{};
    aru::renderer::RenderPassId         scene3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId         grid3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId         gizmo3dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId         sprite2dPassId{aru::renderer::invalidRenderPassId};
    aru::renderer::RenderPassId         uiPassId{aru::renderer::invalidRenderPassId};
    std::vector<EditorGraphNode>        behaviorNodes{};
    std::vector<EditorGraphNode>        renderGraphNodes{};
    aru::ui::CommandHistory             commandHistory{128u};
    std::vector<std::string>            consoleLogs{};
};
```

- **Migrasi ECS Phase 7A:** Array statis `itemVisible` dan `selectedItemIndex` telah digantikan oleh `aru::engine::Scene scene`, `aru::engine::EntityId selectedEntity`, `sceneName`, `activeScenePath`, `stepClock` (`aru::engine::FixedStepClock`), serta 3 arena record undo (`transformUndoRecords`, `visibilityUndoRecords`, `entityUndoRecords`) yang dirujuk oleh payload indeks ringan di `CommandHistory` berbasis UID stabil (`entityUid`).
- **State Interaksi Gizmo:** `hoveredGizmoAxis`, `draggingGizmoAxis`, `gizmoDragStartParam`, dan `gizmoDragStartTransform` menyimpan status *hover/drag* sumbu `0 = None, 1 = X, 2 = Y, 3 = Z`.
- `viewportDimension` bernilai default **`ViewportDimension::Mode3D`**.
- `darkTheme` bernilai default **`true`** (**Arunimesta Dark Theme** `darkDefaultTheme()` selaras [assets/UI.jpeg](../../assets/UI.jpeg) & [assets/icon.png](../../assets/icon.png)).
- `renderGraph` menyimpan **5 pass aktif** (`Scene3DPass`, `Grid3DPass`, `Gizmo3DPass`, `Sprite2DPass`, `UiComposite`); `gridEnabled`/`gizmoEnabled` disinkronkan dua arah terhadap `grid3dPassId` dan `gizmo3dPassId`.
- `consoleLogs` dibatasi hingga `64` entri terbaru; `commandHistory` memakai kedalaman default `128u`.

---

## 3. `aru.editor:ViewportInteraction` *(Phase 7A)*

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

## 4. `aru.editor:Workspace`

Sumber: [engine/modules/editor/workspace.cppm](../../engine/modules/editor/workspace.cppm) · Implementasi: [engine/sources/editor/workspace.cpp](../../engine/sources/editor/workspace.cpp) · Namespace: `aru::editor`

### `EditorBuildResult`

```cpp
struct EditorBuildResult {
    aru::ui::ViewportSlotResult viewport{};
    bool                        themeChanged{false};
    bool                        requestExit{false};
};
```

### Fungsi Inisialisasi, Dispatcher & Persistensi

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
[[nodiscard]] aru::base::Result<void> setViewportDimension(EditorWorkspaceState& state, ViewportDimension dimension);
[[nodiscard]] aru::base::Result<void> addPrimitiveEntity(EditorWorkspaceState& state, aru::engine::PrimitiveMeshKind kind);
[[nodiscard]] aru::base::Result<void> deleteEntity(EditorWorkspaceState& state, aru::engine::EntityId entity);
[[nodiscard]] aru::base::Result<void> setEntityTransform(
    EditorWorkspaceState&                  state,
    aru::engine::EntityId                  entity,
    const aru::engine::TransformComponent& oldTransform,
    const aru::engine::TransformComponent& newTransform
);
[[nodiscard]] aru::base::Result<void> setEntityVisible(EditorWorkspaceState& state, aru::engine::EntityId entity, bool visible);
[[nodiscard]] aru::base::Result<void> saveActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});
[[nodiscard]] aru::base::Result<void> loadActiveScene(EditorWorkspaceState& state, std::string_view pathOverride = {});

EditorBuildResult buildEditorWorkspace(
    aru::ui::handle::UiContext& ui,
    EditorWorkspaceState&       state,
    uint64_t                    viewportTextureId,
    const EditorFrameStats&     stats
);
```

### Kontrak Lifetime `initEditorWorkspace()` (PENTING)

> **Alamat Stabil Wajib:** `initEditorWorkspace(EditorWorkspaceState& state)` mendaftarkan ke-13 handler perintah (`cmdSetLayerMode` .. `cmdSetEntityVisible`) ke `state.commandHistory` dengan menyimpan **`&state` sebagai `aru::ui::CommandHandler::userState`**. Oleh karena itu, **`state` wajib tetap berada di alamat memori yang stabil** setelah `initEditorWorkspace(state)` dipanggil (jangan di-`std::move` atau disalin ke lokasi baru yang menghancurkan instance lama).

### Perilaku Dispatcher, Mutasi ECS & Persistensi `.arucsn`

- **Dispatcher Pengaturan (`setLayerMode` .. `setViewportDimension`):** Mengembalikan `{}` tanpa mendorong *no-op* bila nilai tidak berubah; selain itu mencatat transisi via `state.commandHistory.execute(...)` sehingga seluruh aksi mendukung Undo/Redo deterministik.
- **Mutasi ECS Undo/Redo (`cmdAddEntity` .. `cmdSetEntityVisible`):**
  - `addPrimitiveEntity(state, kind)` menolak `PrimitiveMeshKind::None` (`InvalidArgument`), membuat snapshot `EntitySnapshotRecord` ber-UID stabil dengan nama unik (`Cube 1`, `Pyramid 1`, dst.), menyimpannya ke `entityUndoRecords`, lalu mengeksekusi `cmdAddEntity` (Undo menghancurkan entitas, Redo memulihkan snapshot beserta komponen & parent).
  - `deleteEntity(state, entity)` menolak entitas mati/invalid (`InvalidHandle`), menyimpan snapshot penuh ke `entityUndoRecords`, lalu mengeksekusi `cmdDeleteEntity` (Undo memulihkan entitas beserta UID & komponennya).
  - `setEntityTransform(state, entity, oldTransform, newTransform)` mengabaikan *no-op* bila transform identik, menyimpan `EntityTransformRecord` ke `transformUndoRecords`, lalu mengeksekusi `cmdSetEntityTransform`.
  - `setEntityVisible(state, entity, visible)` menolak entitas tanpa `MeshRendererComponent`/`SpriteRendererComponent` (`InvalidState`), menyimpan `EntityVisibilityRecord` ke `visibilityUndoRecords`, lalu mengeksekusi `cmdSetEntityVisible`.
- **Persistensi Scene (`saveActiveScene()` / `loadActiveScene()`):**
  - Memakai `pathOverride` bila tidak kosong (sekaligus memperbarui `state.activeScenePath` bila berhasil), atau `state.activeScenePath` (`"scene_default.arucsn"` default).
  - `loadActiveScene()` membaca ke `Scene` sementara terlebih dahulu (*transactional*), lalu `state.scene.swap(loadedScene)`, membersihkan riwayat undo & state drag gizmo, dan memilih entitas default (`Pyramid3D` bila ada atau entitas pertama).

### Tata Letak Workspace & Menu (`buildEditorWorkspace()`)

1. **Menu Bar (Row 1, `MainMenuBar`, `28px`):**
   - `File`: **`New Scene`**, **`Save Scene (.arucsn)`**, **`Open Scene (.arucsn)`**, `Reset Layout`, `Exit` (`Ctrl+Q` → `requestExit = true`).
   - `Edit`: `Undo` (`Ctrl+Z`), `Redo` (`Ctrl+Y`), `Toggle Theme`.
   - `Scene`: `Play / Pause` (`Space`), `Toggle Grid`, `Toggle Gizmo`, `Switch 3D / 2D`, `Reset Camera`.
   - `Assets`: `Reload Shaders (Stub)`.
   - `Project`: `Profile: Portable`, `Profile: Dedicated Vulkan`.
   - `Window`: `Creator Mode`, `Builder Mode`, `Systems Mode`.
   - `Help`: `About Arunimesta` (`Phase 7A`).
2. **Grouped Toolbar (Row 2, `TopBar`, `36px`):** `Creator | Builder | Systems`, `Portable | Vulkan`, **`Sel | Mov | Rot | Scl`**, `Play | Pause | Undo | Redo`, `Theme`, dan kebijakan refresh `Auto | 60Hz | Uncapped`.
3. **Middle Area:**
   - **Panel Kiri:**
     - Pada mode `Creator` (`Objects / Scene`) dan `Builder` (`Hierarchy`): baris tombol **`+Cube` | `+Pyr` | `+Sph` | `Del`** di atas `SceneSearch`, daftar entitas live dari `state.scene.entities()` (klik untuk memilih `state.selectedEntity`, tombol `[o]`/`[-]` untuk `setEntityVisible()`), dan footer `Entities: <n>`.
     - Pada mode `Systems` (`Passes & Resources`): daftar 5 pass live `state.renderGraph` dengan status `[ON]`/`[OFF]`, filter `"Search passes..."`, dan toggle `setPassEnabled()`.
   - **Viewport Column:** `ViewportHeader` (`26px`, switcher **`3D | 2D`** + status kamera/grid/gizmo/sprites) + `MainViewport` `viewportSlot`.
   - **Panel Kanan (`Properties`):** tab **`Inspector | Overrides`**.
     - `Inspector`: nama & UID entitas terpilih, toggle `Visible`, `State & Playback` (`Playing`, `Speed`), `Transform` (`Pos X/Y/Z`, `Rot Y`, `Scale` → `setEntityTransform()`), label `Mesh: <kind>`, slider `Intensity` untuk `LightComponent`, kontrol `Camera3D`/`Gizmo`/`Grid` (`Mode3D`) atau `Sprites` `1..1024` & `Camera2D Zoom` (`Mode2D`), plus `Graphics Pass` di mode `Systems`.
     - `Overrides`: menampilkan `Active Profile`, `Viewport Mode`, `Wireframe Override`, **`Scene: <activeScenePath>`**, **`Hidden Entities: <n>`**, `Viewport Grid`, dan `Viewport Gizmo`.
4. **Bottom Dock:** tab kontekstual `Creator` (`Visual Behavior`, `Assets`, `Sprite Micro-Editor`), `Builder` (`Console / Logs`, `Shaders`, `Assets`), dan `Systems` (`Render Graph`, `Memory Budget`).
5. **Status Bar (`24px`):** `Mode`, `Profile`, `Hint`, `FPS`, `GPU Draws` (`stats.gpuDrawCalls`), `UI Prims` (`stats.drawCommands`), dan `ValErr`.

---

## 5. Contoh Penggunaan *Headless* C++23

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

## 6. Ringkasan Executable `apps/editor` (`aru_editor.exe`)

Sumber: [apps/editor/main.cpp](../../apps/editor/main.cpp), [apps/editor/font_ttf.hpp](../../apps/editor/font_ttf.hpp), [apps/editor/stb_truetype_impl.cpp](../../apps/editor/stb_truetype_impl.cpp), [apps/editor/font8x16.hpp](../../apps/editor/font8x16.hpp), [apps/editor/CMakeLists.txt](../../apps/editor/CMakeLists.txt) · Target CMake: **`aru_editor`** (bergantung pada `aru_shaders`, definisi `ARU_SHADERS_DIR` & `ARU_ASSETS_DIR`, link `PRIVATE aru_editor_lib aru_ui aru_core`).

- **Font Atlas Proporsional `stb_truetype` `.ttf` & Fallback `font8x16.hpp`:** Atlas RGBA8 `512×512` 2×2 oversampled (`stb_truetype_impl.cpp` terisolasi `-w`/`/w`), fallback bitmap `128×96`. **0 byte `stb_truetype`** di luar `aru_editor`.
- **Simulasi `FixedStepClock` (`stepSceneSimulation`):** Setiap frame saat `workspace.playing == true`, `workspace.stepClock.beginFrame(deltaSeconds * workspace.triangleSpeed)` memutar entitas ber-`MeshRendererComponent::spinSpeed != 0` dan mengorbitkan `OrbitSphere` (orbit `OrbitSphere` ditahan sementara saat pengguna sedang menyeret gizmo: `workspace.draggingGizmoAxis != 0u`).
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
- **Judul Window & Kebijakan Refresh:** `"Arunimesta Editor — Phase 7A"` (`1280×720`), mendukung `Auto` (`waitEvents(250u)` saat idle; `requestContinuousRefresh()` aktif saat `playing` atau `draggingGizmoAxis != 0u`), `PowerSaver` (~60 Hz), dan `Uncapped`.
- **Mode Verifikasi `--smoke`:** Membuka window tersembunyi `640×360`, merender **14 frame** lintas mode `Creator`/`Builder`/`Systems` dan `Mode3D`/`Mode2D` + 1× `swapchain.recreate()`, sekaligus menguji **mutasi ECS + Undo/Redo**, **`pickEntity3D()` di pusat viewport**, serta **round-trip `.arucsn`** di `%TEMP%` (file sementara langsung dihapus). Ringkasan log terverifikasi: **`entities=6, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks**.

---

## 7. Status Verifikasi

- **Unit test *headless* ([tests/editor_tests.cpp](../../tests/editor_tests.cpp), `aru_editor_tests`):** **5/5 PASS** tanpa window maupun GPU:
  1. `editor.initEditorWorkspace and CommandHistory Undo/Redo` — mencakup 5 pass *live* `RenderGraph`, `setPassEnabled()` + sinkronisasi `gridEnabled`/`gizmoEnabled`, dan `setViewportDimension()` Undo/Redo.
  2. `editor.ECS entity mutations Undo/Redo and scene persistence` *(Phase 7A)* — `addPrimitiveEntity()`, `deleteEntity()` (restore UID & komponen), `setEntityTransform()`, `setEntityVisible()`, serta `saveActiveScene()`/`loadActiveScene()`.
  3. `editor.ViewportInteraction 3D/2D picking and gizmo math` *(Phase 7A)* — `gizmoAxisDirection()`, `pickEntity3D()`, `pickEntity2D()`, `hitTestGizmoAxis()`, dan `projectRayOntoAxis()`.
  4. `editor.buildEditorWorkspace 3 modes and DrawCommands` — switcher `3D | 2D`, daftar entitas `Creator`, baris `+Cube`/`+Pyr`/`+Sph`/`Del`, status pass `[ON]`/`[OFF]`, `DotGrid`, `BezierEdge`, dan toggle tema.
  5. `editor.sceneSearchFilter and File Exit menu flow` — filter `SceneSearch` dan item menu `File -> Exit`.
- **Smoke test runtime (`aru_editor.exe --smoke`):** Exit code **`0`**, **`dimension=3D, font=TTF, hasIconTexture=true, entities=6, spriteCountTarget=1024, frames=14, totalDrawCalls=7, wireframeSupported=true`**, **0 Vulkan validation errors**, **0 warnings**, **0 leaks** (`images=0`, `samplers=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `bindless=0`, `allocations=0`).
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada `EditorWorkspaceState`, `EditorFrameStats`, `EditorGraphNode`, dan `EditorBuildResult`.

---

## 8. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Cetak biru Opsi A & wireframe 3 mode
- [Referensi API Engine](engine.md) — Dokumentasi lengkap `aru.engine` (`StepApp`, `Scene`, `ARUCSN 1`, `AssetRegistry`)
- [Referensi API Renderer](renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`, `Ray3D`, `highlightedAxis`)
- [Referensi API UI](ui.md) — Dokumentasi lengkap `aru.ui` (*headless core*)
- [Referensi API Graphics](graphics.md) — `aru.core:graphics.Image`, `Sampler`, *depth buffer*, & bindless textures
- [Referensi API Windowing](windowing.md) — `EventType::TextInput` & `handle::Context::waitEvents()`
- [Panduan Build](../building.md) — Opsi `ARU_BUILD_EDITOR`, `ARU_ASSETS_DIR`, target `aru_editor_lib`/`aru_editor`, & 6 shader Slang
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 7A & rencana Phase 7B–7D
