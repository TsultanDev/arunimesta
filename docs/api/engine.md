# Referensi API Engine — `aru.engine`

Dokumen ini adalah referensi API resmi untuk primary module **`aru.engine`** (target pustaka CMake **`aru_engine`**). Seluruh deklarasi, nilai default, struktur data, enum, format serialisasi, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 7B**.

> **Konvensi & Isolasi Dependensi Utama:**
> - Primary module adalah **`aru.engine`** dengan namespace **`aru::engine`** (**tanpa** prefiks `core::`).
> - **`aru.engine` diekspor ulang oleh facade publik `aru`** ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) bersama `aru.core` dan `aru.renderer`. Runtime **`aru`** maupun **`aru_sandbox.exe`** tetap memiliki **0 byte** `aru.ui` (`aru_ui`), `aru.editor` (`aru_editor_lib`), maupun `stb_truetype`.
> - **Zero New Third-Party Dependencies:** Seluruh *step-based main loop*, Sparse-Set ECS, serializer teks `ARUCSN 1`, dan `AssetRegistry` dibangun murni di atas C++23 Standard Library, `aru.core`, dan `aru.renderer`.
> - **Zero Exceptions & Zero Virtualism:** Seluruh operasi yang dapat gagal mengembalikan `aru::base::Result<T>` (`std::expected<T, Error>`), seluruh callback memakai *plain function pointer* (tanpa `virtual`, RTTI, `dynamic_cast`, maupun `std::function`), dan seluruh file `.cppm` bebas dari simbol backend OS/GPU.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.engine:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Namespace | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.engine` | [engine/modules/engine/lib.cppm](../../engine/modules/engine/lib.cppm) | — (*facade*) | — | Me-re-export `:App`, `:Behavior`, `:Scene`, `:Serializer`, dan `:Asset` |
| `aru.engine:App` | [app.cppm](../../engine/modules/engine/app.cppm) | [app.cpp](../../engine/sources/engine/app.cpp) | `aru::engine` | `StepStatus`, `FrameContext`, `FixedStepClock`, `AppCallbacks`, `StepApp` |
| `aru.engine:Behavior` | [behavior.cppm](../../engine/modules/engine/behavior.cppm) | [behavior.cpp](../../engine/sources/engine/behavior.cpp) | `aru::engine` | `BehaviorNodeKind` + helper nama/parse/trigger, `behaviorKeyName()`/`tryParseBehaviorKey()`, `BehaviorNode`, `BehaviorEdge`, `BehaviorInputState`, `BehaviorGraph` |
| `aru.engine:Scene` | [scene.cppm](../../engine/modules/engine/scene.cppm) | [scene.cpp](../../engine/sources/engine/scene.cpp) | `aru::engine` | `EntityTag`, `EntityId`, `ComponentPool<T>`, 6 tipe komponen, `PrimitiveMeshKind` + helper nama/parse, `Scene` (termasuk `behaviorGraph()`), `evaluateBehaviorStep()`, `seedDefaultShowcaseScene()` |
| `aru.engine:Serializer` | [serializer.cppm](../../engine/modules/engine/serializer.cppm) | [serializer.cpp](../../engine/sources/engine/serializer.cpp) | `aru::engine` | `serializeSceneToArucsn()`, `deserializeSceneFromArucsn()`, `saveSceneFile()`, `loadSceneFile()` |
| `aru.engine:Asset` | [asset.cppm](../../engine/modules/engine/asset.cppm) | [asset.cpp](../../engine/sources/engine/asset.cpp) | `aru::engine` | `AssetTag`, `AssetId`, `AssetKind`, `AssetStatus`, `AssetRecord`, `AssetRegistry` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    App[":App"]
    Behavior[":Behavior"]
    Scene[":Scene"]
    Serializer[":Serializer"]
    Asset[":Asset"]
    Facade["aru.engine"]
    Aru["aru (runtime facade)"]

    Core --> App
    Core --> Behavior
    Core --> Scene
    Behavior --> Scene
    Core --> Serializer
    Behavior --> Serializer
    Scene --> Serializer
    Core --> Asset
    App --> Facade
    Behavior --> Facade
    Scene --> Facade
    Serializer --> Facade
    Asset --> Facade
    Facade --> Aru
```

Target CMake `aru_engine` menautkan `PUBLIC aru_core aru_renderer` ([engine/CMakeLists.txt](../../engine/CMakeLists.txt)), sehingga proyek game maupun tool cukup menautkan **`aru`** lalu mengimpor facade tunggal:

```cpp
import aru;
```

---

## 2. `aru.engine:App`

Sumber: [app.cppm](../../engine/modules/engine/app.cppm) · Implementasi: [app.cpp](../../engine/sources/engine/app.cpp) · Namespace: `aru::engine`

*Step-based main loop* dan jam simulasi *fixed-timestep* agar siklus hidup aplikasi seragam di loop desktop native maupun target berbasis callback eksternal.

### Enum & Struktur Data

```cpp
enum class StepStatus : uint32_t {
    Continue = 0,
    Exit     = 1
};

struct FrameContext {
    float    deltaSeconds{0.0f};
    float    fixedDeltaSeconds{1.0f / 60.0f};
    double   elapsedSeconds{0.0};
    uint64_t frameIndex{0u};
    uint64_t fixedStepCount{0u};
};

struct FixedStepClock {
    float    fixedDeltaSeconds{1.0f / 60.0f};
    float    maxFrameDeltaSeconds{0.1f};
    uint32_t maxSubStepsPerFrame{4u};
    float    accumulator{0.0f};
    double   elapsedSeconds{0.0};
    uint64_t frameIndex{0u};
    uint64_t totalFixedSteps{0u};

    [[nodiscard]] uint32_t     beginFrame(float rawDeltaSeconds) noexcept;
    [[nodiscard]] float        alpha() const noexcept;
    [[nodiscard]] FrameContext currentContext(float clampedDeltaSeconds) const noexcept;
    void                       reset() noexcept;
};
```

