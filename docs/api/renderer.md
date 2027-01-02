# Referensi API Renderer — `aru.renderer`

Dokumen ini adalah referensi API resmi untuk primary module **`aru.renderer`** (target pustaka CMake **`aru_renderer`**). Seluruh deklarasi, nilai default, struktur data, enum, ukuran layout GPU, dan signature di bawah mengacu langsung pada implementasi aktual **C++26 GCC** pasca-refaktor *single pinned `class T` + caller-owned RAII `Handle<T>`*.

> **Konvensi & Isolasi Dependensi Utama:**
> - Primary module adalah **`aru.renderer`** dengan tiga subnamespace: **`aru::renderer`** (graf pass), **`aru::render2d`** (kamera, tekstur, & sprite batch 2D), dan **`aru::render3d`** (kamera orbit, mesh prosedural, & renderer 3D *stylized*) — tanpa prefiks `core::`.
> - **`aru.renderer` diekspor ulang oleh facade publik `aru`** ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) bersama `aru.core` dan `aru.engine`. Target runtime **`aru`** dan **`aru_sandbox.exe`** tetap memiliki **0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`.
> - Penamaan: `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (seluruh variabel, konstanta modul, parameter, member privat, & field struct publik).
> - **`stb_image.h` terisolasi penuh** di dalam satu translation unit implementasi ([engine/sources/renderer/stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp)) dengan *warning suppression* lokal (`-w`) dan `stbi_set_flip_vertically_on_load(0)`.
> - **Zero Exceptions & Zero Virtualism:** Seluruh operasi yang dapat gagal mengembalikan `aru::base::Result<T>`, tanpa `throw`/`try`/`catch`, `virtual`, RTTI, maupun `std::function`.

---

## 1. Ringkasan Modul & Pemetaan File

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Namespace | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.renderer` | [engine/modules/renderer/lib.cppm](../../engine/modules/renderer/lib.cppm) | — (*facade*) | — | Me-re-export `:graph.{RenderGraph,FrameProfiler}`, `:particles.ParticleSystem`, `:postfx.PostProcessor`, `:render2d.{Camera2D,Texture2D,SpriteBatch,SpriteAnim,Tilemap}`, `:render3d.{Camera3D,Mesh,Animation,Gltf,Renderer3D}` |
| `aru.renderer:graph.RenderGraph` | [render_graph.cppm](../../engine/modules/renderer/graph/render_graph.cppm) | [render_graph.cpp](../../engine/sources/renderer/graph/render_graph.cpp) | `aru::renderer` | `RenderPassId`, `invalid_render_pass_id`, `RenderPassKind`, `renderPassKindName()`, `RenderPassDesc`, `RenderPassInfo` (+ `cpu_time_ms`/`gpu_time_ms`), `RenderGraph` |
| `aru.renderer:graph.FrameProfiler` | [frame_profiler.cppm](../../engine/modules/renderer/graph/frame_profiler.cppm) | [frame_profiler.cpp](../../engine/sources/renderer/graph/frame_profiler.cpp) | `aru::renderer` | `PassTimingResult`, `FrameProfileSnapshot`, `FrameProfilerDesc`, *single pinned class* `FrameProfiler`, `FrameProfilerHandle`, `createFrameProfiler()` |
| `aru.renderer:particles.ParticleSystem` | [particle_system.cppm](../../engine/modules/renderer/particles/particle_system.cppm) | [particle_system.cpp](../../engine/sources/renderer/particles/particle_system.cpp) | `aru::renderer` | `ParticleShape`, `ParticleEmitterDesc`, `Particle`, `ParticleSystem` (*xorshift32*, *swap-and-pop*), *single pinned class* `ParticleRenderer`, `createParticleRenderer()` (`shaders/particle.slang`) |
| `aru.renderer:postfx.PostProcessor` | [post_processor.cppm](../../engine/modules/renderer/postfx/post_processor.cppm) | [post_processor.cpp](../../engine/sources/renderer/postfx/post_processor.cpp) | `aru::renderer` | `PostFxSettings`, `PostProcessorDesc`, *single pinned class* `PostProcessor`, `PostProcessorHandle`, `createPostProcessor()` (`shaders/postfx.slang`) |
| `aru.renderer:render2d.Camera2D` | [camera2d.cppm](../../engine/modules/renderer/render2d/camera2d.cppm) | — (*interface-only*) | `aru::render2d` | Value type trivially copyable `Camera2D` |
| `aru.renderer:render2d.Texture2D` | [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) | [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) | `aru::render2d` | `DecodedImage`, `Texture2D`, `decodeImageFile()`, `decodeImageMemory()`, `makeCheckerboardImage()`, `createTexture2D()`, `loadTexture2D()`, `destroyTexture2D()` |
| `aru.renderer:render2d.SpriteBatch` | [sprite_batch.cppm](../../engine/modules/renderer/render2d/sprite_batch.cppm) | [sprite_batch.cpp](../../engine/sources/renderer/render2d/sprite_batch.cpp) | `aru::render2d` | `SpriteDesc`, `SpriteBatchDesc`, *single pinned class* `SpriteBatch`, `SpriteBatchHandle`, `createSpriteBatch()` |
| `aru.renderer:render2d.SpriteAnim` | [sprite_anim.cppm](../../engine/modules/renderer/render2d/sprite_anim.cppm) | [sprite_anim.cpp](../../engine/sources/renderer/render2d/sprite_anim.cpp) | `aru::render2d` | `SpriteUvRect`, `SpriteAtlasGrid`, `SpriteAnimPlayback`, `SpriteAnimClip`, `SpriteAnimator` (*trivially copyable*, siap sebagai komponen ECS 2.0) |
| `aru.renderer:render2d.Tilemap` | [tilemap.cppm](../../engine/modules/renderer/render2d/tilemap.cppm) | [tilemap.cpp](../../engine/sources/renderer/render2d/tilemap.cpp) | `aru::render2d` | `empty_tile_id`, `TileCoord`, `TilemapVisibleBounds`, `TilemapLayer`, `computeTilemapVisibleBounds()`, `submitTilemapToBatch()` |
| `aru.renderer:render3d.Camera3D` | [camera3d.cppm](../../engine/modules/renderer/render3d/camera3d.cppm) | — (*interface-only*) | `aru::render3d` | Value types trivially copyable `Ray3D` & `Camera3D` |
| `aru.renderer:render3d.Mesh` | [mesh.cppm](../../engine/modules/renderer/render3d/mesh.cppm) | [mesh.cpp](../../engine/sources/renderer/render3d/mesh.cpp) | `aru::render3d` | `Vertex3D` (48B, `alignas(16)`), `MeshData`, `GpuMesh`, builder prosedural, `uploadMesh()`, `uploadDynamicMesh()`, `updateDynamicMeshVertices()`, `destroyMesh()` |
| `aru.renderer:render3d.Animation` | [animation.cppm](../../engine/modules/renderer/render3d/animation.cppm) | [animation.cpp](../../engine/sources/renderer/render3d/animation.cpp) | `aru::render3d` | `max_skin_joints`, `AnimInterpolation`, `AnimTargetPath`, `JointInfo`, `SkeletonData`, `SkinVertexWeights`, `AnimChannel`, `AnimationClip`, `AnimationPlayer`, `evaluateSkeletonPose()`, `applySkinningToMesh()` |
| `aru.renderer:render3d.Gltf` | [gltf.cppm](../../engine/modules/renderer/render3d/gltf.cppm) | [gltf.cpp](../../engine/sources/renderer/render3d/gltf.cpp) | `aru::render3d` | Native zero-dependency `.gltf`/`.glb` parser (incl. `skins`, `JOINTS_0`/`WEIGHTS_0`, `animations`), `uploadGltfAsset()`, `destroyGltfAsset()` |
| `aru.renderer:render3d.Renderer3D` | [renderer3d.cppm](../../engine/modules/renderer/render3d/renderer3d.cppm) | [renderer3d.cpp](../../engine/sources/renderer/render3d/renderer3d.cpp) | `aru::render3d` | `SceneLighting3D`, `MeshDrawDesc`, `Grid3DDesc`, `Gizmo3DDesc`, `Renderer3DDesc`, `Renderer3DReloadDesc`, *single pinned class* `Renderer3D`, `Renderer3DHandle`, `createRenderer3D()` |

### Cara Mengimpor

```cpp
import aru;
```

---

## 2. `aru.renderer:graph.RenderGraph`

Sumber: [render_graph.cppm](../../engine/modules/renderer/graph/render_graph.cppm) · Implementasi: [render_graph.cpp](../../engine/sources/renderer/graph/render_graph.cpp) · Namespace: `aru::renderer`

```cpp
using RenderPassId = uint32_t;

