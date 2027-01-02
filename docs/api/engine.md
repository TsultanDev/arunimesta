# Referensi API Engine — `aru.engine`

Dokumen ini adalah referensi API resmi untuk primary module **`aru.engine`** (target pustaka CMake **`aru_engine`**). Seluruh deklarasi, nilai default, struktur data, enum, format serialisasi, dan signature di bawah mengacu langsung pada implementasi aktual **C++26 GCC**.

> **Konvensi & Isolasi Dependensi Utama:**
> - Primary module adalah **`aru.engine`** dengan namespace **`aru::engine`** (**tanpa** prefiks `core::`).
> - **`aru.engine` diekspor ulang oleh facade publik `aru`** ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) bersama `aru.core` dan `aru.renderer`. Runtime **`aru`** maupun **`aru_sandbox.exe`** tetap memiliki **0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`.
> - Penamaan: `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (seluruh variabel, parameter, member privat, & field struct publik C++). **Catatan:** Key teks *on-disk* format `.arucsn` tetap sesuai [serializer.cpp](../../engine/sources/engine/serializer.cpp) (mis. `mesh.rimColor`, `mesh.rimPower`, `mesh.spinSpeed`, `sprite.sortLayer`, `sprite.useIcon`, `camera.fovY`, `scalarA`, `scalarB`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, RTTI (`-fno-rtti`), maupun `std::function`. Seluruh callback memakai *plain function pointer* + `void* user_state`.

---

## 1. Ringkasan Modul & Pemetaan File

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Namespace | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.engine` | [engine/modules/engine/lib.cppm](../../engine/modules/engine/lib.cppm) | — (*facade*) | — | Me-re-export `:App`, `:Behavior`, `:Scene`, `:Collision`, `:CameraRig`, `:EventBus`, `:Prefab`, `:Serializer`, `:Pak`, `:Asset`, `:Components`, dan `:Runtime` |
| `aru.engine:App` | [app.cppm](../../engine/modules/engine/app.cppm) | [app.cpp](../../engine/sources/engine/app.cpp) | `aru::engine` | `StepStatus`, `FrameContext`, `FixedStepClock`, `AppCallbacks`, `StepApp` |
| `aru.engine:Behavior` | [behavior.cppm](../../engine/modules/engine/behavior.cppm) | [behavior.cpp](../../engine/sources/engine/behavior.cpp) | `aru::engine` | `BehaviorNodeKind` + helper, `behaviorKeyName()`/`tryParseBehaviorKey()`, `BehaviorNode`, `BehaviorEdge`, `BehaviorInputState`, `BehaviorGraph` |
| `aru.engine:Scene` | [scene.cppm](../../engine/modules/engine/scene.cppm) | [scene.cpp](../../engine/sources/engine/scene.cpp) | `aru::engine` | `EntityTag`, `EntityId`, `ComponentPool<T>`, 6 tipe komponen, `PrimitiveMeshKind` + helper, `Scene`, `evaluateBehaviorStep()`, `seedDefaultShowcaseScene()` |
| `aru.engine:Collision` | [collision.cppm](../../engine/modules/engine/collision.cppm) | [collision.cpp](../../engine/sources/engine/collision.cpp) | `aru::engine` | `ColliderComponent`, `SpatialGrid`, `ContactTracker`, `raycast3D()`, `shapeCast*()`, `moveAndSlide*()`, `collectOverlaps()` |
| `aru.engine:CameraRig` | [camera_rig.cppm](../../engine/modules/engine/camera_rig.cppm) | [camera_rig.cpp](../../engine/sources/engine/camera_rig.cpp) | `aru::engine` | `CameraShakeSample`, `CameraShakeState` (trauma kuadratik + multi-frekuensi), `CameraFollowRig3D`, `CameraFollowRig2D` |
| `aru.engine:EventBus` | [event_bus.cppm](../../engine/modules/engine/event_bus.cppm) | [event_bus.cpp](../../engine/sources/engine/event_bus.cpp) | `aru::engine` | `EventSubscriptionId`, `invalid_event_subscription_id`, *zero-virtualism* `EventBus` (queued + immediate, aman *re-entrant*) |
| `aru.engine:Prefab` | [prefab.cppm](../../engine/modules/engine/prefab.cppm) | [prefab.cpp](../../engine/sources/engine/prefab.cpp) | `aru::engine` | `Prefab`, `PrefabInstantiateDesc`, `PrefabInstance`, `makePrefabFromText()`, `loadPrefabFile()`, `savePrefabFile()`, `captureSubtreeAsPrefab()`, `instantiatePrefab()` |
| `aru.engine:Serializer` | [serializer.cppm](../../engine/modules/engine/serializer.cppm) | [serializer.cpp](../../engine/sources/engine/serializer.cpp) | `aru::engine` | `serializeSceneToArucsn()`, `deserializeSceneFromArucsn()`, `saveSceneFile()`, `loadSceneFile()` |
| `aru.engine:Asset` | [asset.cppm](../../engine/modules/engine/asset.cppm) | [asset.cpp](../../engine/sources/engine/asset.cpp) | `aru::engine` | `AssetTag`, `AssetId`, `AssetKind`, `AssetStatus`, `AssetRecord`, `AssetRegistry` |
| `aru.engine:Components` | [components.cppm](../../engine/modules/engine/components.cppm) | [components.cpp](../../engine/sources/engine/components.cpp) | `aru::engine` | `SceneEnvironment`, 8 komponen ECS data-driven (`PointLightComponent`, `MeshMaterialComponent`, `ModelComponent`, `SpriteAnimComponent`, `TilemapComponent`, `ParticleEmitterComponent`, `AudioSourceComponent`, `CameraRigComponent`) |
| `aru.engine:Runtime` | [runtime.cppm](../../engine/modules/engine/runtime.cppm) | [runtime.cpp](../../engine/sources/engine/runtime.cpp) | `aru::engine` | `RuntimeRenderMode`, `SceneRuntimeDesc`, `SceneRuntimeStats`, *pinned* `SceneRuntime` / `SceneRuntimeHandle`, `createSceneRuntime()` |

### Cara Mengimpor

```cpp
import aru;
```

---

## 2. `aru.engine:App`

Sumber: [app.cppm](../../engine/modules/engine/app.cppm) · Implementasi: [app.cpp](../../engine/sources/engine/app.cpp) · Namespace: `aru::engine`

```cpp
enum class StepStatus : uint32_t {
    Continue = 0,
    Exit     = 1
};

struct FrameContext {
    float    delta_seconds{0.0f};
    float    fixed_delta_seconds{1.0f / 60.0f};
    double   elapsed_seconds{0.0};
    uint64_t frame_index{0u};
    uint64_t fixed_step_count{0u};
};

struct FixedStepClock {
    float    fixed_delta_seconds{1.0f / 60.0f};
    float    max_frame_delta_seconds{0.1f};
    uint32_t max_sub_steps_per_frame{4u};
    float    accumulator{0.0f};
    double   elapsed_seconds{0.0};
    double   fixed_elapsed_seconds{0.0};
    uint64_t frame_index{0u};
    uint64_t total_fixed_steps{0u};

    [[nodiscard]] uint32_t     beginFrame(float raw_delta_seconds) noexcept;
    [[nodiscard]] float        alpha() const noexcept;
    [[nodiscard]] double       substepElapsedSeconds(uint32_t substep_index, uint32_t substep_count) const noexcept;
    [[nodiscard]] FrameContext currentContext(float clamped_delta_seconds) const noexcept;
    void                       reset() noexcept;
};

struct AppCallbacks {
    aru::base::Result<void> (*on_init)(void* user_state){};
    StepStatus (*on_fixed_tick)(void* user_state, float fixed_delta_seconds){};
    StepStatus (*on_update)(void* user_state, const FrameContext& frame){};
    aru::base::Result<void> (*on_render)(void* user_state, const FrameContext& frame){};
    void (*on_shutdown)(void* user_state) noexcept{};
    void* user_state{};
};

class StepApp {
    public:
    explicit StepApp(AppCallbacks app_callbacks, float fixed_delta_seconds = 1.0f / 60.0f) noexcept;

    [[nodiscard]] aru::base::Result<void>       init();
    [[nodiscard]] aru::base::Result<StepStatus> step(float raw_delta_seconds);
    void                                        shutdown() noexcept;

    [[nodiscard]] bool                  isInitialized() const noexcept;
    [[nodiscard]] const FixedStepClock& clock() const noexcept;
};
```

- `beginFrame()` melakukan sanitasi `NaN`/`±Inf`/negatif, membatasi sub-step maksimal `max_sub_steps_per_frame` (`4u`), dan memajukan `fixed_elapsed_seconds` sebesar `steps * fixed_delta_seconds`.
- `substepElapsedSeconds(substep_index, substep_count)` mengembalikan timestamp deterministik per sub-step agar aksi berbasis waktu (`OrbitAround`, `PulseScale`) konsisten antara `Preview` dan standalone runtime.
- `StepApp::init()` mengembalikan `InvalidState` bila sudah aktif; `step()` mengembalikan `InvalidState` bila belum `init()`; `shutdown()` idempoten & `noexcept`.

---

## 3. `aru.engine:Behavior`

Sumber: [behavior.cppm](../../engine/modules/engine/behavior.cppm) · Implementasi: [behavior.cpp](../../engine/sources/engine/behavior.cpp) · Namespace: `aru::engine`

```cpp
enum class BehaviorNodeKind : uint32_t {
    OnPlay            = 0,  OnTick        = 1,  OnKeyHeld     = 2,  OnKeyPressed  = 3,
    RotateEntity      = 4,  MoveEntity    = 5,  OrbitAround   = 6,  PulseScale    = 7,
    SetColor          = 8,  ToggleVisible = 9,  OnTimer       = 10, SetPosition   = 11,
    SetRotation       = 12, SetScale      = 13, SetVisible    = 14,
    SetLightIntensity = 15, PlayAudio     = 16, EmitParticles = 17, SetAnimation  = 18,
    CameraShake       = 19, SpawnPrefab   = 20
};

[[nodiscard]] constexpr bool             isBehaviorTrigger(BehaviorNodeKind kind) noexcept;
[[nodiscard]] constexpr std::string_view behaviorNodeKindName(BehaviorNodeKind kind) noexcept;
[[nodiscard]] constexpr bool             tryParseBehaviorNodeKind(std::string_view name, BehaviorNodeKind& out_kind) noexcept;
[[nodiscard]] constexpr BehaviorNodeKind parseBehaviorNodeKind(std::string_view name) noexcept;

[[nodiscard]] constexpr std::string_view behaviorKeyName(aru::windowing::KeyCode key) noexcept;
[[nodiscard]] constexpr bool             tryParseBehaviorKey(std::string_view name, aru::windowing::KeyCode& out_key) noexcept;

struct BehaviorNode {
    uint32_t                id{0u};
    BehaviorNodeKind        kind{BehaviorNodeKind::OnTick};
    uint64_t                target_entity_uid{0u};
    aru::windowing::KeyCode key{aru::windowing::KeyCode::Space};
    aru::math::Vec3         vec_param{0.0f, 1.0f, 0.0f};
    aru::math::Vec4         color_param{1.0f, 0.55f, 0.20f, 1.0f};
    float                   scalar_a{1.0f};
    float                   scalar_b{0.25f};
    aru::math::Vec2         editor_position{24.0f, 24.0f};
    bool                    enabled{true};
    std::string             string_param{}; // Phase 12C: serialized as optional `text = ...` in ARUCSN 1
};

struct BehaviorRuntimeHooks {
    void* user_data{nullptr};
    bool  (*on_play_audio)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
    bool  (*on_emit_particles)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
    bool  (*on_set_animation)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
    bool  (*on_camera_shake)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
    bool  (*on_spawn_prefab)(void* user_data, Scene& scene, const BehaviorNode& node) noexcept{nullptr};
};

struct BehaviorEdge {
    uint32_t from_node_id{0u};
    uint32_t to_node_id{0u};

    [[nodiscard]] constexpr bool operator==(const BehaviorEdge&) const noexcept = default;
};

struct BehaviorInputState {
    std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keys_down{};
    std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keys_pressed{};

    void                                    setKeyDown(aru::windowing::KeyCode key, bool down) noexcept;
    void                                    setKeyPressed(aru::windowing::KeyCode key, bool pressed) noexcept;
    [[nodiscard]] bool                      isKeyDown(aru::windowing::KeyCode key) const noexcept;
    [[nodiscard]] bool                      isKeyPressed(aru::windowing::KeyCode key) const noexcept;
    void                                    clear() noexcept;
    void                                    latchFromInputState(const aru::windowing::InputState& input) noexcept;
    void                                    clearPressed() noexcept;
    [[nodiscard]] static BehaviorInputState fromInputState(const aru::windowing::InputState& input) noexcept;
};

class BehaviorGraph {
    public:
    BehaviorGraph() = default;

    uint32_t addNode(BehaviorNode node);
    uint32_t addNodeWithId(uint32_t id, BehaviorNode node);
    bool     removeNode(uint32_t node_id) noexcept;
    bool     connect(uint32_t from_node_id, uint32_t to_node_id);
    bool     disconnect(uint32_t from_node_id, uint32_t to_node_id) noexcept;

    [[nodiscard]] BehaviorNode*                 findNode(uint32_t node_id) noexcept;
    [[nodiscard]] const BehaviorNode*           findNode(uint32_t node_id) const noexcept;
    [[nodiscard]] std::span<const BehaviorNode> nodes() const noexcept;
    [[nodiscard]] std::span<const BehaviorEdge> edges() const noexcept;
    [[nodiscard]] size_t                        nodeCount() const noexcept;
    [[nodiscard]] size_t                        edgeCount() const noexcept;

    void clear() noexcept;
    void swap(BehaviorGraph& other) noexcept;
};
```

- **Invarian DAG:** `connect()` menolak ID nol, *self-loop*, node tidak ditemukan, duplikat, dan siklus (BFS). `removeNode()` menghapus seluruh *incident edge*.
- **Zero-Allocation Evaluation:** `BehaviorGraph` menyimpan scratch buffer privat (`eval_queue`, `eval_visited`) yang di-*reserve* saat `addNodeWithId()` dan dipakai ulang oleh `evaluateBehaviorStep()` tanpa alokasi heap per *fixed tick*.
- **Semantik Node & Evaluasi (Paket C):**
  - `OnTimer`: *trigger* periodik deterministik berdasarkan `(elapsed_seconds - fixed_delta_seconds, elapsed_seconds]` dengan interval `scalar_a > 0.0f` dan delay awal opsional `scalar_b >= 0.0f` (tanpa runtime state tersembunyi di `BehaviorNode`).
  - `SetPosition` / `SetRotation`: mengisi `TransformComponent::position` / `rotation_euler` dari `vec_param`.
  - `SetScale`: mengisi `TransformComponent::scale` dari `vec_param` dengan *clamp* minimum `0.001f` per komponen.
  - `SetVisible`: menetapkan `visible = (scalar_a >= 0.5f)` pada `MeshRendererComponent` dan/atau `SpriteRendererComponent`.
  - `SetLightIntensity`: menetapkan `LightComponent::intensity = max(0.0f, scalar_a)` (mengembalikan `false` jika entitas tidak memiliki `LightComponent`).
  - **Short-Circuit Chaining:** jika sebuah aksi mengembalikan `false` (mis. target atau komponen tidak ditemukan), node anak di bawahnya tidak ikut dieksekusi.
  - **Deduplikasi Lintas Trigger:** `eval_visited` dibagi lintas seluruh trigger dalam satu panggilan `evaluateBehaviorStep()` sehingga setiap node aksi dieksekusi maksimal 1× per *fixed tick*.
- **Pemetaan `KeyCode` Penuh:** `behaviorKeyName()` dan `tryParseBehaviorKey()` mendukung seluruh **64 tombol valid** (`Escape`..`Delete`, termasuk `A..Z`, `Num0..9`, `F1..F12`, `Tab`, `Backspace`, modifier kiri/kanan, dan `Delete`).
- **Input-Latching `BehaviorInputState`:** `latchFromInputState()` mempertahankan *edge* `keys_pressed` melewati frame `0` sub-step (>60 Hz), dan `clearPressed()` membersihkannya tepat setelah sub-step pertama agar `OnKeyPressed` dieksekusi *exactly-once*.

---

## 4. `aru.engine:Scene`

Sumber: [scene.cppm](../../engine/modules/engine/scene.cppm) · Implementasi: [scene.cpp](../../engine/sources/engine/scene.cpp) · Namespace: `aru::engine`

```cpp
struct EntityTag {};
using EntityId = aru::base::GenerationalHandle<EntityTag>;

template <typename T>
class ComponentPool {
    public:
    ComponentPool() = default;

    T*                                      emplace(EntityId entity, T value);
    [[nodiscard]] bool                      has(EntityId entity) const noexcept;
    [[nodiscard]] T*                        get(EntityId entity) noexcept;
    [[nodiscard]] const T*                  get(EntityId entity) const noexcept;
    bool                                    remove(EntityId entity) noexcept;
    void                                    clear() noexcept;
    void                                    swap(ComponentPool& other) noexcept;
    [[nodiscard]] size_t                    size() const noexcept;
    [[nodiscard]] bool                      empty() const noexcept;
    [[nodiscard]] std::span<const EntityId> entities() const noexcept;
    [[nodiscard]] std::span<T>              data() noexcept;
    [[nodiscard]] std::span<const T>        data() const noexcept;
};

struct NameComponent { std::string name{}; };

struct TransformComponent {
    aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 rotation_euler{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 scale{1.0f, 1.0f, 1.0f};
    EntityId        parent{};

    [[nodiscard]] aru::math::Mat4 localMatrix() const noexcept;
};

enum class PrimitiveMeshKind : uint32_t { None = 0, Pyramid = 1, Cube = 2, Sphere = 3, Plane = 4 };
[[nodiscard]] constexpr std::string_view  primitiveMeshKindName(PrimitiveMeshKind kind) noexcept;
[[nodiscard]] constexpr PrimitiveMeshKind parsePrimitiveMeshKind(std::string_view name) noexcept;

struct MeshRendererComponent {
    PrimitiveMeshKind mesh_kind{PrimitiveMeshKind::Cube};
    aru::math::Vec4   color{1.0f, 1.0f, 1.0f, 1.0f};
    aru::math::Vec4   rim_color{0.40f, 0.72f, 1.0f, 0.45f};
    float             rim_power{3.0f};
    bool              visible{true};
    float             spin_speed{0.0f};
};

struct SpriteRendererComponent {
    aru::math::Vec2 size{128.0f, 128.0f};
    aru::math::Vec2 origin{0.5f, 0.5f};
    aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float           sort_layer{0.0f};
    bool            use_icon_texture{false};
    bool            visible{true};
};

struct CameraComponent {
    float fov_y_radians{0.78539816f};
    float near_plane{0.1f};
    float far_plane{200.0f};
    bool  primary{true};
};

struct LightComponent {
    aru::math::Vec3 direction{-0.45f, -0.82f, -0.35f};
    float           intensity{1.15f};
    aru::math::Vec4 sky_color{0.34f, 0.44f, 0.62f, 1.0f};
    aru::math::Vec4 ground_color{0.11f, 0.10f, 0.14f, 1.0f};
    bool            enabled{true};
};

uint32_t evaluateBehaviorStep(
    Scene&                      scene,
    const BehaviorInputState&   input,
    float                       fixed_delta_seconds,
    float                       elapsed_seconds,
    bool                        just_entered_play,
    const BehaviorRuntimeHooks* hooks = nullptr
) noexcept;

[[nodiscard]] size_t countDanglingBehaviorTargets(const Scene& scene) noexcept;
size_t               clearDanglingBehaviorTargets(Scene& scene) noexcept;

void seedDefaultShowcaseScene(Scene& scene);
```

- **Semantik Kepemilikan `Scene` (ECS 2.0):** `Scene` bersifat *move-only* (`copy = delete`, `move = default`, `swap()` $O(1)$) untuk mencegah *accidental deep-copy* atas pool komponen.
- **Custom Component Storage (*Zero-Virtualism*, *Zero-RTTI*):** `Scene` menyimpan `ErasedComponentPool` berbasis *function pointer* `noexcept` + ID tipe monotonik (`std::atomic<uint32_t>` tanpa `virtual`, `typeid`, maupun `std::function`). Seluruh custom pool dibersihkan otomatis pada `destroyEntity()`, `clear()`, `swap()`, dan destruktor `Scene`.
- **API Generik Seragam & Multi-Component Query (berlaku untuk 6 komponen bawaan & custom component `T`):**
  - `pool<T>()` — mengambil/membuat `ComponentPool<T>&` (alokasi custom pool lazily saat pertama diakses).
  - `tryPool<T>()` *(mutable & `const`)* — mengambil pointer pool tanpa mengalokasikan pool baru.
  - `emplace<T>(entity, value)` / `emplace<T>(entity, args...)` — menyisipkan atau menimpa komponen pada entitas hidup.
  - `has<T>(entity)`, `get<T>(entity)` *(mutable & `const`)*, `remove<T>(entity)` — akses CRUD komponen tanpa alokasi pool saat komponen belum terdaftar.
  - `customPoolCount()` — mengembalikan jumlah custom component pool yang sedang aktif.
  - `forEach<Ts...>(fn)` *(mutable & `const`)* & `count<Ts...>()` — memilih pool dengan `size()` terkecil sebagai *driver loop* dan langsung *early-out* bila ada pool yang belum terdaftar/kosong. Hindari mutasi struktural pada pool komponen (mis. `destroyEntity()`, `emplace()`, atau `remove()`) di dalam callback `forEach`.
- **Hierarki Transform ([scene.cpp](../../engine/sources/engine/scene.cpp)):** `max_parent_cycle_check_depth = 64u` dan `max_world_matrix_depth = 64u` (selaras sehingga tidak ada pemotongan diam-diam pada kedalaman 33–64).
- **Target Behavior Usang (*Dangling Targets*):** `Scene::destroyEntity()` bersifat non-destruktif terhadap `BehaviorNode::target_entity_uid` agar aman bagi Undo/Redo. Gunakan `countDanglingBehaviorTargets(scene)` untuk inspeksi dan `clearDanglingBehaviorTargets(scene)` untuk me-reset UID aksi usang ke `0u` secara eksplisit.
- **`seedDefaultShowcaseScene()`:** mengisi **6 entitas default** (`Pyramid3D`, `PedestalCube`, `OrbitSphere`, `MainCamera`, `SunLight`, `HeroSprite`), **7 behavior nodes**, dan **4 behavior edges**.

---

## 5. `aru.engine:Serializer`

Sumber: [serializer.cppm](../../engine/modules/engine/serializer.cppm) · Implementasi: [serializer.cpp](../../engine/sources/engine/serializer.cpp) · Namespace: `aru::engine`

```cpp
[[nodiscard]] std::string             serializeSceneToArucsn(const Scene& scene, std::string_view scene_name = "Untitled");
[[nodiscard]] aru::base::Result<void> deserializeSceneFromArucsn(std::string_view text, Scene& out_scene, std::string* out_scene_name = nullptr);
[[nodiscard]] aru::base::Result<void> saveSceneFile(const Scene& scene, std::string_view file_path, std::string_view scene_name = "Untitled");
[[nodiscard]] aru::base::Result<void> loadSceneFile(std::string_view file_path, Scene& out_scene, std::string* out_scene_name = nullptr);
```

### Key Format Teks On-Disk `ARUCSN 1` (Sesuai `serializer.cpp`)

Baris pertama non-komentar wajib tepat `ARUCSN 1`. Parsing bersifat transaksional (commit `out_scene.swap(temp_scene)` hanya jika 100% baris valid) dan *locale-independent* (`std::to_chars` / `std::from_chars`).

- **`[scene]`:** `name`, plus opsional `env.clearColor`, `env.shadowEnabled`, `env.shadowExtent`, `env.shadowNear`, `env.shadowFar`, `env.shadowBias`, `env.shadowStrength`, `env.shadowFocus`, `env.postfxEnabled`, `env.bloomEnabled`, `env.fxaaEnabled`, `env.bloomThreshold`, `env.bloomKnee`, `env.bloomIntensity`, `env.exposure`, `env.fxaaSpanMax` *(hanya ditulis bila `scene.environment() != SceneEnvironment{}`)*
- **`[entity <uid>]`:** `name`, `parent`, `transform.pos`, `transform.rot`, `transform.scale`, `mesh.kind`, `mesh.color`, `mesh.rimColor`, `mesh.rimPower`, `mesh.visible`, `mesh.spinSpeed`, `sprite.size`, `sprite.origin`, `sprite.color`, `sprite.sortLayer`, `sprite.useIcon`, `sprite.visible`, `camera.fovY`, `camera.near`, `camera.far`, `camera.primary`, `light.dir`, `light.intensity`, `light.sky`, `light.ground`, `light.enabled`, `collider.shape`, `collider.offset`, `collider.extents`, `collider.radius`, `collider.layer`, `collider.mask`, `collider.trigger`, `collider.enabled`, `pointLight.*`, `material.*`, `model.*`, `spriteAnim.*`, `tilemap.*`, `particle.*`, `audio.*`, `cameraRig.*`
- **`[behavior_node <id>]`:** `kind`, `target`, `key`, `vec`, `color`, `scalarA`, `scalarB`, `pos`, `enabled`, plus opsional `text` *(hanya ditulis bila `string_param` tidak kosong)*
- **`[behavior_edge]`:** `from`, `to`

> **Catatan:** Key *on-disk* seperti `mesh.rimColor`, `mesh.rimPower`, `mesh.spinSpeed`, `sprite.sortLayer`, `sprite.useIcon`, `camera.fovY`, `scalarA`, dan `scalarB` dipertahankan persis apa adanya demi kompatibilitas file `.arucsn`.

---

## 6. `aru.engine:Asset`

Sumber: [asset.cppm](../../engine/modules/engine/asset.cppm) · Implementasi: [asset.cpp](../../engine/sources/engine/asset.cpp) · Namespace: `aru::engine`

```cpp
struct AssetTag {};
using AssetId = aru::base::GenerationalHandle<AssetTag>;

enum class AssetKind : uint32_t { Binary = 0, Text = 1, Scene = 2, ShaderSpirv = 3, Image = 4 };
enum class AssetStatus : uint32_t { Pending = 0, Ready = 1, Failed = 2 };

struct AssetRecord {
    AssetKind              kind{AssetKind::Binary};
    AssetStatus            status{AssetStatus::Pending};
    std::string            uri{};
    std::vector<std::byte> bytes{};
    aru::base::Error       error{};
};

class AssetRegistry {
    public:
    AssetRegistry() = default;

    [[nodiscard]] AssetId                    requestLoad(AssetKind kind, std::string_view uri, bool force_reload = false);
    uint32_t                                 pollPending(uint32_t max_requests = 8u);
    [[nodiscard]] AssetId                    loadSync(AssetKind kind, std::string_view uri, bool force_reload = false);

    [[nodiscard]] bool                       isAlive(AssetId id) const noexcept;
    [[nodiscard]] AssetStatus                status(AssetId id) const noexcept;
    [[nodiscard]] std::span<const std::byte> bytes(AssetId id) const noexcept;
    [[nodiscard]] std::string_view           text(AssetId id) const noexcept;
    [[nodiscard]] const aru::base::Error*    error(AssetId id) const noexcept;

    bool                                     unload(AssetId id) noexcept;
    void                                     clear() noexcept;
    [[nodiscard]] size_t                     assetCount() const noexcept;
    [[nodiscard]] size_t                     pendingCount() const noexcept;
};
```

---

## 7. Contoh Penggunaan C++26 *Headless* (`import aru;`)

```cpp
#include <cstdint>
#include <string>

import aru;

namespace {
    struct DemoState {
        aru::engine::Scene scene{};
        uint32_t           ticks{0u};
    };

    aru::base::Result<void> onInit(void* user_state) {
        auto* state = static_cast<DemoState*>(user_state);
        aru::engine::seedDefaultShowcaseScene(state->scene);
        return {};
    }

    aru::engine::StepStatus onFixedTick(void* user_state, float /*fixed_dt*/) {
        auto* state = static_cast<DemoState*>(user_state);
        ++state->ticks;
        return aru::engine::StepStatus::Continue;
    }

    aru::engine::StepStatus onUpdate(void* /*user_state*/, const aru::engine::FrameContext& /*frame*/) {
        return aru::engine::StepStatus::Continue;
    }
}

int main() {
    auto state = DemoState{};
    auto app   = aru::engine::StepApp{aru::engine::AppCallbacks{
        .on_init       = &onInit,
        .on_fixed_tick = &onFixedTick,
        .on_update     = &onUpdate,
        .user_state    = &state
    }};

    if (!app.init().has_value()) {
        return 1;
    }
    const auto step_result = app.step(1.0f / 60.0f);
    if (!step_result.has_value()) {
        app.shutdown();
        return 1;
    }

    const auto saved         = aru::engine::serializeSceneToArucsn(state.scene, "HeadlessDemo");
    auto       restored      = aru::engine::Scene{};
    auto       restored_name = std::string{};
    const auto load_result   = aru::engine::deserializeSceneFromArucsn(saved, restored, &restored_name);
    app.shutdown();

    return (load_result.has_value() && restored.entityCount() == 6u) ? 0 : 1;
}
```

---

## 7. `aru.engine:Collision`

Sumber: [collision.cppm](../../engine/modules/engine/collision.cppm) · Implementasi: [collision.cpp](../../engine/sources/engine/collision.cpp) · Namespace: `aru::engine`

```cpp
enum class ColliderShape : uint32_t {
    Aabb3D = 0, Sphere3D = 1, Aabb2D = 2, Circle2D = 3
};

[[nodiscard]] constexpr bool             isCollider2D(ColliderShape shape) noexcept;
[[nodiscard]] constexpr std::string_view colliderShapeName(ColliderShape shape) noexcept;
[[nodiscard]] constexpr bool             tryParseColliderShape(std::string_view name, ColliderShape& out_shape) noexcept;

struct ColliderComponent {
    ColliderShape   shape{ColliderShape::Aabb3D};
    aru::math::Vec3 offset{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 half_extents{0.5f, 0.5f, 0.5f};
    float           radius{0.5f};
    uint32_t        layer_mask{1u};
    uint32_t        collide_mask{0xFFFFFFFFu};
    bool            is_trigger{false};
    bool            enabled{true};
};

struct WorldBounds {
    ColliderShape   shape{ColliderShape::Aabb3D};
    aru::math::Vec3 center{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 half_extents{0.5f, 0.5f, 0.5f};
    float           radius{0.5f};
};

struct RaycastHit {
    EntityId        entity{};
    float           distance{0.0f};
    aru::math::Vec3 point{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 normal{0.0f, 1.0f, 0.0f};
    bool            is_trigger{false};
};

struct CollisionPair {
    EntityId        entity_a{};
    EntityId        entity_b{};
    aru::math::Vec3 normal{0.0f, 0.0f, 0.0f}; // unit vector entity_a -> entity_b
    float           penetration{0.0f};
    bool            is_trigger{false};
};

[[nodiscard]] constexpr bool              colliderLayersCompatible(const ColliderComponent& a, const ColliderComponent& b) noexcept;
[[nodiscard]] WorldBounds                 computeWorldBounds(const Scene& scene, EntityId entity, const ColliderComponent& collider) noexcept;
[[nodiscard]] bool                        testBoundsOverlap(const WorldBounds& a, const WorldBounds& b, aru::math::Vec3* out_normal = nullptr, float* out_penetration = nullptr) noexcept;
[[nodiscard]] std::optional<RaycastHit>   raycast3D(const Scene& scene, const aru::math::Vec3& origin, const aru::math::Vec3& direction, float max_distance = 1000.0f, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true) noexcept;
size_t                                    overlapPoint2D(const Scene& scene, const aru::math::Vec2& point, std::vector<EntityId>& out_entities, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true);
size_t                                    overlapSphere3D(const Scene& scene, const aru::math::Vec3& center, float radius, std::vector<EntityId>& out_entities, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true);
size_t                                    overlapBox3D(const Scene& scene, const aru::math::Vec3& center, const aru::math::Vec3& half_extents, std::vector<EntityId>& out_entities, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true);
size_t                                    collectOverlaps(const Scene& scene, std::vector<CollisionPair>& out_pairs);

// Phase 9A — Shape Cast, Kinematics & Broadphase Lanjut
struct ShapeCastHit {
    EntityId        entity{};
    float           fraction{1.0f};
    float           distance{0.0f};
    aru::math::Vec3 point{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 normal{0.0f, 1.0f, 0.0f};
    bool            started_penetrating{false};
    bool            is_trigger{false};
};

struct MoveSlideResult {
    aru::math::Vec3 applied_motion{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 remaining_velocity{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 last_normal{0.0f, 0.0f, 0.0f};
    uint32_t        slide_iterations{0u};
    bool            hit_wall{false};
    bool            hit_floor{false};
    EntityId        last_hit_entity{};
};

enum class ContactEventKind : uint32_t {
    Enter = 0, Stay = 1, Exit = 2
};

struct ContactEvent {
    ContactEventKind kind{ContactEventKind::Enter};
    CollisionPair    pair{};
};

class ContactTracker {
    public:
    void                 clear() noexcept;
    size_t               update(std::span<const CollisionPair> current_pairs, std::vector<ContactEvent>& out_events);
    [[nodiscard]] size_t activePairCount() const noexcept;
};

class SpatialGrid {
    public:
    struct Entry {
        EntityId          entity{};
        ColliderComponent collider{};
        WorldBounds       bounds{};
    };

    explicit SpatialGrid(float initial_cell_size = 4.0f, uint32_t bucket_count = 1024u);

    void                                 clear() noexcept;
    void                                 setCellSize(float new_cell_size) noexcept;
    [[nodiscard]] float                  cellSize() const noexcept;
    void                                 rebuild(const Scene& scene);
    [[nodiscard]] size_t                 entryCount() const noexcept;
    [[nodiscard]] size_t                 occupiedBucketCount() const noexcept;
    [[nodiscard]] size_t                 lastCandidatePairCount() const noexcept;
    [[nodiscard]] std::span<const Entry> gridEntries() const noexcept;
    size_t                               collectOverlaps(std::vector<CollisionPair>& out_pairs) const;
    size_t                               queryAabb3D(const aru::math::Vec3& min_p, const aru::math::Vec3& max_p, std::vector<uint32_t>& out_indices) const;
    size_t                               queryAabb2D(const aru::math::Vec2& min_p, const aru::math::Vec2& max_p, std::vector<uint32_t>& out_indices) const;
};

[[nodiscard]] std::optional<ShapeCastHit> shapeCastSphere3D(const Scene& scene, const aru::math::Vec3& origin, float radius, const aru::math::Vec3& direction, float max_distance = 1000.0f, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true, EntityId ignore_entity = {}, const SpatialGrid* broadphase = nullptr) noexcept;
[[nodiscard]] std::optional<ShapeCastHit> shapeCastBox3D(const Scene& scene, const aru::math::Vec3& origin, const aru::math::Vec3& half_extents, const aru::math::Vec3& direction, float max_distance = 1000.0f, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true, EntityId ignore_entity = {}, const SpatialGrid* broadphase = nullptr) noexcept;
[[nodiscard]] std::optional<ShapeCastHit> shapeCastCircle2D(const Scene& scene, const aru::math::Vec2& origin, float radius, const aru::math::Vec2& direction, float max_distance = 1000.0f, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true, EntityId ignore_entity = {}, const SpatialGrid* broadphase = nullptr) noexcept;
[[nodiscard]] std::optional<ShapeCastHit> shapeCastBox2D(const Scene& scene, const aru::math::Vec2& origin, const aru::math::Vec2& half_extents, const aru::math::Vec2& direction, float max_distance = 1000.0f, uint32_t query_mask = 0xFFFFFFFFu, bool include_triggers = true, EntityId ignore_entity = {}, const SpatialGrid* broadphase = nullptr) noexcept;
[[nodiscard]] MoveSlideResult             moveAndSlide3D(Scene& scene, EntityId entity, const aru::math::Vec3& motion, uint32_t max_slides = 4u, float skin_width = 0.005f, const SpatialGrid* broadphase = nullptr) noexcept;
[[nodiscard]] MoveSlideResult             moveAndSlide2D(Scene& scene, EntityId entity, const aru::math::Vec2& motion, uint32_t max_slides = 4u, float skin_width = 0.005f, const SpatialGrid* broadphase = nullptr) noexcept;
```

- `ColliderComponent` disimpan langsung di custom component pool **ECS 2.0** (`scene.emplace<ColliderComponent>(...)`, `scene.get<ColliderComponent>(...)`, `scene.forEach<TransformComponent, ColliderComponent>(...)`) tanpa mengubah `Scene`.
- `computeWorldBounds()` memakai `scene.worldMatrix(entity)` sehingga mendukung hierarki `parent -> child`, rotasi AABB (*Arvo's method*), dan skala maksimum sumbu untuk Sphere/Circle.
- Campuran collider 2D ↔ 3D tidak pernah saling overlap.

---

## 7A. `aru.engine:EventBus`

Sumber: [event_bus.cppm](../../engine/modules/engine/event_bus.cppm) · Implementasi: [event_bus.cpp](../../engine/sources/engine/event_bus.cpp) · Namespace: `aru::engine`

- `EventBus` (*move-only*, *zero-virtualism*, *zero-RTTI*, tanpa `std::function`) memakai *type-erased channel* dan `std::atomic<uint32_t>` ID monotonik seperti ECS 2.0.
- Mendukung **queued** (`enqueue<E>()`, `events<E>()`, `drain<E>(fn)`) maupun **immediate callback** (`subscribe<E>(fn, user_data)`, `unsubscribe<E>(id)`, `emitImmediate<E>()`), serta `publish<E>()` (menyimpan ke antrean & langsung memicu subscriber).
- Aman terhadap operasi *re-entrant*: `unsubscribe<E>()` saat `dispatch_depth > 0` menandai slot null dan mengompakkan setelah dispatch selesai; `publish<E>()` mengirim parameter lokal agar realokasi `std::vector` tidak pernah *dangling*.

---

## 7B. `aru.engine:Prefab`

Sumber: [prefab.cppm](../../engine/modules/engine/prefab.cppm) · Implementasi: [prefab.cpp](../../engine/sources/engine/prefab.cpp) · Namespace: `aru::engine`

```cpp
struct Prefab {
    std::string name{};
    std::string source_arucsn{};
    [[nodiscard]] bool empty() const noexcept;
};

struct PrefabInstantiateDesc {
    aru::math::Vec3  position_offset{0.0f, 0.0f, 0.0f};
    aru::math::Vec3  rotation_offset{0.0f, 0.0f, 0.0f};
    aru::math::Vec3  scale_multiplier{1.0f, 1.0f, 1.0f};
    EntityId         parent_entity{};
    std::string_view name_prefix{};
    bool             include_behavior{true};
};

struct PrefabInstance {
    EntityId              root_entity{};
    std::vector<EntityId> spawned_entities{};
    std::vector<uint32_t> spawned_behavior_nodes{};
    [[nodiscard]] bool isValid() const noexcept;
};

[[nodiscard]] aru::base::Result<Prefab>         makePrefabFromText(std::string_view arucsn_text, std::string_view fallback_name = "Prefab");
[[nodiscard]] aru::base::Result<Prefab>         loadPrefabFile(std::string_view file_path);
[[nodiscard]] aru::base::Result<void>           savePrefabFile(const Prefab& prefab, std::string_view file_path);
[[nodiscard]] aru::base::Result<Prefab>         captureSubtreeAsPrefab(const Scene& source_scene, EntityId root_entity, std::string_view prefab_name = {});
[[nodiscard]] aru::base::Result<PrefabInstance> instantiatePrefab(Scene& target_scene, const Prefab& prefab, const PrefabInstantiateDesc& desc = {});
```

Memakai format **`ARUCSN 1`** yang sudah ada (100% kompatibel mundur), dengan *remapping* otomatis untuk `EntityId`/UID, hierarki `parent -> child`, `ColliderComponent`, dan `BehaviorGraph`.

---

## 7C. `aru.engine:CameraRig`

Sumber: [camera_rig.cppm](../../engine/modules/engine/camera_rig.cppm) · Implementasi: [camera_rig.cpp](../../engine/sources/engine/camera_rig.cpp) · Namespace: `aru::engine`

- **`CameraShakeState`:** *trauma* ter-clamp `[0, 1]` dengan amplitudo kuadratik `trauma * trauma`, osilasi multi-frekuensi rasio irasional, dan peluruhan `decay_rate`.
- **`CameraFollowRig3D` / `CameraFollowRig2D`:** *exponential smoothing* independen framerate (`1 - exp(-dt / smooth_time)`), *look-ahead* arah kecepatan, dan komposisi *screen shake* bebas *drift* (*trivially copyable*).

---

## 7D. `aru.engine:Pak` (`ARUPAK` v1)

Sumber: [pak.cppm](../../engine/modules/engine/pak.cppm) · Implementasi: [pak.cpp](../../engine/sources/engine/pak.cpp) · Namespace: `aru::engine`

- Format bundel biner *self-contained* **`ARUPAK1\0`** (header 32B, payload rata 8B, TOC dengan hash FNV-1a 64-bit & **CRC-32 IEEE**).
- **`PakBuilder`:** `addBytes()`, `addText()`, `addFile()`, `buildToMemory()`, `writeToFile()`.
- **`PakArchive`:** `openFile()` (*seek-on-read*, hanya TOC di RAM), `openMemory()`, `findEntry()`, `contains()`, `readEntry(path, verify_crc)`, `readSpirvWords()`.
- **`AssetRegistry`:** `mountPakFile()`, `mountPakMemory()`, `unmountAllPaks()`, `mountedPakCount()` dengan urutan pencarian **LIFO** (*patch/mod override*) dan *fallback* otomatis ke file *loose* di disk.

---

## 7E. `aru.engine:Components` (Phase 12A)

Sumber: [components.cppm](../../engine/modules/engine/components.cppm) · Implementasi: [components.cpp](../../engine/sources/engine/components.cpp) · Namespace: `aru::engine`

- **`SceneEnvironment`** (disimpan di `Scene::environment()` — di-reset saat `clear()` dan ikut ditukar pada `swap()`): `clear_color`, parameter directional shadow (`shadow_*`), serta parameter post-processing (`postfx_enabled`, `bloom_*`, `exposure`, `fxaa_*`). Hanya diserialisasi ke `ARUCSN 1` (`env.*`) bila berbeda dari nilai default agar kompatibel penuh dengan scene lama.
- **8 Komponen ECS Data-Driven Baru** (semuanya memakai storage custom ECS 2.0 `emplace<T>()`/`get<T>()`/`forEach<Ts...>()`, diserialisasi ke `ARUCSN 1`, serta disalin otomatis oleh `Prefab`):
  1. `PointLightComponent` (`pointLight.{color,intensity,radius,enabled}`)
  2. `MeshMaterialComponent` (`material.{albedo,normal,roughnessTex,roughness,metallic,normalStrength,uvScale,castShadow}`)
  3. `ModelComponent` (`model.{path,albedo,normal,roughnessTex,color,roughness,metallic,normalStrength,uvScale,animClip,animSpeed,animLoop,animPlaying,castShadow,visible}`)
  4. `SpriteAnimComponent` (`spriteAnim.{texture,columns,rows,insetUv,startFrame,frameCount,fps,playback,speed,flipX,flipY,playing}`) + `SpritePlaybackMode`
  5. `TilemapComponent` (`tilemap.{texture,width,height,tileSize,origin,atlasCols,atlasRows,insetUv,sortLayer,tint,visible,cull,tiles}`) — dibatasi `max_tilemap_dimension = 1024u` & `max_tilemap_cells = 65536u`
  6. `ParticleEmitterComponent` (`particle.{texture,jitter,velMin,velMax,gravity,drag,colorStart,colorEnd,sizeStart,sizeEnd,aspect,softness,lifeMin,lifeMax,rate,burst,shape,additive,emitting,is2d}`) + `ParticleShapeKind`
  7. `AudioSourceComponent` (`audio.{clip,volume,pitch,pan,loop,spatial,playOnStart,bgm,minDist,maxDist,rolloff,attenuation}`) memakai `aru::audio::AttenuationModel`
  8. `CameraRigComponent` (`cameraRig.{mode,target,offset,smoothTime,lookAhead,distance,yaw,pitch,shakeDecay,shakeMaxOffset,shakeMaxAngle,shakeFreq,enabled}`) + `CameraRigMode` (UID `target_entity_uid` di-remap otomatis oleh `Prefab`)

---

## 7F. `aru.engine:Runtime` (Phase 12B)

Sumber: [runtime.cppm](../../engine/modules/engine/runtime.cppm) · Implementasi: [runtime.cpp](../../engine/sources/engine/runtime.cpp) · Namespace: `aru::engine`

`SceneRuntime` adalah *runner* scene terpadu (*pinned object*, `aru::base::Handle<SceneRuntime>`) yang membangun dan mengelola seluruh resource GPU, renderer 3D/2D, animasi skeletal/sprite, tilemap, partikel, PostFX, rig kamera, dan audio langsung dari komponen ECS `.arucsn` tanpa logika *hardcode* di aplikasi host. Seluruh state internal disimpan di balik pointer *opaque* (`native_state`) di `runtime.cpp` sehingga GMF `runtime.cppm` bebas dari header backend OS/Vulkan maupun STL berat.

```cpp
enum class RuntimeRenderMode : uint32_t {
    Auto   = 0,
    Only3D = 1,
    Only2D = 2
};

struct SceneRuntimeDesc {
    aru::graphics::Format   swapchain_format{aru::graphics::Format::B8G8R8A8Srgb};
    aru::graphics::Extent2D extent{1280u, 720u};
    uint32_t                max_frames_in_flight{2u};
    RuntimeRenderMode       render_mode{RuntimeRenderMode::Auto};
    std::string             shader_dir{};
    std::string             asset_base_dir{};
    bool                    enable_audio{true};
    bool                    audio_null_backend{false};
    bool                    enable_postfx{true};
    bool                    enable_particles{true};
    bool                    enable_shadows{true};
    bool                    enable_profiler{false};
};

struct SceneRuntimeStats {
    uint32_t meshes_rendered{0u};
    uint32_t shadow_draws{0u};
    uint32_t models_rendered{0u};
    uint32_t sprites_rendered{0u};
    uint32_t tilemap_tiles_rendered{0u};
    uint32_t particles_3d_rendered{0u};
    uint32_t particles_2d_rendered{0u};
    uint32_t point_lights_active{0u};
    uint32_t postfx_draws{0u};
    uint32_t loaded_textures{0u};
    uint32_t loaded_models{0u};
    uint32_t loaded_audio_clips{0u};
    uint32_t active_audio_voices{0u};
    uint64_t behavior_actions_executed{0u};
    bool     postfx_active{false};
    bool     camera_rig_active{false};
};

class SceneRuntime;
using SceneRuntimeHandle = aru::base::Handle<SceneRuntime>;
static_assert(aru::base::PinnedObject<SceneRuntime>);

[[nodiscard]] aru::base::Result<SceneRuntimeHandle> createSceneRuntime(
    aru::graphics::Device&  device,
    const SceneRuntimeDesc& desc,
    AssetRegistry*          assets = nullptr
);
```

### Method Publik `SceneRuntime`

| Method | Signature & Perilaku |
| :--- | :--- |
| `bindScene` | `[[nodiscard]] aru::base::Result<void> bindScene(aru::graphics::Device& device, Scene& scene)` — membangun resource GPU & audio dari `SceneEnvironment`, `CameraComponent`, `LightComponent`, `MeshRendererComponent`, `SpriteRendererComponent`, serta seluruh 8 komponen Phase 12A (`PointLightComponent`, `MeshMaterialComponent`, `ModelComponent` beserta *skinning* dinamis, `SpriteAnimComponent`, `TilemapComponent`, `ParticleEmitterComponent`, `AudioSourceComponent`, dan `CameraRigComponent`). |
| `unbindScene` | `void unbindScene(aru::graphics::Device& device) noexcept` — melepaskan seluruh resource khusus scene yang sedang terikat dan menghentikan suara aktif tanpa menghancurkan pipeline inti runtime. |
| `onSwapchainChanged` | `[[nodiscard]] aru::base::Result<void> onSwapchainChanged(aru::graphics::Device& device, aru::graphics::Format new_format, aru::graphics::Extent2D new_extent)` — memperbarui target depth/PostFX dan ukuran proyeksi kamera saat swapchain berubah ukuran atau format. |
| `fixedStep` | `uint32_t fixedStep(Scene& scene, const BehaviorInputState& input, float fixed_dt)` — menjalankan `evaluateBehaviorStep()`, memajukan `SpriteAnimator`, mengevaluasi *skinning* skeletal, memperbarui sistem partikel 3D/2D, memperbarui `CameraFollowRig3D`/`CameraFollowRig2D`, dan menyinkronkan listener/voice spasial audio. Mengembalikan jumlah aksi behavior yang dieksekusi. |
| `recordFrame` | `[[nodiscard]] aru::base::Result<void> recordFrame(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, const aru::graphics::Swapchain& swapchain, uint32_t image_index, uint32_t frame_slot, const Scene& scene)` — merekam shadow pass, 3D pass (mesh, model, partikel 3D), PostFX pass (jika aktif & `scene.environment().postfx_enabled`), dan 2D pass (tilemap, sprite statis/animasi, partikel 2D) ke image swapchain. Caller tetap bertanggung jawab atas `acquireNextImage()`, transisi akhir `ColorAttachment -> PresentSrc`, `cmd.end()`, `submit()`, dan `present()`. |
| `camera3D` | `[[nodiscard]] aru::render3d::Camera3D& camera3D() noexcept` & versi `const` — akses langsung kamera orbit 3D aktif. |
| `camera2D` | `[[nodiscard]] aru::render2d::Camera2D& camera2D() noexcept` & versi `const` — akses langsung kamera ortografis 2D aktif. |
| `addCameraShake` | `void addCameraShake(float trauma) noexcept` — menambahkan trauma *screen shake* ke rig kamera aktif (3D maupun 2D). |
| `setAudioMuted` / `isAudioMuted` | `void setAudioMuted(bool muted) noexcept` & `[[nodiscard]] bool isAudioMuted() const noexcept` — mengatur/membaca status mute backend audio runtime. |
| `stats` | `[[nodiscard]] SceneRuntimeStats stats() const noexcept` — mengembalikan statistik frame terakhir dan jumlah resource aktif. |
| `destroy` | `void destroy(aru::graphics::Device& device) noexcept` — melepaskan seluruh resource GPU (model, tekstur, depth image, `PostProcessor`, `ParticleRenderer`, `SpriteBatch`, `Renderer3D`, primitive mesh, sampler) dan menghentikan/menghancurkan `AudioEngine` secara deterministik. Destruktor juga aman membersihkan state non-GPU bila caller lupa memanggil `destroy()`. |

- **Resolusi Shader & Aset:** Shader SPIR-V (`mesh3d.spv`, `shadow3d.spv`, `grid3d.spv`, `gizmo3d.spv`, `sprite2d.spv`, `particle.spv`, `postfx.spv`) dicari berurutan melalui `AssetRegistry` (bundle `.arupak` yang di-mount bila tersedia) → `desc.shader_dir` → fallback `shaders/`. Aset scene diselesaikan melalui `desc.asset_base_dir` dan fallback `AssetRegistry`.

---

## 8. Status Verifikasi

Unit test *headless* [tests/engine_tests.cpp](../../tests/engine_tests.cpp) (`aru_engine_tests`) mencakup:

1. `engine.FixedStepClock and StepApp lifecycle`
2. `engine.Scene Sparse-Set ECS, hierarchy, and stale handles`
3. `engine.Arucsn Serializer round-trip and error resilience`
4. `engine.AssetRegistry async-ready IO lifecycle`
5. `engine.BehaviorGraph DAG invariants and evaluateBehaviorStep`
6. `engine.Arucsn behavior round-trip and Phase 7A backward compat`
7. `engine.BehaviorInputState latchFromInputState and clearPressed`
8. `engine.BehaviorGraph Paket C nodes, chaining, and dangling targets`
9. `engine.ECS 2.0 custom component pools and multi-component queries`
10. `engine.Collision bounds, overlaps, raycast, and ARUCSN persistence`
11. `engine.Collision shapeCast 3D and 2D`
12. `engine.Collision moveAndSlide 3D and 2D`
13. `engine.Collision SpatialGrid Broadphase and ContactTracker`
14. `engine.EventBus publish, drain, subscribe, and re-entrant unsubscribe`
15. `engine.Prefab ARUCSN instancing, hierarchy remapping, behavior remapping, and subtree capture`
16. `engine.CameraRig shake trauma decay and 2D/3D smooth follow`
17. `engine.Pak .arupak build, CRC32 integrity, corruption rejection, and AssetRegistry LIFO mount`
18. `engine.StressTest long-run ECS, SpatialGrid, Prefab, EventBus, and CameraRig stability`
19. `engine.Components Phase 12A SceneEnvironment, ECS components, ARUCSN 1 round-trip, and Prefab remap`
20. `engine.Runtime Phase 12B SceneRuntime bind, fixedStep, recordFrame, resize, and clean GPU teardown`
21. `engine.BehaviorGraph Phase 12C PlayAudio, EmitParticles, SetAnimation, CameraShake, SpawnPrefab, ARUCSN text, and SceneRuntime hooks`

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul C++26, hybrid ownership, & aturan kerja
- [Blueprint Alur Aplikasi](../app-flow.md) — Alur *Editing*, `Preview/Pause/Stop`, `Play Scene` standalone, & *dirty flag*
- [Referensi API Base](base.md) — `GenerationalHandle`, `ResourcePool`, `Result<T>`, & `Error`
- [Referensi API Math](math.md) — `Vec2`, `Vec3`, `Vec4`, `Mat4`, & `Quat`
- [Referensi API Renderer](renderer.md) — `RenderGraph`, `render2d.*`, & `render3d.*`
- [Arsitektur Besar](../architecture.md) — Diagram layer runtime & posisi `aru.engine` dalam facade `aru`
- [Panduan Build](../building.md) — Target `aru_engine` & test `aru_engine_tests`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