- **Sanitasi & Clamping `FixedStepClock`:**
  - `fixedDeltaSeconds` disanitasi ke default `1.0f / 60.0f` bila non-finite, atau minimum `1.0e-4f`.
  - `maxFrameDeltaSeconds` disanitasi ke default `0.1f` bila non-finite atau `<= 0.0f`.
  - `rawDeltaSeconds` yang non-finite (`NaN`/`±Inf`) atau `<= 0.0f` dijepit ke `0.0f`; nilai besar dijepit ke `maxFrameDeltaSeconds`.
  - `accumulator` non-finite atau negatif direset ke `0.0f`.
  - `beginFrame()` mengeksekusi paling banyak **`maxSubStepsPerFrame` (`4u`)** sub-step per frame untuk mencegah *spiral of death*; sisa `accumulator >= fixedDeltaSeconds` diringkas dengan `std::fmod(accumulator, fixedDeltaSeconds)`.
  - `alpha()` mengembalikan faktor interpolasi `[0.0f, 1.0f]` (`accumulator / fixedDeltaSeconds`).
  - `currentContext(clampedDeltaSeconds)` membentuk snapshot `FrameContext` memakai `clampedDeltaSeconds` yang disanitasi bersama `elapsedSeconds`, `frameIndex`, dan `totalFixedSteps`.
  - `reset()` mengembalikan `accumulator`, `elapsedSeconds`, `frameIndex`, dan `totalFixedSteps` ke nol (pengaturan `fixedDeltaSeconds`, `maxFrameDeltaSeconds`, dan `maxSubStepsPerFrame` dipertahankan).

### `AppCallbacks` & `StepApp`

```cpp
struct AppCallbacks {
    aru::base::Result<void> (*onInit)(void* userState){};
    StepStatus (*onFixedTick)(void* userState, float fixedDeltaSeconds){};
    StepStatus (*onUpdate)(void* userState, const FrameContext& frame){};
    aru::base::Result<void> (*onRender)(void* userState, const FrameContext& frame){};
    void (*onShutdown)(void* userState) noexcept{};
    void* userState{};
};

class StepApp {
    public:
    explicit StepApp(AppCallbacks callbacks, float fixedDeltaSeconds = 1.0f / 60.0f) noexcept;

    [[nodiscard]] aru::base::Result<void>       init();
    [[nodiscard]] aru::base::Result<StepStatus> step(float rawDeltaSeconds);
    void                                        shutdown() noexcept;

    [[nodiscard]] bool                  isInitialized() const noexcept;
    [[nodiscard]] const FixedStepClock& clock() const noexcept;
};
```

- Seluruh callback menggunakan ***plain function pointer*** + `void* userState` (zero `virtual`, zero `std::function`).
- `init()` mereset `stepClock`, memanggil `onInit(userState)` bila tidak null, dan mengembalikan `ErrorCode::InvalidState` bila dipanggil saat sudah terinisialisasi. Bila `onInit` gagal, `isInitialized()` tetap `false`.
- `step(rawDeltaSeconds)` mengembalikan `ErrorCode::InvalidState` bila dipanggil sebelum `init()`. Urutan eksekusi:
  1. `stepClock.beginFrame(rawDeltaSeconds)` untuk menghitung jumlah fixed step.
  2. Loop `onFixedTick(userState, fixedDeltaSeconds)` sebanyak `fixedSteps` — langsung mengembalikan `StepStatus::Exit` tanpa memanggil `onUpdate`/`onRender` bila callback mengembalikan `Exit`.
  3. `onUpdate(userState, frame)` — langsung mengembalikan `StepStatus::Exit` tanpa memanggil `onRender` bila callback mengembalikan `Exit`.
  4. `onRender(userState, frame)` — meneruskan error `std::unexpected` bila gagal.
  5. Mengembalikan `StepStatus::Continue`.
- `shutdown()` bersifat `noexcept` dan aman dipanggil berulang kali (menjadi *no-op* bila belum/sudah tidak aktif).

---

## 3. `aru.engine:Behavior` *(Phase 7B)*

Sumber: [behavior.cppm](../../engine/modules/engine/behavior.cppm) · Implementasi: [behavior.cpp](../../engine/sources/engine/behavior.cpp) · Namespace: `aru::engine`

*Data-driven visual behavior graph* berbasis DAG bebas siklus (*zero exceptions*, *zero `virtual`/RTTI/`std::function`*) dengan waktu kompilasi ulang **0 ms** saat diuji di Editor `Preview` maupun runtime `aru_sandbox.exe --scene`.

### Enum `BehaviorNodeKind` & Helper Nama / Parse / Key

```cpp
enum class BehaviorNodeKind : uint32_t {
    OnPlay        = 0,
    OnTick        = 1,
    OnKeyHeld     = 2,
    OnKeyPressed  = 3,
    RotateEntity  = 4,
    MoveEntity    = 5,
    OrbitAround   = 6,
    PulseScale    = 7,
    SetColor      = 8,
    ToggleVisible = 9
};

[[nodiscard]] constexpr bool             isBehaviorTrigger(BehaviorNodeKind kind) noexcept;
[[nodiscard]] constexpr std::string_view behaviorNodeKindName(BehaviorNodeKind kind) noexcept;
[[nodiscard]] constexpr bool             tryParseBehaviorNodeKind(std::string_view name, BehaviorNodeKind& outKind) noexcept;
[[nodiscard]] constexpr BehaviorNodeKind parseBehaviorNodeKind(std::string_view name) noexcept;

[[nodiscard]] constexpr std::string_view behaviorKeyName(aru::windowing::KeyCode key) noexcept;
[[nodiscard]] constexpr bool             tryParseBehaviorKey(std::string_view name, aru::windowing::KeyCode& outKey) noexcept;
```