inline constexpr auto invalid_render_pass_id = RenderPassId{0u};

enum class RenderPassKind : uint32_t {
    Scene2D     = 0,
    Scene3D     = 1,
    UiOverlay   = 2,
    Custom      = 3,
    PostProcess = 4
};

[[nodiscard]] constexpr std::string_view renderPassKindName(RenderPassKind kind) noexcept;

struct RenderPassDesc {
    std::string               name{};
    RenderPassKind            kind{RenderPassKind::Custom};
    bool                      enabled{true};
    bool                      vulkan_only{false};
    aru::graphics::ClearColor clear_color{0.08f, 0.10f, 0.14f, 1.0f};
};

struct RenderPassInfo {
    RenderPassId              id{invalid_render_pass_id};
    std::string               name{};
    RenderPassKind            kind{RenderPassKind::Custom};
    bool                      enabled{true};
    bool                      vulkan_only{false};
    aru::graphics::ClearColor clear_color{0.08f, 0.10f, 0.14f, 1.0f};
    uint32_t                  draw_calls{0u};
    uint32_t                  primitives{0u};
};

class RenderGraph {
    public:
    void                                          clear() noexcept;
    RenderPassId                                  addPass(RenderPassDesc desc);
    [[nodiscard]] size_t                          passCount() const noexcept;
    [[nodiscard]] std::span<const RenderPassInfo> passes() const noexcept;
    [[nodiscard]] const RenderPassInfo*           findPass(RenderPassId id) const noexcept;
    [[nodiscard]] const RenderPassInfo*           findPassByName(std::string_view name) const noexcept;
    bool                                          setPassEnabled(RenderPassId id, bool enabled) noexcept;
    bool                                          setPassClearColor(RenderPassId id, const aru::graphics::ClearColor& clear_color) noexcept;
    void                                          beginFrameStats() noexcept;
    bool                                          recordPassStats(RenderPassId id, uint32_t draw_calls, uint32_t primitives) noexcept;
    [[nodiscard]] uint32_t                        totalDrawCalls() const noexcept;
    [[nodiscard]] uint32_t                        totalPrimitives() const noexcept;
    [[nodiscard]] size_t                          enabledPassCount() const noexcept;
};
```

`totalDrawCalls()` dan `totalPrimitives()` hanya menjumlahkan pass dengan `enabled == true`.

---

## 3. `aru.renderer:render2d.Camera2D`

Sumber: [camera2d.cppm](../../engine/modules/renderer/render2d/camera2d.cppm) · Namespace: `aru::render2d`

```cpp
struct Camera2D {
    aru::math::Vec2 position{0.0f, 0.0f};
    float           rotation_radians{0.0f};
    float           zoom{1.0f};
    aru::math::Vec2 viewport_size{1280.0f, 720.0f};