- `isBehaviorTrigger()` mengembalikan `true` untuk `OnPlay`, `OnTick`, `OnKeyHeld`, dan `OnKeyPressed`, serta `false` untuk 6 node aksi (`RotateEntity`, `MoveEntity`, `OrbitAround`, `PulseScale`, `SetColor`, `ToggleVisible`).
- `parseBehaviorNodeKind()` mengembalikan `BehaviorNodeKind::OnTick` bila nama tidak dikenali; gunakan `tryParseBehaviorNodeKind()` untuk validasi ketat (dipakai serializer `.arucsn`).
- `behaviorKeyName()` / `tryParseBehaviorKey()` mendukung 17 tombol: `Space`, `W`, `A`, `S`, `D`, `Q`, `E`, `Up`, `Down`, `Left`, `Right`, `Enter`, `Escape`, `Num1`, `Num2`, `Num3`, dan `Num4` (fallback `behaviorKeyName()` ke `"Space"`).

### `BehaviorNode`, `BehaviorEdge`, `BehaviorInputState`, & `BehaviorGraph`

```cpp
struct BehaviorNode {
    uint32_t                id{0u};
    BehaviorNodeKind        kind{BehaviorNodeKind::OnTick};
    uint64_t                targetEntityUid{0u};
    aru::windowing::KeyCode key{aru::windowing::KeyCode::Space};
    aru::math::Vec3         vecParam{0.0f, 1.0f, 0.0f};
    aru::math::Vec4         colorParam{1.0f, 0.55f, 0.20f, 1.0f};
    float                   scalarA{1.0f};
    float                   scalarB{0.25f};
    aru::math::Vec2         editorPosition{24.0f, 24.0f};
    bool                    enabled{true};
};

struct BehaviorEdge {
    uint32_t fromNodeId{0u};
    uint32_t toNodeId{0u};

    [[nodiscard]] constexpr bool operator==(const BehaviorEdge&) const noexcept = default;
};

struct BehaviorInputState {
    std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keysDown{};
    std::array<bool, static_cast<size_t>(aru::windowing::KeyCode::Count)> keysPressed{};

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
    bool     removeNode(uint32_t nodeId) noexcept;
    bool     connect(uint32_t fromNodeId, uint32_t toNodeId);
    bool     disconnect(uint32_t fromNodeId, uint32_t toNodeId) noexcept;

    [[nodiscard]] BehaviorNode*                 findNode(uint32_t nodeId) noexcept;
    [[nodiscard]] const BehaviorNode*           findNode(uint32_t nodeId) const noexcept;
    [[nodiscard]] std::span<const BehaviorNode> nodes() const noexcept;
    [[nodiscard]] std::span<const BehaviorEdge> edges() const noexcept;
    [[nodiscard]] size_t                        nodeCount() const noexcept;
    [[nodiscard]] size_t                        edgeCount() const noexcept;

    void clear() noexcept;
    void swap(BehaviorGraph& other) noexcept;
};
```

- **Invarian DAG `BehaviorGraph`:**
  - `addNode()` / `addNodeWithId()` mengalokasikan ID positif unik bila `id == 0u` atau sudah terpakai dan menjaga `nextNodeId` selalu lebih tinggi dari ID maksimum yang ada.
  - `removeNode(nodeId)` menghapus node sekaligus seluruh *incident edge* (masuk maupun keluar) yang merujuk `nodeId`.
  - `connect(fromNodeId, toNodeId)` menolak ID nol, *self-loop*, node yang tidak ada, edge duplikat, dan **setiap koneksi yang membentuk siklus** (pemeriksaan BFS `wouldCreateCycle()`).
- **Input-Latching `BehaviorInputState` (`latchFromInputState()` & `clearPressed()`):**
  - `latchFromInputState(input)` menyalin status `keysDown` terbaru dari `aru::windowing::InputState` dan me-*latch* `keysPressed[i] = true` secara *sticky* (tidak mengosongkan *edge* yang sudah tertahan) untuk setiap tombol yang sedang `isKeyPressed()`.
  - `clearPressed()` hanya mengosongkan array `keysPressed` sambil mempertahankan status *held* `keysDown`.
  - Pola ini menjamin konsumsi *edge* `OnKeyPressed` **tepat satu kali (*exactly-once*)** di loop *fixed-timestep*: pada frame `0` sub-step (mis. >60 Hz), tekanan tombol tetap tertahan di `keysPressed` hingga sub-step berikutnya berjalan, lalu dibersihkan tepat setelah sub-step pertama selesai mengeksekusi `evaluateBehaviorStep()` sehingga tidak hilang di >60 Hz dan tidak terpicu ganda pada frame multi-substep.
  - `fromInputState(input)` tetap tersedia untuk snapshot satu frame tanpa *latching* lintas frame.
- **Makna Parameter Aksi (`executeBehaviorAction()`):**
  - `RotateEntity`: `rotationEuler += vecParam * (scalarA * fixedDeltaSeconds)`.
  - `MoveEntity`: `position += vecParam * (scalarA * fixedDeltaSeconds)`.
  - `OrbitAround`: orbit melingkar di sekitar `vecParam` dengan radius `scalarA`, kecepatan sudut `scalarB`, dan osilasi vertikal `0.35f * sin(elapsedSeconds * 1.6f)`.
  - `PulseScale`: skala seragam `max(0.1f, scalarA + scalarB * sin(elapsedSeconds * 4.0f))`.
  - `SetColor`: menimpa `color` pada `MeshRendererComponent` dan/atau `SpriteRendererComponent` milik target.
  - `ToggleVisible`: membalik `visible` pada `MeshRendererComponent` dan/atau `SpriteRendererComponent` milik target.

---

## 4. `aru.engine:Scene`

Sumber: [scene.cppm](../../engine/modules/engine/scene.cppm) · Implementasi: [scene.cpp](../../engine/sources/engine/scene.cpp) · Namespace: `aru::engine`

Implementasi **Sparse-Set ECS** ringan buatan sendiri dengan handle generasi anti-*use-after-free*, UID stabil untuk serialisasi/Undo, dan hierarki transform parent-child.

### Handle Entitas & Sparse-Set `ComponentPool<T>`

```cpp
struct EntityTag {};
using EntityId = aru::base::GenerationalHandle<EntityTag>;

template <typename T>
class ComponentPool {
    public:
    ComponentPool() = default;

    T*                                        emplace(EntityId entity, T value);
    [[nodiscard]] bool                        has(EntityId entity) const noexcept;
    [[nodiscard]] T*                          get(EntityId entity) noexcept;
    [[nodiscard]] const T*                    get(EntityId entity) const noexcept;
    bool                                      remove(EntityId entity) noexcept;
    void                                      clear() noexcept;
    void                                      swap(ComponentPool& other) noexcept;

    [[nodiscard]] size_t                      size() const noexcept;
    [[nodiscard]] bool                        empty() const noexcept;
    [[nodiscard]] std::span<const EntityId>   entities() const noexcept;
    [[nodiscard]] std::span<T>                data() noexcept;
    [[nodiscard]] std::span<const T>          data() const noexcept;
};
```

- `emplace(entity, value)` menyisipkan atau menimpa komponen bila `entity` valid dan mengembalikan pointer `T*` ke slot dense (atau `nullptr` bila `entity` tidak valid atau indeks sedang ditempati generasi lain).
- `has(entity)` dan `get(entity)` memvalidasi **baik `index` maupun `generation`** (`denseEntities[sparse[entity.index]] == entity`) sehingga *stale handle* selalu ditolak walau slot indeks telah dipakai ulang (*ABA protection*).
- `remove(entity)` menghapus dalam waktu **$O(1)$ swap-and-pop** dengan memindahkan elemen terakhir array dense ke slot yang dihapus lalu memperbarui indeks sparse elemen yang dipindahkan.
- `entities()` dan `data()` mengembalikan `std::span` kontigu berindeks sejajar untuk iterasi ramah cache.
- `clear()` mengosongkan seluruh buffer sparse & dense; `swap(other)` menukar isi pool dalam `noexcept`.

### 6 Tipe Komponen & `PrimitiveMeshKind`

```cpp
struct NameComponent {
    std::string name{};
};

struct TransformComponent {
    aru::math::Vec3 position{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 rotationEuler{0.0f, 0.0f, 0.0f};
    aru::math::Vec3 scale{1.0f, 1.0f, 1.0f};
    EntityId        parent{};

    [[nodiscard]] aru::math::Mat4 localMatrix() const noexcept;
};

enum class PrimitiveMeshKind : uint32_t {
    None    = 0,
    Pyramid = 1,
    Cube    = 2,
    Sphere  = 3,
    Plane   = 4
};

[[nodiscard]] constexpr std::string_view  primitiveMeshKindName(PrimitiveMeshKind kind) noexcept;
[[nodiscard]] constexpr PrimitiveMeshKind parsePrimitiveMeshKind(std::string_view name) noexcept;

struct MeshRendererComponent {
    PrimitiveMeshKind meshKind{PrimitiveMeshKind::Cube};
    aru::math::Vec4   color{1.0f, 1.0f, 1.0f, 1.0f};
    aru::math::Vec4   rimColor{0.40f, 0.72f, 1.0f, 0.45f};
    float             rimPower{3.0f};
    bool              visible{true};
    float             spinSpeed{0.0f};
};

struct SpriteRendererComponent {
    aru::math::Vec2 size{128.0f, 128.0f};
    aru::math::Vec2 origin{0.5f, 0.5f};
    aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    float           sortLayer{0.0f};
    bool            useIconTexture{false};
    bool            visible{true};
};

struct CameraComponent {
    float fovYRadians{0.78539816f};
    float nearPlane{0.1f};
    float farPlane{200.0f};
    bool  primary{true};
};

struct LightComponent {
    aru::math::Vec3 direction{-0.45f, -0.82f, -0.35f};
    float           intensity{1.15f};
    aru::math::Vec4 skyColor{0.34f, 0.44f, 0.62f, 1.0f};
    aru::math::Vec4 groundColor{0.11f, 0.10f, 0.14f, 1.0f};
    bool            enabled{true};
};
```

- `TransformComponent::localMatrix()` menyusun transformasi `translate(position) * Quat::fromEuler(rotationEuler.x, rotationEuler.y, rotationEuler.z).toMat4() * scale(scale)`.
- `primitiveMeshKindName()` mengembalikan `"Pyramid"`, `"Cube"`, `"Sphere"`, `"Plane"`, atau `"None"`; `parsePrimitiveMeshKind()` menerima nama yang sama secara *case-sensitive* dan mengembalikan `PrimitiveMeshKind::None` untuk nilai tak dikenal.