    [[nodiscard]] constexpr float safeZoom() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Vec2 screenToWorld(aru::math::Vec2 screen_pos) const noexcept;
    [[nodiscard]] aru::math::Vec2 worldToScreen(aru::math::Vec2 world_pos) const noexcept;
    constexpr void                pan(aru::math::Vec2 world_delta) noexcept;
    void                          panByScreenDelta(aru::math::Vec2 screen_delta_pixels) noexcept;
    void                          zoomAt(float factor, aru::math::Vec2 screen_anchor) noexcept;
};

static_assert(std::is_trivially_copyable_v<Camera2D>);
```

`safeZoom()` membatasi zoom minimum ke `0.05f`; `projectionMatrix()` memakai `Mat4::ortho` Vulkan NDC `[0, 1]`; `zoomAt()` mengabaikan `factor <= 0.0f` atau non-finite.

---

## 4. `aru.renderer:render2d.Texture2D`

Sumber: [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) · Implementasi: [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) · Namespace: `aru::render2d`

```cpp
struct DecodedImage {
    uint32_t               width{0u};
    uint32_t               height{0u};
    std::vector<std::byte> rgba8_pixels{};
};

struct Texture2D {
    aru::graphics::ImageHandle image{};
    uint32_t                   bindless_index{aru::graphics::invalid_bindless_index};
    aru::graphics::Extent2D    extent{};
    aru::graphics::Format      format{aru::graphics::Format::Unknown};

    [[nodiscard]] constexpr bool isValid() const noexcept;
};

[[nodiscard]] aru::base::Result<DecodedImage> decodeImageFile(std::string_view path);
[[nodiscard]] aru::base::Result<DecodedImage> decodeImageMemory(std::span<const std::byte> encoded_bytes);
[[nodiscard]] DecodedImage                    makeCheckerboardImage(uint32_t width, uint32_t height, uint32_t cell_size = 8u);
[[nodiscard]] aru::base::Result<Texture2D>    createTexture2D(aru::graphics::Device& device, aru::graphics::SamplerHandle sampler, const DecodedImage& image, aru::graphics::Format format = aru::graphics::Format::R8G8B8A8Unorm);
[[nodiscard]] aru::base::Result<Texture2D>    loadTexture2D(aru::graphics::Device& device, aru::graphics::SamplerHandle sampler, std::string_view path, aru::graphics::Format format = aru::graphics::Format::R8G8B8A8Unorm);
void                                          destroyTexture2D(aru::graphics::Device& device, Texture2D& texture) noexcept;
```

---

## 5. `aru.renderer:render2d.SpriteBatch`

Sumber: [sprite_batch.cppm](../../engine/modules/renderer/render2d/sprite_batch.cppm) · Implementasi: [sprite_batch.cpp](../../engine/sources/renderer/render2d/sprite_batch.cpp) · Shader: [shaders/sprite2d.slang](../../shaders/sprite2d.slang) · Namespace: `aru::render2d`

```cpp
struct SpriteDesc {
    aru::math::Vec2 position{0.0f, 0.0f};
    aru::math::Vec2 size{64.0f, 64.0f};
    aru::math::Vec2 origin{0.5f, 0.5f};
    float           rotation_radians{0.0f};
    aru::math::Vec2 uv_min{0.0f, 0.0f};
    aru::math::Vec2 uv_max{1.0f, 1.0f};
    aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    uint32_t        bindless_texture_index{0u};
    float           sort_layer{0.0f};
};

struct SpriteBatchDesc {
    aru::graphics::Format     color_format{aru::graphics::Format::R8G8B8A8Unorm};
    std::span<const uint32_t> shader_spirv_words{};
    uint32_t                  max_frames_in_flight{2u};
    uint32_t                  initial_sprite_capacity{1024u};
};

class SpriteBatch;
using SpriteBatchHandle = aru::base::Handle<SpriteBatch>;

[[nodiscard]] aru::base::Result<SpriteBatchHandle> createSpriteBatch(aru::graphics::Device& device, const SpriteBatchDesc& desc);

class SpriteBatch {
    // PinnedObject; copy & move = delete("Pinned engine object; manage via Handle<T>")
    public:
    ~SpriteBatch() noexcept;

    void                                      begin(const Camera2D& camera) noexcept;
    void                                      drawSprite(const SpriteDesc& sprite);
    void                                      end();
    [[nodiscard]] aru::base::Result<uint32_t> flush(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent);
    [[nodiscard]] aru::base::Result<void>     reloadPipeline(
        aru::graphics::Device&                  device,
        std::span<const uint32_t>               shader_spirv_words,
        const aru::graphics::TimelineSemaphore& retire_timeline,
        uint64_t                                retire_value
    );
    [[nodiscard]] uint32_t spriteCount() const noexcept;
    [[nodiscard]] uint32_t lastDrawCallCount() const noexcept;
    void                   destroy(aru::graphics::Device& device) noexcept;
};

static_assert(aru::base::PinnedObject<SpriteBatch>);
```

- **Layout GPU terverifikasi `static_assert`:** `GpuSpriteInstance` **80 byte**, `SpritePushConstants` **80 byte**.
- **1 GPU draw call** untuk seluruh sprite dalam batch (dengan pertumbuhan dinamis buffer hingga `UINT32_MAX / 6`).
- **`reloadPipeline()`:** mengompilasi pipeline baru terlebih dahulu; bila gagal, pipeline aktif tetap utuh; bila sukses, pipeline lama dijadwalkan untuk dihancurkan via `deferDestroyPipeline()`.
- Pastikan memanggil `sprite_batch->destroy(device)` setelah `device.waitIdle()` sebelum `DeviceHandle` dihancurkan.

---

### 5A. `aru.renderer:render2d.SpriteAnim`

Sumber: [sprite_anim.cppm](../../engine/modules/renderer/render2d/sprite_anim.cppm) · Implementasi: [sprite_anim.cpp](../../engine/sources/renderer/render2d/sprite_anim.cpp) · Namespace: `aru::render2d`

```cpp
struct SpriteUvRect {
    aru::math::Vec2 uv_min{0.0f, 0.0f};
    aru::math::Vec2 uv_max{1.0f, 1.0f};
};