### Kelas `Scene` & `seedDefaultShowcaseScene()`

```cpp
class Scene {
    public:
    Scene() = default;

    EntityId createEntity(std::string_view name = "Entity");
    EntityId createEntityWithUid(uint64_t uid, std::string_view name = "Entity");
    bool     destroyEntity(EntityId entity) noexcept;

    [[nodiscard]] bool                      isAlive(EntityId entity) const noexcept;
    [[nodiscard]] uint64_t                  entityUid(EntityId entity) const noexcept;
    [[nodiscard]] EntityId                  findEntityByUid(uint64_t uid) const noexcept;
    [[nodiscard]] EntityId                  findEntityByName(std::string_view name) const noexcept;
    [[nodiscard]] size_t                    entityCount() const noexcept;
    [[nodiscard]] std::span<const EntityId> entities() const noexcept;
    void                                    clear() noexcept;
    void                                    swap(Scene& other) noexcept;

    bool                          setParent(EntityId child, EntityId parent) noexcept;
    [[nodiscard]] aru::math::Mat4 worldMatrix(EntityId entity) const noexcept;
    [[nodiscard]] aru::math::Vec3 worldPosition(EntityId entity) const noexcept;

    [[nodiscard]] ComponentPool<NameComponent>&                 names() noexcept;
    [[nodiscard]] const ComponentPool<NameComponent>&           names() const noexcept;
    [[nodiscard]] ComponentPool<TransformComponent>&            transforms() noexcept;
    [[nodiscard]] const ComponentPool<TransformComponent>&      transforms() const noexcept;
    [[nodiscard]] ComponentPool<MeshRendererComponent>&         meshRenderers() noexcept;
    [[nodiscard]] const ComponentPool<MeshRendererComponent>&   meshRenderers() const noexcept;
    [[nodiscard]] ComponentPool<SpriteRendererComponent>&       spriteRenderers() noexcept;
    [[nodiscard]] const ComponentPool<SpriteRendererComponent>& spriteRenderers() const noexcept;
    [[nodiscard]] ComponentPool<CameraComponent>&               cameras() noexcept;
    [[nodiscard]] const ComponentPool<CameraComponent>&         cameras() const noexcept;
    [[nodiscard]] ComponentPool<LightComponent>&                lights() noexcept;
    [[nodiscard]] const ComponentPool<LightComponent>&          lights() const noexcept;

    bool setName(EntityId entity, std::string_view name);
    bool addMeshRenderer(EntityId entity, const MeshRendererComponent& component);
    bool addSpriteRenderer(EntityId entity, const SpriteRendererComponent& component);
    bool addCamera(EntityId entity, const CameraComponent& component);
    bool addLight(EntityId entity, const LightComponent& component);

    [[nodiscard]] BehaviorGraph&       behaviorGraph() noexcept;
    [[nodiscard]] const BehaviorGraph& behaviorGraph() const noexcept;
};

uint32_t evaluateBehaviorStep(
    Scene&                    scene,
    const BehaviorInputState& input,
    float                     fixedDeltaSeconds,
    float                     elapsedSeconds,
    bool                      justEnteredPlay
) noexcept;

void seedDefaultShowcaseScene(Scene& scene);
```

- **Evaluasi Graf (`evaluateBehaviorStep()`, dideklarasikan di `scene.cppm` dan diimplementasikan di `behavior.cpp`):**
  - Menangani input `fixedDeltaSeconds` / `elapsedSeconds` non-finite secara aman (fallback `0.0f`).
  - Memeriksa setiap node trigger yang `enabled == true`: `OnPlay` (aktif saat `justEnteredPlay`), `OnTick` (aktif setiap step), `OnKeyHeld` (`input.isKeyDown(key)`), dan `OnKeyPressed` (`input.isKeyPressed(key)`).
  - Menelusuri node aksi hilir secara BFS (menghormati `visited`, melewati node yang `enabled == false` atau bertipe trigger lain) dan mengembalikan jumlah aksi yang berhasil dieksekusi (`uint32_t`).
- **Lifecycle & UID Stabil:**
  - `createEntity()` / `createEntityWithUid()` otomatis menambahkan `NameComponent` dan `TransformComponent`. Bila `uid == 0u` atau sudah terpakai, engine mengalokasikan UID unik baru dari counter `nextUid`.
  - `destroyEntity()` menghapus komponen entitas di keenam pool, **melepaskan (*detach*) semua entitas anak** yang memiliki `parent == entity` (`transform.parent = {}`), menaikkan `generation` slot (skip `invalidGeneration = 0u`), dan memasukkan indeks ke `freeIndices`.
  - `clear()` mengosongkan seluruh pool, `behavior` (`BehaviorGraph`), dan daftar hidup, **menaikkan `generation` setiap slot yang sebelumnya hidup** agar semua handle lama langsung tidak valid, membangun ulang `freeIndices`, dan mereset `nextUid = 1u`.
  - `swap()` menukar seluruh state scene (slot, pool, UID counter, dan `behavior`) secara `noexcept` — digunakan untuk commit transaksional saat deserialisasi maupun restore snapshot `Preview`.
- **Hierarki Transform & Catatan Kedalaman:**
  - `setParent(child, parent)` menolak `child` mati, `parent` mati, *self-parent*, dan siklus parent-child dengan batas **`maxParentCycleCheckDepth = 64u`**. Mengirim `EntityId{}` sebagai `parent` melepaskan `child` ke root.
  - `worldMatrix(entity)` mengalikan matriks lokal dari entitas ke root dengan batas **`maxWorldMatrixDepth = 32u`**; `worldPosition(entity)` mengambil kolom translasi `(world[3].x, world[3].y, world[3].z)`.
  - > **Catatan Non-Blocking:** `maxParentCycleCheckDepth` bernilai **`64u`** sementara `maxWorldMatrixDepth` bernilai **`32u`**. Rantai parent yang sah hingga kedalaman 33–64 tetap diizinkan oleh `setParent()`, namun komposisi `worldMatrix()`/`worldPosition()` akan berhenti pada 32 leluhur.