struct SpriteAtlasGrid {
    uint32_t columns{1u};
    uint32_t rows{1u};
    float    inset_uv{0.0f};

    [[nodiscard]] constexpr uint32_t frameCount() const noexcept;
    [[nodiscard]] SpriteUvRect       frameUv(uint32_t frame_index, bool flip_x = false, bool flip_y = false) const noexcept;
};

enum class SpriteAnimPlayback : uint32_t {
    Loop     = 0,
    Once     = 1,
    PingPong = 2
};

struct SpriteAnimClip {
    uint32_t           start_frame{0u};
    uint32_t           frame_count{1u};
    float              fps{12.0f};
    SpriteAnimPlayback playback{SpriteAnimPlayback::Loop};

    [[nodiscard]] constexpr bool operator==(const SpriteAnimClip&) const noexcept = default;
};

struct SpriteAnimator {
    SpriteAnimClip clip{};
    float          elapsed_seconds{0.0f};
    float          speed{1.0f};
    uint32_t       current_frame{0u};
    bool           playing{true};
    bool           finished{false};

    void                       play(const SpriteAnimClip& next_clip, bool restart = true) noexcept;
    void                       reset() noexcept;
    uint32_t                   update(float delta_seconds) noexcept;
    [[nodiscard]] SpriteUvRect currentUv(const SpriteAtlasGrid& atlas, bool flip_x = false, bool flip_y = false) const noexcept;
};
```

- Seluruh tipe di atas bersifat `std::is_trivially_copyable_v` sehingga `SpriteAnimator` dapat langsung dipakai sebagai komponen custom **ECS 2.0**.
- `frameUv()` membatasi `columns`/`rows` minimum `1`, memotong `frame_index` di luar rentang, mengamankan `inset_uv` terhadap `NaN`/nilai berlebih (maks `0.49 * min(1/cols, 1/rows)`), dan mendukung `flip_x`/`flip_y`.
- `update()` aman terhadap `delta_seconds <= 0`, `NaN`, `fps <= 0`, serta `speed <= 0`; mode `Once` otomatis menetapkan `finished = true` dan `playing = false` di frame terakhir.

---

### 5B. `aru.renderer:render2d.Tilemap`

Sumber: [tilemap.cppm](../../engine/modules/renderer/render2d/tilemap.cppm) · Implementasi: [tilemap.cpp](../../engine/sources/renderer/render2d/tilemap.cpp) · Namespace: `aru::render2d`

```cpp
inline constexpr auto empty_tile_id = uint32_t{0u};

struct TileCoord {
    int32_t x{0};
    int32_t y{0};

    [[nodiscard]] constexpr bool operator==(const TileCoord&) const noexcept = default;
};

struct TilemapVisibleBounds {
    uint32_t min_x{0u};
    uint32_t max_x{0u};
    uint32_t min_y{0u};
    uint32_t max_y{0u};
    bool     empty{true};
};

struct TilemapLayer {
    uint32_t              width{0u};
    uint32_t              height{0u};
    aru::math::Vec2       tile_size{32.0f, 32.0f};
    aru::math::Vec2       origin{0.0f, 0.0f};
    SpriteAtlasGrid       atlas{};
    uint32_t              bindless_texture_index{0u};
    float                 sort_layer{0.0f};
    aru::math::Vec4       tint{1.0f, 1.0f, 1.0f, 1.0f};
    bool                  visible{true};
    std::vector<uint32_t> tiles{};

    void                                   resize(uint32_t new_width, uint32_t new_height, uint32_t fill_tile_id = empty_tile_id);
    void                                   fill(uint32_t tile_id) noexcept;
    [[nodiscard]] constexpr bool           inBounds(int32_t x, int32_t y) const noexcept;
    bool                                   setTile(uint32_t x, uint32_t y, uint32_t tile_id) noexcept;
    [[nodiscard]] uint32_t                 tileAt(int32_t x, int32_t y) const noexcept;
    [[nodiscard]] std::optional<TileCoord> worldToCell(aru::math::Vec2 world_pos) const noexcept;
    [[nodiscard]] aru::math::Vec2          cellToWorldCenter(uint32_t x, uint32_t y) const noexcept;
};

[[nodiscard]] TilemapVisibleBounds computeTilemapVisibleBounds(const TilemapLayer& layer, const Camera2D& camera) noexcept;
uint32_t                           submitTilemapToBatch(SpriteBatch& batch, const TilemapLayer& layer, const Camera2D& camera, bool frustum_cull = true);
```

- ID tile bersifat **1-indexed**: `0` (`empty_tile_id`) berarti kosong, sedangkan `tile_id - 1` memetakan ke indeks sel pada `SpriteAtlasGrid`.
- `computeTilemapVisibleBounds()` memproyeksikan keempat sudut viewport lewat `Camera2D::screenToWorld()` sehingga *frustum culling* akurat untuk pan, zoom, maupun rotasi kamera.
- `submitTilemapToBatch()` mendorong seluruh tile terlihat ke `SpriteBatch` sehingga beberapa layer tilemap + sprite teranimasi tetap dirender dalam **1 GPU draw call**.

---

## 6. `aru.renderer:render3d.Camera3D`

Sumber: [camera3d.cppm](../../engine/modules/renderer/render3d/camera3d.cppm) · Namespace: `aru::render3d`

```cpp
struct Ray3D {
    aru::math::Vec3 origin{};
    aru::math::Vec3 direction{0.0f, 0.0f, -1.0f};
};

static_assert(std::is_trivially_copyable_v<Ray3D>);

struct Camera3D {
    aru::math::Vec3 target{0.0f, 0.5f, 0.0f};
    float           distance{5.8f};
    float           yaw_radians{0.62f};
    float           pitch_radians{0.40f};
    float           fov_y_radians{0.78539816f};
    float           near_plane{0.1f};
    float           far_plane{200.0f};
    aru::math::Vec2 viewport_size{1280.0f, 720.0f};

    static constexpr auto min_distance = 0.8f;
    static constexpr auto max_distance = 80.0f;
    static constexpr auto max_pitch    = 1.48f;

    [[nodiscard]] float           safeDistance() const noexcept;
    [[nodiscard]] float           aspectRatio() const noexcept;
    [[nodiscard]] aru::math::Vec3 position() const noexcept;
    [[nodiscard]] aru::math::Vec3 forward() const noexcept;
    [[nodiscard]] aru::math::Vec3 right() const noexcept;
    [[nodiscard]] aru::math::Vec3 up() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept;
    [[nodiscard]] Ray3D           screenPointToRay(aru::math::Vec2 local_pixel) const noexcept;
    void                          orbit(float delta_yaw, float delta_pitch) noexcept;
    void                          pan(float delta_right, float delta_up) noexcept;
    void                          zoom(float factor) noexcept;
    constexpr void                reset() noexcept;
};

static_assert(std::is_trivially_copyable_v<Camera3D>);
```

---

## 7. `aru.renderer:render3d.Mesh`

Sumber: [mesh.cppm](../../engine/modules/renderer/render3d/mesh.cppm) · Implementasi: [mesh.cpp](../../engine/sources/renderer/render3d/mesh.cpp) · Namespace: `aru::render3d`

```cpp
struct alignas(16) Vertex3D {
    aru::math::Vec4 pos_u{};
    aru::math::Vec4 normal_v{};
    aru::math::Vec4 color{};
};

static_assert(sizeof(Vertex3D) == 48u);
static_assert(std::is_trivially_copyable_v<Vertex3D>);

struct MeshData {
    std::vector<Vertex3D> vertices{};
    std::vector<uint32_t> indices{};
};

struct GpuMesh {
    aru::graphics::BufferHandle vertex_buffer{};
    aru::graphics::BufferHandle index_buffer{};
    uint64_t                    vertex_buffer_address{0u};
    uint32_t                    vertex_count{0u};
    uint32_t                    index_count{0u};

    [[nodiscard]] bool isValid() const noexcept;
};