- **`seedDefaultShowcaseScene(Scene& scene)`** membersihkan scene lalu mengisi **6 entitas default**, **7 behavior nodes**, dan **4 behavior edges**:

| # | Nama Entitas | Komponen Tambahan | Posisi / Parameter Utama |
| :--- | :--- | :--- | :--- |
| 1 | `Pyramid3D` | `MeshRendererComponent` (`Pyramid`) | `position = (0.0, 0.4, 0.0)`, `spinSpeed = 0.75f` |
| 2 | `PedestalCube` | `MeshRendererComponent` (`Cube`) | `position = (0.0, 0.2, 0.0)`, `scale = (1.8, 0.4, 1.8)`, `spinSpeed = 0.0f` |
| 3 | `OrbitSphere` | `MeshRendererComponent` (`Sphere`) | `position = (1.55, 1.05, 0.0)`, `spinSpeed = 0.9f` |
| 4 | `MainCamera` | `CameraComponent` | `position = (0.0, 2.5, 5.5)`, `primary = true` |
| 5 | `SunLight` | `LightComponent` | `position = (0.0, 5.0, 0.0)`, default lighting |
| 6 | `HeroSprite` | `SpriteRendererComponent` | `position = (0.0, 0.0, 0.0)`, `size = (160, 160)`, `sortLayer = 2.0f`, `useIconTexture = true` |

  - **Graf Perilaku Default (`7` node, `4` edge):**
    1. `OnTick` → `RotateEntity` (`Pyramid3D`, `vecParam = (0, 1, 0)`, `scalarA = 0.85f`)
    2. `OnTick` → `OrbitAround` (`OrbitSphere`, `vecParam = (0, 1.05, 0)`, `scalarA = 1.55f`, `scalarB = 0.90f`)
    3. `OnKeyHeld` (`W`) → `MoveEntity` (`Pyramid3D`, `vecParam = (0, 0, -1)`, `scalarA = 2.0f`)
    4. `OnKeyPressed` (`Space`) → `ToggleVisible` (`OrbitSphere`)

---

## 5. `aru.engine:Serializer`

Sumber: [serializer.cppm](../../engine/modules/engine/serializer.cppm) · Implementasi: [serializer.cpp](../../engine/sources/engine/serializer.cpp) · Namespace: `aru::engine`

Serializer/deserializer teks deterministik berformat **`ARUCSN 1`** (ekstensi default `.arucsn`) tanpa dependensi parser eksternal dan tanpa C++ exceptions.

### Fungsi Publik

```cpp
[[nodiscard]] std::string             serializeSceneToArucsn(const Scene& scene, std::string_view sceneName = "Untitled");
[[nodiscard]] aru::base::Result<void> deserializeSceneFromArucsn(std::string_view text, Scene& outScene, std::string* outSceneName = nullptr);
[[nodiscard]] aru::base::Result<void> saveSceneFile(const Scene& scene, std::string_view filePath, std::string_view sceneName = "Untitled");
[[nodiscard]] aru::base::Result<void> loadSceneFile(std::string_view filePath, Scene& outScene, std::string* outSceneName = nullptr);
```

### Spesifikasi Format Teks `ARUCSN 1`

- Baris pertama non-komentar wajib tepat `ARUCSN 1`. Baris kosong dan baris yang diawali `#` diabaikan.
- Karakter newline (`\r`, `\n`) disaring dari nilai string satu baris (`name`).
- Bagian **`[scene]`**:
  - `name` — nama scene satu baris.
- Bagian **`[entity <uid>]`** (`<uid>` integer positif unik; duplikasi UID ditolak):

| Kelompok | Key | Tipe Nilai |
| :--- | :--- | :--- |
| Identitas & Hierarki | `name` | string satu baris |
| Identitas & Hierarki | `parent` | `uint64_t` (`0` = tanpa parent; UID harus ada di file) |
| Transform | `transform.pos`, `transform.rot`, `transform.scale` | `float, float, float` |
| Mesh Renderer | `mesh.kind` | `None` / `Pyramid` / `Cube` / `Sphere` / `Plane` (ketat) |
| Mesh Renderer | `mesh.color`, `mesh.rimColor` | `float, float, float, float` |
| Mesh Renderer | `mesh.rimPower`, `mesh.spinSpeed` | `float` |
| Mesh Renderer | `mesh.visible` | `true` / `false` (atau `1` / `0`) |
| Sprite Renderer | `sprite.size`, `sprite.origin` | `float, float` |
| Sprite Renderer | `sprite.color` | `float, float, float, float` |
| Sprite Renderer | `sprite.sortLayer` | `float` |
| Sprite Renderer | `sprite.useIcon`, `sprite.visible` | `true` / `false` (atau `1` / `0`) |
| Camera | `camera.fovY`, `camera.near`, `camera.far` | `float` |
| Camera | `camera.primary` | `true` / `false` (atau `1` / `0`) |
| Light | `light.dir` | `float, float, float` |
| Light | `light.intensity` | `float` |
| Light | `light.sky`, `light.ground` | `float, float, float, float` |
| Light | `light.enabled` | `true` / `false` (atau `1` / `0`) |

- Bagian **`[behavior_node <id>]`** (`<id>` `uint32_t` positif unik; duplikasi ID ditolak) *(Phase 7B)*:

| Key | Tipe Nilai | Keterangan |
| :--- | :--- | :--- |
| `kind` | `BehaviorNodeKind` | Divalidasi ketat via `tryParseBehaviorNodeKind()` |
| `target` | `uint64_t` | `targetEntityUid` (`0` = tanpa target) |
| `key` | `KeyCode` | Divalidasi ketat via `tryParseBehaviorKey()` |
| `vec` | `float, float, float` | `vecParam` (axis rotasi / arah gerak / pusat orbit) |
| `color` | `float, float, float, float` | `colorParam` (RGBA untuk `SetColor`) |
| `scalarA`, `scalarB` | `float` | Parameter skalar node |
| `pos` | `float, float` | `editorPosition` di kanvas *Visual Behavior* |
| `enabled` | `true` / `false` (atau `1` / `0`) | Status aktif node |

- Bagian **`[behavior_edge]`** *(Phase 7B)*:
  - `from` — `uint32_t` positif (`fromNodeId`).
  - `to` — `uint32_t` positif (`toNodeId`).
  - Seluruh edge divalidasi dan disambungkan **setelah** semua node terbaca; edge tidak valid, duplikat, atau siklik ditolak secara transaksional.
- **Kompatibilitas Mundur Phase 7A:** File `.arucsn` lama yang hanya berisi `[scene]` dan `[entity <uid>]` tetap dimuat 100% tanpa error (`BehaviorGraph` kosong).
- **Deserialisasi Transaksional:** Seluruh proses parsing membangun ke `Scene tempScene{}` sementara, lalu menautkan semua relasi `parent` dan `behavior_edge` setelah seluruh entitas dan node selesai dibaca. **`outScene.swap(tempScene)` dan pembaruan `*outSceneName` hanya terjadi jika 100% baris valid**; bila terjadi kesalahan (header salah, UID/node ID duplikat/nol, key tidak dikenal, float non-finite/format salah, `mesh.kind`/`kind`/`key` tidak dikenal, parent hilang, siklus parent, atau edge perilaku tidak valid/duplikat/siklik), fungsi mengembalikan `ErrorCode::InvalidArgument` tanpa memodifikasi `outScene` maupun `outSceneName`.
- **I/O File:** `saveSceneFile()` dan `loadSceneFile()` mengembalikan `ErrorCode::InvalidArgument` untuk path kosong dan `ErrorCode::IoFailure` saat gagal membuka, membaca, atau menulis file penuh.
- **Parsing Angka *Locale-Independent*:** Penulisan memakai `std::to_chars` dan parsing memakai **`std::from_chars`** (integer maupun float, menggantikan `std::strtof` dari Phase 7A), sehingga format `.arucsn` konsisten lintas locale OS.

---

## 6. `aru.engine:Asset`

Sumber: [asset.cppm](../../engine/modules/engine/asset.cppm) · Implementasi: [asset.cpp](../../engine/sources/engine/asset.cpp) · Namespace: `aru::engine`

Registri asset berbasis `aru::base::ResourcePool<AssetRecord, AssetTag>` dengan antarmuka I/O siap sinkron maupun asinkron (antrean `Pending` → `Ready` / `Failed`).

```cpp
struct AssetTag {};
using AssetId = aru::base::GenerationalHandle<AssetTag>;

enum class AssetKind : uint32_t {
    Binary      = 0,
    Text        = 1,
    Scene       = 2,
    ShaderSpirv = 3,
    Image       = 4
};

enum class AssetStatus : uint32_t {
    Pending = 0,
    Ready   = 1,
    Failed  = 2
};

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

    [[nodiscard]] AssetId                    requestLoad(AssetKind kind, std::string_view uri, bool forceReload = false);
    uint32_t                                 pollPending(uint32_t maxRequests = 8u);
    [[nodiscard]] AssetId                    loadSync(AssetKind kind, std::string_view uri, bool forceReload = false);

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

- **`requestLoad(kind, uri, forceReload = false)`:**
  - Deduplikasi berdasarkan pasangan `(kind, uri)`. Bila sudah terdaftar dan `forceReload == false`, mengembalikan `AssetId` yang sama tanpa menambah entri antrean.
  - Bila sudah terdaftar dan `forceReload == true`, status direset ke `Pending`, `bytes` & `error` dikosongkan, dan `AssetId` dimasukkan ke `pendingQueue` hanya bila belum ada di antrean.
- **`pollPending(maxRequests = 8u)`:** memproses hingga `maxRequests` item dari depan `pendingQueue` menggunakan pembacaan file biner, mengubah status menjadi `Ready` atau `Failed` (`ErrorCode::InvalidArgument` untuk URI kosong, `ErrorCode::IoFailure` untuk file tidak ditemukan/gagal dibaca), dan mengembalikan jumlah permintaan yang diproses.
- **`loadSync(kind, uri, forceReload = false)`:** memanggil `requestLoad()` lalu langsung menyelesaikan pemuatan bila status masih `Pending` dan menghapus ID dari `pendingQueue`.
- **Akses Aman Generasi:** `status()` mengembalikan `AssetStatus::Failed` untuk handle mati/tidak valid; `bytes()` dan `text()` mengembalikan span/view kosong kecuali status `Ready`; `error()` mengembalikan `nullptr` kecuali handle hidup dan berstatus `Failed`.
- **`unload(id)`** menghancurkan slot di `ResourcePool` (menaikkan generasi sehingga handle lama langsung basi) dan menghapus ID dari `pendingQueue`. **`clear()`** membersihkan seluruh asset dan antrean pending.

---

## 7. Contoh Penggunaan *Headless* (`import aru;`)

```cpp
#include <cstdint>
#include <string>