[[nodiscard]] MeshData makePyramidMesh(float base_size = 1.4f, float height = 1.6f);
[[nodiscard]] MeshData makeCubeMesh(float size = 1.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
[[nodiscard]] MeshData makePlaneMesh(float width = 4.0f, float depth = 4.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
[[nodiscard]] MeshData makeUvSphereMesh(float radius = 0.5f, uint32_t rings = 16u, uint32_t sectors = 24u, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});

[[nodiscard]] aru::base::Result<GpuMesh> uploadMesh(aru::graphics::Device& device, const MeshData& data);
void                                     destroyMesh(aru::graphics::Device& device, GpuMesh& mesh) noexcept;
```

---

## 8. `aru.renderer:render3d.Renderer3D`

Sumber: [renderer3d.cppm](../../engine/modules/renderer/render3d/renderer3d.cppm) · Implementasi: [renderer3d.cpp](../../engine/sources/renderer/render3d/renderer3d.cpp) · Shaders: [mesh3d.slang](../../shaders/mesh3d.slang), [shadow3d.slang](../../shaders/shadow3d.slang), [grid3d.slang](../../shaders/grid3d.slang), [gizmo3d.slang](../../shaders/gizmo3d.slang) · Namespace: `aru::render3d`

```cpp
inline constexpr auto max_point_lights = uint32_t{2u};

struct PointLight3D {
    aru::math::Vec3 position{0.0f, 2.0f, 0.0f};
    float           radius{8.0f};
    aru::math::Vec3 color{1.0f, 0.85f, 0.65f};
    float           intensity{2.0f};
};

struct ShadowConfig3D {
    bool            enabled{true};
    float           ortho_half_extent{10.0f};
    float           near_plane{0.5f};
    float           far_plane{40.0f};
    float           depth_bias{0.0015f};
    float           shadow_strength{0.68f};
    aru::math::Vec3 focus_center{0.0f, 0.0f, 0.0f};
};

struct SceneLighting3D {
    aru::math::Vec3                            light_direction{-0.45f, -0.82f, -0.35f};
    float                                      light_intensity{1.15f};
    aru::math::Vec4                            sky_color{0.34f, 0.44f, 0.62f, 1.0f};
    aru::math::Vec4                            ground_color{0.11f, 0.10f, 0.14f, 1.0f};
    ShadowConfig3D                             shadow{};
    std::array<PointLight3D, max_point_lights> point_lights{};
    uint32_t                                   point_light_count{0u};
};

struct MeshDrawDesc {
    aru::math::Mat4 model_matrix{aru::math::Mat4::identity()};
    aru::math::Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
    aru::math::Vec4 rim_color{0.40f, 0.72f, 1.0f, 0.45f};
    float           rim_power{3.0f};
    uint32_t        albedo_texture_index{aru::graphics::invalid_bindless_index};
    uint32_t        normal_texture_index{aru::graphics::invalid_bindless_index};
    uint32_t        roughness_texture_index{aru::graphics::invalid_bindless_index};
    float           roughness{0.65f};
    float           metallic{0.0f};
    float           normal_strength{1.0f};
    float           uv_scale{1.0f};
};

struct Grid3DDesc {
    float grid_spacing{1.0f};
    float major_interval{5.0f};
    float fade_distance{36.0f};
    float grid_extent{64.0f};
    float axis_width{1.6f};
    float opacity{0.72f};
};

struct Gizmo3DDesc {
    aru::math::Vec3 origin{0.0f, 0.0f, 0.0f};
    float           world_scale_factor{0.16f};
    bool            draw_world_gizmo{true};
    bool            draw_corner_triad{true};
    float           corner_ndc_x{0.82f};
    float           corner_ndc_y{-0.76f};
    float           corner_half_size{0.13f};
    uint32_t        highlighted_axis{0u};
};

struct Renderer3DDesc {
    aru::graphics::Format     color_format{aru::graphics::Format::R8G8B8A8Unorm};
    aru::graphics::Format     depth_format{aru::graphics::Format::D32Sfloat};
    std::span<const uint32_t> mesh_spirv_words{};
    std::span<const uint32_t> grid_spirv_words{};
    std::span<const uint32_t> gizmo_spirv_words{};
    uint32_t                  max_frames_in_flight{2u};
    uint32_t                  initial_draw_capacity{256u};
    std::span<const uint32_t> shadow_spirv_words{};
    uint32_t                  shadow_map_resolution{2048u};
};

struct Renderer3DReloadDesc {
    std::span<const uint32_t> mesh_spirv_words{};
    std::span<const uint32_t> grid_spirv_words{};
    std::span<const uint32_t> gizmo_spirv_words{};
    std::span<const uint32_t> shadow_spirv_words{};
};

class Renderer3D;
using Renderer3DHandle = aru::base::Handle<Renderer3D>;

[[nodiscard]] aru::base::Result<Renderer3DHandle> createRenderer3D(aru::graphics::Device& device, const Renderer3DDesc& desc);

class Renderer3D {
    // PinnedObject; copy & move = delete("Pinned engine object; manage via Handle<T>")
    public:
    ~Renderer3D() noexcept;

    void                                      begin(const Camera3D& camera, const SceneLighting3D& lighting = {}) noexcept;
    void                                      drawMesh(const GpuMesh& mesh, const MeshDrawDesc& draw_desc);
    void                                      end() noexcept;
    [[nodiscard]] aru::base::Result<void>     uploadFrameData(aru::graphics::Device& device, uint32_t frame_slot);
    [[nodiscard]] aru::base::Result<uint32_t> flushShadowMap(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot);
    [[nodiscard]] aru::base::Result<uint32_t> flushMeshes(aru::graphics::Device& device, const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, bool wireframe = false);
    [[nodiscard]] aru::base::Result<uint32_t> flushGrid(const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, const Grid3DDesc& grid_desc = {});
    [[nodiscard]] aru::base::Result<uint32_t> flushGizmo(const aru::graphics::CommandBuffer& cmd, uint32_t frame_slot, aru::graphics::Extent2D target_extent, const Gizmo3DDesc& gizmo_desc = {});
    [[nodiscard]] aru::base::Result<void>     reloadPipelines(
        aru::graphics::Device&                  device,
        const Renderer3DReloadDesc&             desc,
        const aru::graphics::TimelineSemaphore& retire_timeline,
        uint64_t                                retire_value
    );
    [[nodiscard]] bool     isWireframeSupported() const noexcept;
    [[nodiscard]] bool     isShadowMapSupported() const noexcept;
    [[nodiscard]] uint32_t queuedMeshCount() const noexcept;
    [[nodiscard]] uint32_t lastMeshDrawCalls() const noexcept;
    [[nodiscard]] uint32_t lastShadowDrawCalls() const noexcept;
    void                   destroy(aru::graphics::Device& device) noexcept;
};

static_assert(aru::base::PinnedObject<Renderer3D>);
```

- **Layout GPU terverifikasi `static_assert`:** `GpuFrame3D` **352B** (offset `0..191` kompatibel penuh dengan `grid3d.slang`/`gizmo3d.slang`), `GpuPointLight3D` **32B** (`max_point_lights = 2u`), `GpuMeshDrawItem` **176B** (menambah indeks bindless `albedo`/`normal`/`roughness` + parameter `roughness`/`metallic`/`normal_strength`/`uv_scale`), `GizmoVertex` **32B**, `MeshPushConstants` **32B**, `GridPushConstants` **32B**, `GizmoPushConstants` **64B**.
- **Textured 3D Materials (Phase 8B):** mendukung *albedo map*, *tangent-space normal map* lewat *screen-space cotangent frame* (`ddx`/`ddy`, menjaga `Vertex3D` tetap **48B**), serta *metallicRoughness map* konvensi glTF (`G = roughness`, `B = metallic`). Indeks `0u` otomatis menonaktifkan slot tekstur terkait.
- **Directional Shadow Mapping (Phase 8A):** pass *depth-only* `D32Sfloat` (default `2048×2048`, di-clamp `[256, 4096]`) dengan *3×3 PCF soft shadow* via tekstur bindless; bila `shadow_spirv_words` kosong atau `shadow.enabled == false`, `mesh3d.slang` otomatis fallback `shadowFactor = 1.0`.
- Pertumbuhan dinamis draw buffer hingga `max_draw_capacity = 1u << 22u`.
- **`reloadPipelines()`:** field `Renderer3DReloadDesc` opsional (termasuk `shadow_spirv_words`); seluruh pipeline kandidat dikompilasi terlebih dahulu sebelum menukar handle aktif dan memensiunkan pipeline lama lewat `deferDestroyPipeline()`.

---

## 9. `aru.renderer:render3d.Gltf`

Sumber: [gltf.cppm](../../engine/modules/renderer/render3d/gltf.cppm) · Implementasi: [gltf.cpp](../../engine/sources/renderer/render3d/gltf.cpp) · Namespace: `aru::render3d`

```cpp
inline constexpr auto invalid_gltf_index = uint32_t{0xFFFFFFFFu};

struct GltfMaterialData {
    std::string     name{};
    aru::math::Vec4 base_color_factor{1.0f, 1.0f, 1.0f, 1.0f};
    float           roughness_factor{0.65f};
    float           metallic_factor{0.0f};
    float           normal_scale{1.0f};
    uint32_t        albedo_image_index{invalid_gltf_index};
    uint32_t        normal_image_index{invalid_gltf_index};
    uint32_t        roughness_image_index{invalid_gltf_index};
};

struct GltfPrimitiveData {
    std::string     name{};
    MeshData        mesh{};
    uint32_t        material_index{invalid_gltf_index};
    aru::math::Mat4 node_matrix{aru::math::Mat4::identity()};
};

struct GltfAsset {
    std::vector<GltfPrimitiveData>           primitives{};
    std::vector<GltfMaterialData>            materials{};
    std::vector<aru::render2d::DecodedImage> images{};
};

struct GltfGpuPrimitive {
    std::string     name{};
    GpuMesh         mesh{};
    uint32_t        material_index{invalid_gltf_index};
    aru::math::Mat4 node_matrix{aru::math::Mat4::identity()};
};

struct GltfGpuAsset {
    std::vector<GltfGpuPrimitive>         primitives{};
    std::vector<GltfMaterialData>         materials{};
    std::vector<aru::render2d::Texture2D> textures{};

    [[nodiscard]] bool isValid() const noexcept;
};

[[nodiscard]] aru::base::Result<GltfAsset>    loadGlbMemory(std::span<const std::byte> glb_bytes, std::string_view base_dir = {});
[[nodiscard]] aru::base::Result<GltfAsset>    loadGltfFile(std::string_view path);
[[nodiscard]] aru::base::Result<GltfGpuAsset> uploadGltfAsset(aru::graphics::Device& device, aru::graphics::SamplerHandle sampler, const GltfAsset& asset);
void                                          destroyGltfAsset(aru::graphics::Device& device, GltfGpuAsset& asset) noexcept;
```

- Parser **glTF 2.0 / `.glb` native C++26** (*zero-exceptions*, *zero-virtualism*, **0 dependensi baru**; decoding gambar memakai `aru::render2d::decodeImageMemory` / `decodeImageFile`).
- Mendukung `POSITION`, `NORMAL` (otomatis *flat-normal* bila absen), `TEXCOORD_0`, `COLOR_0` (`FLOAT`/`U8`/`U16` normalized), `JOINTS_0` (`U8`/`U16`), `WEIGHTS_0` (`FLOAT`/`U8`/`U16` normalized), indeks `U8`/`U16`/`U32`, `byteStride`, hierarki transform node (`matrix` atau TRS), `pbrMetallicRoughness`, `normalTexture`, `skins` (`joints` + `inverseBindMatrices`), serta `animations` (`STEP`/`LINEAR` TRS & Quaternion).

---

## 9A. `aru.renderer:render3d.Animation`

Sumber: [animation.cppm](../../engine/modules/renderer/render3d/animation.cppm) · Implementasi: [animation.cpp](../../engine/sources/renderer/render3d/animation.cpp) · Namespace: `aru::render3d`

- **`max_skin_joints = 64u`**, `AnimInterpolation` (`Step`/`Linear`), `AnimTargetPath` (`Translation`/`Rotation`/`Scale`), `JointInfo`, `SkeletonData`, `SkinVertexWeights`, `AnimChannel`, `AnimationClip`.
- **`AnimationPlayer`:** value type *trivially copyable* (kompatibel ECS 2.0) dengan `play()`, `reset()`, `update(dt, duration)`.
- **`evaluateSkeletonPose()`:** evaluasi pose hierarkis (`Quat::slerp`, dukungan urutan joint acak + *cycle guard*) dan matriks skinning `global * inverse_bind_matrix`.
- **`applySkinningToMesh()`:** *4-bone linear blend skinning* untuk posisi & normal (menjaga `Vertex3D` tetap **48B** tanpa perubahan shader); dipakai bersama `uploadDynamicMesh()` & `updateDynamicMeshVertices()`.

---

## 10. Contoh Penggunaan C++26 (`import aru;`)

```cpp
#include <cstdint>
#include <span>

import aru;

aru::base::Result<uint32_t> render1024Sprites(
    aru::graphics::Device&              device,
    const aru::graphics::CommandBuffer& cmd,
    const aru::render2d::Texture2D&     icon_texture,
    std::span<const uint32_t>           sprite_spirv_words,
    aru::graphics::Extent2D             target_extent,
    uint32_t                            frame_slot
) {
    auto batch_result = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
        .color_format            = aru::graphics::Format::R8G8B8A8Unorm,
        .shader_spirv_words      = sprite_spirv_words,
        .max_frames_in_flight    = 2u,
        .initial_sprite_capacity = 1024u
    });
    if (!batch_result.has_value()) {
        return aru::base::makeUnexpected(batch_result.error().code, batch_result.error().message);
    }
    auto sprite_batch = std::move(batch_result.value());

    auto camera          = aru::render2d::Camera2D{};
    camera.viewport_size = {static_cast<float>(target_extent.width), static_cast<float>(target_extent.height)};

    sprite_batch->begin(camera);
    for (auto i = uint32_t{0u}; i < 1024u; ++i) {
        const auto x           = -384.0f + static_cast<float>(i % 32u) * 24.0f;
        const auto y           = -384.0f + static_cast<float>(i / 32u) * 24.0f;
        const auto is_textured = (i & 1u) == 0u;
        sprite_batch->drawSprite(aru::render2d::SpriteDesc{
            .position               = {x, y},
            .size                   = {18.0f, 18.0f},
            .origin                 = {0.5f, 0.5f},
            .rotation_radians       = 0.0f,
            .uv_min                 = {0.0f, 0.0f},
            .uv_max                 = {1.0f, 1.0f},
            .color                  = {1.0f, is_textured ? 1.0f : 0.6f, is_textured ? 1.0f : 0.3f, 1.0f},
            .bindless_texture_index = is_textured ? icon_texture.bindless_index : 0u,
            .sort_layer             = static_cast<float>(i % 8u)
        });
    }
    sprite_batch->end();

    const auto draw_calls = sprite_batch->flush(device, cmd, frame_slot, target_extent);
    sprite_batch->destroy(device); // pastikan GPU sudah selesai sebelum destroy di aplikasi nyata
    return draw_calls;
}
```

---

---

## 2A. `aru.renderer:particles.ParticleSystem`

Sumber: [particle_system.cppm](../../engine/modules/renderer/particles/particle_system.cppm) · Implementasi: [particle_system.cpp](../../engine/sources/renderer/particles/particle_system.cpp) · Shader: [shaders/particle.slang](../../shaders/particle.slang) · Namespace: `aru::renderer`

- **`ParticleSystem`:** simulasi *fixed-capacity* (*swap-and-pop*, PRNG deterministik *xorshift32*, 0 alokasi per frame) dengan `emitBurst()`, `emitStream()`, `update(dt)`, `activeCount()`, dan `activeParticles()`.
- **`ParticleRenderer`:** *single pinned class* + `ParticleRendererHandle` yang merender *instanced billboard* 3D (`flush3D()`) maupun 2D (`flush2D()`) lewat BDA vertex pulling (**1 draw call** `AlphaBlend` + **1 draw call** `Additive`; `depth_write_enable = false`).
- Mendukung bentuk prosedural `SoftCircle`, `Spark`, dan `Quad`, serta tekstur bindless opsional (`GpuParticleInstance` `64B`, `ParticlePushConstants` `112B`).

---

## 2B. `aru.renderer:postfx.PostProcessor`

Sumber: [post_processor.cppm](../../engine/modules/renderer/postfx/post_processor.cppm) · Implementasi: [post_processor.cpp](../../engine/sources/renderer/postfx/post_processor.cpp) · Shader: [shaders/postfx.slang](../../shaders/postfx.slang) · Namespace: `aru::renderer`

- Mengelola target warna HDR offscreen (`Format::R16G16B16A16Sfloat`) + 2 buffer bloom setengah resolusi (`bloom_a`/`bloom_b`) dengan transisi layout Synchronization2 otomatis (`Undefined`/`ShaderReadOnly` ↔ `ColorAttachment`).
- **`PostFxSettings`:** `enabled`, `bloom_enabled`, `fxaa_enabled`, `bloom_threshold` (`0.75f`), `bloom_knee` (`0.45f`), `bloom_intensity` (`0.55f`), `exposure` (`1.05f`), `fxaa_span_max` (`8.0f`).
- Pipeline fullscreen triangle *zero-vertex-buffer*: **Bloom Bright Extract** (4-tap downsample + soft-knee), **Separable Blur H/V** (5-tap bilinear 9-tap Gaussian), dan **Composite + Narkowicz ACES Filmic Tonemapping + FXAA** (`4` draw call aktif; `1` draw call passthrough bila `enabled == false`).

---

## 2C. `aru.renderer:graph.FrameProfiler`

Sumber: [frame_profiler.cppm](../../engine/modules/renderer/graph/frame_profiler.cppm) · Implementasi: [frame_profiler.cpp](../../engine/sources/renderer/graph/frame_profiler.cpp) · Namespace: `aru::renderer`

- Mengukur waktu CPU (`std::chrono::steady_clock`) dan GPU (*Vulkan Timestamp Queries*) per render pass secara *multi-buffered* (`max_frames_in_flight`) tanpa memblokir GPU.
- Menyediakan `beginFrame()`, `beginPass()`, `endPass()`, `endFrame()`, `resolveSlot()`, `syncToRenderGraph()`, dan `lastSnapshot()` (`total_cpu_ms`, `total_gpu_ms`, `smoothed_cpu_ms`, `smoothed_gpu_ms`, `gpu_timing_valid`, `passes`).

---

## 10. Status Verifikasi

Unit test [tests/renderer_tests.cpp](../../tests/renderer_tests.cpp) (`aru_renderer_tests`) memiliki **19 test**:

1. `renderer.RenderGraph lifecycle and pass stats`
2. `renderer.Camera2D ortho, screenToWorld, worldToScreen, pan, and zoomAt`
3. `renderer.Texture2D stb_image decode and procedural fallback`
4. `renderer.SpriteBatch 1024 sprites in 1 GPU draw call`
5. `renderer.Camera3D orbit, pan, zoom, and Vulkan NDC projection`
6. `renderer.Camera3D screenPointToRay`
7. `renderer.Procedural 3D meshes winding, indices, and normals`
8. `renderer.Renderer3D meshes, grid, gizmo with D32Sfloat depth buffer`
9. `renderer.Pipeline hot-reload and deferred destruction`
10. `renderer.Renderer3D shadow mapping, 2 point lights, and shadow reload`
11. `renderer.Textured 3D materials and native glTF 2.0 GLB loader`
12. `renderer.SpriteAtlasGrid and SpriteAnimator`
13. `renderer.TilemapLayer and Frustum Culling`
14. `renderer.ParticleSystem simulation, PRNG determinism, and swap-and-pop`
15. `renderer.ParticleRenderer 3D and 2D instanced billboard draw calls`
16. `renderer.Animation skeleton pose, LBS skinning, and skinned GLB round-trip`
17. `renderer.Dynamic mesh upload and vertex update GPU draw`
18. `renderer.PostProcessor HDR offscreen, Bloom, ACES, FXAA, and resize`
19. `renderer.FrameProfiler CPU/GPU pass timings and RenderGraph sync`

---

## 11. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul C++26, hybrid ownership, & aturan kerja
- [Referensi API Base](base.md) — `Handle<T>`, `PinnedObject<T>`, & `Result<T>`
- [Referensi API Math](math.md) — `aru::math::Vec2`, `Vec3`, `Vec4`, `Mat4::ortho`, & `Mat4::perspective`
- [Referensi API Graphics](graphics.md) — `ImageHandle`, `SamplerHandle`, *depth buffer*, *bindless textures*, & BDA
- [Referensi API Engine](engine.md) — `aru.engine` (`App`, `Behavior`, `Scene`, `ARUCSN 1`, `Asset`)
- [Panduan Build](../building.md) — Target `aru_renderer` & kompilasi shader Slang
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