import aru;

namespace {
    struct DemoState {
        aru::engine::Scene scene{};
        uint32_t           ticks{0u};
    };

    aru::base::Result<void> onInit(void* userState) {
        auto* state = static_cast<DemoState*>(userState);
        aru::engine::seedDefaultShowcaseScene(state->scene);
        return {};
    }

    aru::engine::StepStatus onFixedTick(void* userState, float /*fixedDt*/) {
        auto* state = static_cast<DemoState*>(userState);
        ++state->ticks;
        return aru::engine::StepStatus::Continue;
    }

    aru::engine::StepStatus onUpdate(void* /*userState*/, const aru::engine::FrameContext& /*frame*/) {
        return aru::engine::StepStatus::Continue;
    }
}

int main() {
    DemoState            state{};
    aru::engine::StepApp app{aru::engine::AppCallbacks{
        .onInit      = &onInit,
        .onFixedTick = &onFixedTick,
        .onUpdate    = &onUpdate,
        .userState   = &state
    }};

    if (!app.init().has_value()) {
        return 1;
    }
    const auto stepResult = app.step(1.0f / 60.0f);
    if (!stepResult.has_value()) {
        app.shutdown();
        return 1;
    }

    const std::string saved = aru::engine::serializeSceneToArucsn(state.scene, "HeadlessDemo");
    aru::engine::Scene restored{};
    std::string        restoredName{};
    const auto         loadResult = aru::engine::deserializeSceneFromArucsn(saved, restored, &restoredName);
    app.shutdown();

    return (loadResult.has_value() && restored.entityCount() == 6u) ? 0 : 1;
}
```

---

## 8. Status Verifikasi

- **Unit test *headless* ([tests/engine_tests.cpp](../../tests/engine_tests.cpp), `aru_engine_tests`):** **7/7 PASS** (100% *headless* tanpa window maupun GPU):
  1. `engine.FixedStepClock and StepApp lifecycle` — sanitasi NaN/Inf/negatif, clamp `maxFrameDeltaSeconds` & cap `maxSubStepsPerFrame = 4`, `alpha()`, kegagalan `onInit`, guard double-`init`/`step` sebelum `init`, propagasi `StepStatus::Exit`, dan `shutdown()` idempoten.
  2. `engine.Scene Sparse-Set ECS, hierarchy, and stale handles` — deteksi *stale handle* & ABA reuse, integritas *swap-and-pop* `ComponentPool`, UID eksplisit/duplikat/nol, komposisi `worldMatrix`/`worldPosition`, penolakan *self-parent* & siklus, *detach* anak saat `destroyEntity()`, `clear()` menaikkan generasi, dan `seedDefaultShowcaseScene()` (6 entitas, 7 behavior nodes, 4 edges).
  3. `engine.Arucsn Serializer round-trip and error resilience` — round-trip seluruh komponen & parent link, penolakan transaksional tanpa mutasi `outScene` untuk kasus input korup, serta `saveSceneFile()`/`loadSceneFile()` di `%TEMP%` dengan cleanup otomatis.
  4. `engine.AssetRegistry async-ready IO lifecycle` — `requestLoad()` deduplikasi & `forceReload` tanpa duplikasi antrean, `pollPending()`, kegagalan URI kosong/file hilang, serta `unload()` handle pending.
  5. `engine.BehaviorGraph DAG invariants and evaluateBehaviorStep` *(Phase 7B)* — `addNodeWithId()`, penghapusan edge saat `removeNode()`, penolakan *self-loop*/duplikat/siklus, serta evaluasi `OnPlay`, `OnTick`, `OnKeyHeld`, `OnKeyPressed`, dan keenam node aksi.
  6. `engine.Arucsn behavior round-trip and Phase 7A backward compat` *(Phase 7B)* — round-trip `[behavior_node <id>]` & `[behavior_edge]`, penolakan transaksional edge korup/siklik, serta kompatibilitas mundur file `.arucsn` Phase 7A tanpa bagian perilaku.
  7. `engine.BehaviorInputState latchFromInputState and clearPressed` *(Phase 7B)* — retensi *edge* `OnKeyPressed` melewati frame `0` sub-step (>60 Hz), konsumsi *exactly-once* pada frame `3` sub-step sambil menjaga status `keysDown`, serta transisi `KeyDown`/`KeyUp` tombol `W` dan `Space`.
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada `StepApp`, `FixedStepClock`, `FrameContext`, `AppCallbacks`, `Scene`, keenam struct komponen, dan `AssetRegistry`.

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Blueprint Alur Aplikasi](../app-flow.md) — Alur *Editing*, `Preview/Pause/Stop`, `Play Scene` standalone, & *dirty flag*
- [Referensi API Base](base.md) — `GenerationalHandle`, `ResourcePool`, `Result<T>`, & `Error`
- [Referensi API Math](math.md) — `Vec2`, `Vec3`, `Vec4`, `Mat4`, & `Quat`
- [Referensi API Renderer](renderer.md) — `RenderGraph`, `render2d.*`, & `render3d.*`
- [Referensi API Editor](editor.md) — Migrasi ECS `EditorWorkspaceState`, undo/redo entitas & *Visual Behavior*, `.arucsn`, & ray-picking
- [Arsitektur Besar](../architecture.md) — Diagram layer runtime & posisi `aru.engine` dalam facade `aru`
- [Panduan Build](../building.md) — Target `aru_engine` & test `aru_engine_tests`
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 7B & rencana Phase 7C–7D
