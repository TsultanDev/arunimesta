# Referensi API Renderer — `aru.renderer`

Dokumen ini adalah referensi API resmi untuk primary module **`aru.renderer`** (target pustaka CMake **`aru_renderer`**). Seluruh deklarasi, nilai default, struktur data, enum, ukuran layout GPU, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 6A–7C**.

> **Konvensi & Isolasi Dependensi Utama:**
> - Primary module adalah **`aru.renderer`** dengan tiga subnamespace: **`aru::renderer`** (graf pass), **`aru::render2d`** (kamera, tekstur, & sprite batch 2D), dan **`aru::render3d`** (kamera orbit, mesh prosedural, & renderer 3D *stylized*) — tanpa prefiks `core::`.
> - **`aru.renderer` diekspor ulang oleh facade publik `aru`** ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) bersama `aru.core` dan `aru.engine`. Target runtime **`aru`** dan **`aru_sandbox.exe`** tetap memiliki **0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`.
> - **`stb_image.h` terisolasi penuh** di dalam satu translation unit implementasi ([engine/sources/renderer/stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp)) dengan *warning suppression* lokal (`-w` / `/w`) dan `stbi_set_flip_vertically_on_load(0)` — nol kebocoran header maupun simbol backend ke file `.cppm`.
> - **Zero New Third-Party Dependencies di Phase 6B:** Seluruh geometri 3D (`makePyramidMesh`, `makeCubeMesh`, `makePlaneMesh`, `makeUvSphereMesh`), *infinite floor grid*, dan *transform gizmo* + *orientation triad* bersifat prosedural bawaan tanpa menambah dependensi eksternal baru.
> - **Zero Exceptions & Zero Virtualism:** Seluruh operasi yang dapat gagal mengembalikan `aru::base::Result<T>` (`std::expected<T, Error>`), tanpa `throw`/`try`/`catch`, `virtual`, RTTI, maupun `std::function`.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.renderer:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Namespace | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.renderer` | [engine/modules/renderer/lib.cppm](../../engine/modules/renderer/lib.cppm) | — (*facade*) | — | Me-re-export `:graph.RenderGraph`, `:render2d.{Camera2D,Texture2D,SpriteBatch}`, `:render3d.{Camera3D,Mesh,Renderer3D}` |
| `aru.renderer:graph.RenderGraph` | [render_graph.cppm](../../engine/modules/renderer/graph/render_graph.cppm) | [render_graph.cpp](../../engine/sources/renderer/graph/render_graph.cpp) | `aru::renderer` | `RenderPassId`, `invalidRenderPassId`, `RenderPassKind`, `renderPassKindName()`, `RenderPassDesc`, `RenderPassInfo`, `RenderGraph` |
| `aru.renderer:render2d.Camera2D` | [camera2d.cppm](../../engine/modules/renderer/render2d/camera2d.cppm) | — (*interface-only*) | `aru::render2d` | Value type trivially copyable `Camera2D` (proyeksi ortografis Vulkan, konversi koordinat, `pan`, `zoomAt`) |
| `aru.renderer:render2d.Texture2D` | [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) | [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) | `aru::render2d` | `DecodedImage`, `Texture2D`, `decodeImageFile()`, `decodeImageMemory()`, `makeCheckerboardImage()`, `createTexture2D()`, `loadTexture2D()`, `destroyTexture2D()` |
| `aru.renderer:render2d.SpriteBatch` | [sprite_batch.cppm](../../engine/modules/renderer/render2d/sprite_batch.cppm) | [sprite_batch.cpp](../../engine/sources/renderer/render2d/sprite_batch.cpp) | `aru::render2d` | `SpriteDesc`, `SpriteBatchDesc`, *pinned data class* `SpriteBatch`, `SpriteBatchOwner`, `createSpriteBatch()`, `handle::SpriteBatch` |
| `aru.renderer:render3d.Camera3D` | [camera3d.cppm](../../engine/modules/renderer/render3d/camera3d.cppm) | — (*interface-only*) | `aru::render3d` | Value types trivially copyable `Ray3D` & `Camera3D` (orbit/pan/zoom, basis `forward`/`right`/`up`, proyeksi perspektif Vulkan NDC `[0, 1]` Y-flip, `screenPointToRay()`) |
| `aru.renderer:render3d.Mesh` | [mesh.cppm](../../engine/modules/renderer/render3d/mesh.cppm) | [mesh.cpp](../../engine/sources/renderer/render3d/mesh.cpp) | `aru::render3d` | `Vertex3D` (48B, `alignas(16)`), `MeshData`, `GpuMesh`, builder prosedural (`makePyramidMesh`, `makeCubeMesh`, `makePlaneMesh`, `makeUvSphereMesh`), `uploadMesh()`, `destroyMesh()` |
| `aru.renderer:render3d.Renderer3D` | [renderer3d.cppm](../../engine/modules/renderer/render3d/renderer3d.cppm) | [renderer3d.cpp](../../engine/sources/renderer/render3d/renderer3d.cpp) | `aru::render3d` | `SceneLighting3D`, `MeshDrawDesc`, `Grid3DDesc`, `Gizmo3DDesc`, `Renderer3DDesc`, `Renderer3DReloadDesc`, *pinned data class* `Renderer3D`, `Renderer3DOwner`, `createRenderer3D()`, `handle::Renderer3D` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Graph[":graph.RenderGraph"]
    Cam2D[":render2d.Camera2D"]
    Tex2D[":render2d.Texture2D"]
    Batch2D[":render2d.SpriteBatch"]
    Cam3D[":render3d.Camera3D"]
    Mesh3D[":render3d.Mesh"]
    Ren3D[":render3d.Renderer3D"]
    Facade["aru.renderer"]
    Aru["aru (runtime facade)"]

    Core --> Graph
    Core --> Cam2D
    Core --> Tex2D
    Core --> Batch2D
    Core --> Cam3D
    Core --> Mesh3D
    Core --> Ren3D
    Cam2D --> Batch2D
    Cam3D --> Ren3D
    Mesh3D --> Ren3D
    Graph --> Facade
    Cam2D --> Facade
    Tex2D --> Facade
    Batch2D --> Facade
    Cam3D --> Facade
    Mesh3D --> Facade
    Ren3D --> Facade
    Facade --> Aru
```

### Cara Mengimpor

Pengguna engine maupun game cukup menautkan **`aru`** lalu mengimpor facade tunggal (atau menautkan **`aru_renderer`** langsung jika tidak memakai facade `aru`):

```cpp
import aru;
```

---

## 2. `aru.renderer:graph.RenderGraph`

Sumber: [render_graph.cppm](../../engine/modules/renderer/graph/render_graph.cppm) · Implementasi: [render_graph.cpp](../../engine/sources/renderer/graph/render_graph.cpp) · Namespace: `aru::renderer`

*Live render pass registry* dan agregator statistik frame yang memisahkan deklarasi pass grafis dari UI *Systems Mode* maupun loop eksekusi command buffer.

### Tipe & Konstanta

```cpp
using RenderPassId = uint32_t;

inline constexpr RenderPassId invalidRenderPassId = 0u;

enum class RenderPassKind : uint32_t {
    Scene2D   = 0,
    Scene3D   = 1,
    UiOverlay = 2,
    Custom    = 3
};

[[nodiscard]] constexpr std::string_view renderPassKindName(RenderPassKind kind) noexcept;

struct RenderPassDesc {
    std::string               name{};
    RenderPassKind            kind{RenderPassKind::Custom};
    bool                      enabled{true};
    bool                      vulkanOnly{false};
    aru::graphics::ClearColor clearColor{0.08f, 0.10f, 0.14f, 1.0f};
};

struct RenderPassInfo {
    RenderPassId              id{invalidRenderPassId};
    std::string               name{};
    RenderPassKind            kind{RenderPassKind::Custom};
    bool                      enabled{true};
    bool                      vulkanOnly{false};
    aru::graphics::ClearColor clearColor{0.08f, 0.10f, 0.14f, 1.0f};
    uint32_t                  drawCalls{0u};
    uint32_t                  primitives{0u};
};
```

- `renderPassKindName()` mengembalikan `"Scene2D"`, `"Scene3D"`, `"UiOverlay"`, atau `"Custom"`.

### Kelas `RenderGraph`

```cpp
class RenderGraph {
    public:
    void                                          clear() noexcept;
    RenderPassId                                  addPass(RenderPassDesc desc);
    [[nodiscard]] size_t                          passCount() const noexcept;
    [[nodiscard]] std::span<const RenderPassInfo> passes() const noexcept;
    [[nodiscard]] const RenderPassInfo*           findPass(RenderPassId id) const noexcept;
    [[nodiscard]] const RenderPassInfo*           findPassByName(std::string_view name) const noexcept;
    bool                                          setPassEnabled(RenderPassId id, bool enabled) noexcept;
    bool                                          setPassClearColor(RenderPassId id, const aru::graphics::ClearColor& clearColor) noexcept;
    void                                          beginFrameStats() noexcept;
    bool                                          recordPassStats(RenderPassId id, uint32_t drawCalls, uint32_t primitives) noexcept;
    [[nodiscard]] uint32_t                        totalDrawCalls() const noexcept;
    [[nodiscard]] uint32_t                        totalPrimitives() const noexcept;
    [[nodiscard]] size_t                          enabledPassCount() const noexcept;
};
```

- `addPass()` memberikan ID berurutan mulai dari `1u` (`invalidRenderPassId` dikembalikan bila counter wrap ke `0u`).
- `beginFrameStats()` mereset `drawCalls` dan `primitives` seluruh pass menjadi `0u` tanpa mengubah status `enabled` maupun `clearColor`.
- `totalDrawCalls()` dan `totalPrimitives()` **hanya menjumlahkan pass dengan `enabled == true`**.
- `clear()` menghapus seluruh pass dan mereset generator ID kembali ke `1u`.

---

## 3. `aru.renderer:render2d.Camera2D`

Sumber: [camera2d.cppm](../../engine/modules/renderer/render2d/camera2d.cppm) · Namespace: `aru::render2d`

Value type kamera ortografis 2D yang **`std::is_trivially_copyable_v<Camera2D>`** dan bebas alokasi heap.

```cpp
struct Camera2D {
    aru::math::Vec2 position{0.0f, 0.0f};
    float           rotationRadians{0.0f};
    float           zoom{1.0f};
    aru::math::Vec2 viewportSize{1280.0f, 720.0f};

    [[nodiscard]] constexpr float  safeZoom() const noexcept;
    [[nodiscard]] aru::math::Mat4  viewMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4  projectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4  viewProjectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Vec2  screenToWorld(aru::math::Vec2 screenPos) const noexcept;
    [[nodiscard]] aru::math::Vec2  worldToScreen(aru::math::Vec2 worldPos) const noexcept;
    constexpr void                 pan(aru::math::Vec2 worldDelta) noexcept;
    void                           panByScreenDelta(aru::math::Vec2 screenDeltaPixels) noexcept;
    void                           zoomAt(float factor, aru::math::Vec2 screenAnchor) noexcept;
};
```

- `safeZoom()` membatasi zoom efektif minimum ke `0.05f` agar pembagian maupun transformasi selalu stabil.
- `projectionMatrix()` memakai `aru::math::Mat4::ortho(-halfW, halfW, -halfH, halfH, -100.0f, 100.0f)` dengan konvensi Vulkan NDC (kedalaman `[0, 1]`, `+halfH` terpetakan ke `-1.0` di atas dan `-halfH` ke `+1.0` di bawah); `viewportSize` dijaga minimal `1.0f` per sumbu.
- `viewMatrix()` menerapkan `scale(z, z, 1) * rotateZ(-rotationRadians) * translate(-position.x, -position.y, 0)`.
- `screenToWorld()` dan `worldToScreen()` saling invers eksak termasuk saat `rotationRadians != 0`.
- `pan()` menambah `position` langsung di ruang dunia; `panByScreenDelta()` mengonversi drag piksel layar ke dunia sambil memperhitungkan `rotationRadians` dan `safeZoom()`.
- `zoomAt()` memperbesar/memperkecil `zoom` (di-clamp minimal `0.05f`, mengabaikan `factor <= 0` atau non-finite seperti NaN/Inf) dan menggeser `position` agar titik dunia di bawah `screenAnchor` tetap diam.

---

## 4. `aru.renderer:render2d.Texture2D`

Sumber: [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) · Implementasi: [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_bridge.hpp](../../engine/headers/renderer/stb_image_bridge.hpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) · Namespace: `aru::render2d`

### Struktur Data

```cpp
struct DecodedImage {
    uint32_t               width{0u};
    uint32_t               height{0u};
    std::vector<std::byte> rgba8Pixels{};
};

struct Texture2D {
    aru::graphics::ImageHandle image{};
    uint32_t                   bindlessIndex{aru::graphics::invalidBindlessIndex};
    aru::graphics::Extent2D    extent{};
    aru::graphics::Format      format{aru::graphics::Format::Unknown};

    [[nodiscard]] constexpr bool isValid() const noexcept;
};
```

- `isValid()` mengembalikan `true` hanya bila `image.isValid()` dan `bindlessIndex != aru::graphics::invalidBindlessIndex`.

### Fungsi Decoding & Lifecycle GPU

```cpp
[[nodiscard]] aru::base::Result<DecodedImage> decodeImageFile(std::string_view path);
[[nodiscard]] aru::base::Result<DecodedImage> decodeImageMemory(std::span<const std::byte> encodedBytes);
[[nodiscard]] DecodedImage                    makeCheckerboardImage(uint32_t width, uint32_t height, uint32_t cellSize = 8u);

[[nodiscard]] aru::base::Result<Texture2D> createTexture2D(
    aru::graphics::handle::Device& device,
    aru::graphics::SamplerHandle   sampler,
    const DecodedImage&            image,
    aru::graphics::Format          format = aru::graphics::Format::R8G8B8A8Unorm
);

[[nodiscard]] aru::base::Result<Texture2D> loadTexture2D(
    aru::graphics::handle::Device& device,
    aru::graphics::SamplerHandle   sampler,
    std::string_view               path,
    aru::graphics::Format          format = aru::graphics::Format::R8G8B8A8Unorm
);

void destroyTexture2D(aru::graphics::handle::Device& device, Texture2D& texture) noexcept;
```

- **Isolasi `stb_image`:** `stb_image_impl.cpp` mengisolasi `#define STB_IMAGE_IMPLEMENTATION` dan `#include <stb_image.h>` di balik antarmuka privat `aru::render2d::detail::decodeRgba8FromFile()` / `decodeRgba8FromMemory()` ([stb_image_bridge.hpp](../../engine/headers/renderer/stb_image_bridge.hpp)) dengan *warning suppression* lokal (`-w` / `/w`). Kedua fungsi memanggil `stbi_set_flip_vertically_on_load(0)` dan memaksa output 4 kanal RGBA8.
- **Validasi Error:**
  - `decodeImageFile()` / `decodeImageMemory()` mengembalikan `ErrorCode::InvalidArgument` bila path atau span kosong, dan `ErrorCode::IoFailure` bila file hilang atau data gambar korup.
  - `createTexture2D()` hanya menerima format 4-byte RGBA/BGRA (`R8G8B8A8Unorm`, `R8G8B8A8Srgb`, `B8G8R8A8Unorm`, `B8G8R8A8Srgb`), memvalidasi ukuran `width * height * 4` bebas overflow (`OutOfRange`/`InvalidArgument`), memastikan `sampler` valid dan hidup (`InvalidHandle`), mengunggah piksel melalui `device.uploadImageData(..., ImageLayout::ShaderReadOnly)`, lalu mendaftarkannya ke tabel tekstur bindless.
- **`makeCheckerboardImage()`:** generator fallback prosedural RGBA8 (minimum `cellSize = 1u`; mengembalikan struct kosong bila `width == 0`, `height == 0`, atau ukuran overflow).
- **`destroyTexture2D()`:** melepas registrasi slot bindless, menghancurkan `ImageHandle`, dan mereset `texture` ke `{}`.

---

## 5. `aru.renderer:render2d.SpriteBatch`

Sumber: [sprite_batch.cppm](../../engine/modules/renderer/render2d/sprite_batch.cppm) · Implementasi: [sprite_batch.cpp](../../engine/sources/renderer/render2d/sprite_batch.cpp) · Shader: [shaders/sprite2d.slang](../../shaders/sprite2d.slang) · Namespace: `aru::render2d`

Batcher sprite 2D berbasiskan **Buffer Device Address (BDA)** dan **bindless texture array** yang merender seluruh sprite dalam satu frame (termasuk **1.024 sprite** atau lebih) hanya dengan **1 GPU draw call**.

### Tipe Deskripsi & Handle

```cpp
struct SpriteDesc {
    aru::math::Vec2 position{0.0f, 0.0f};
    aru::math::Vec2 size{64.0f, 64.0f};
    aru::math::Vec2 origin{0.5f, 0.5f};
    float           rotationRadians{0.0f};
    aru::math::Vec2 uvMin{0.0f, 0.0f};
    aru::math::Vec2 uvMax{1.0f, 1.0f};
    aru::math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    uint32_t        bindlessTextureIndex{0u};
    float           sortLayer{0.0f};
};

struct SpriteBatchDesc {
    aru::graphics::Format     colorFormat{aru::graphics::Format::R8G8B8A8Unorm};
    std::span<const uint32_t> shaderSpirvWords{};
    uint32_t                  maxFramesInFlight{2u};
    uint32_t                  initialSpriteCapacity{1024u};
};

using SpriteBatchOwner = aru::base::Owner<SpriteBatch>;

[[nodiscard]] aru::base::Result<SpriteBatchOwner> createSpriteBatch(
    aru::graphics::handle::Device& device,
    const SpriteBatchDesc&         desc
);
```

- `SpriteBatch` memenuhi konsep `aru::base::PinnedDataClass<SpriteBatch>` (copy & move `= delete`, konstruktor `private`, destruktor `public noexcept`).
- `handle::SpriteBatch` memegang referensi non-owning `SpriteBatch&` dan menyediakan seluruh API publik:

```cpp
namespace handle {
    class SpriteBatch {
        public:
        explicit SpriteBatch(aru::render2d::SpriteBatch& target) noexcept;

        void                                      begin(const Camera2D& camera) noexcept;
        void                                      drawSprite(const SpriteDesc& sprite);
        void                                      end();
        [[nodiscard]] aru::base::Result<uint32_t> flush(
            aru::graphics::handle::Device&              device,
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent
        );
        [[nodiscard]] aru::base::Result<void>     reloadPipeline(
            aru::graphics::handle::Device&                  device,
            std::span<const uint32_t>                       shaderSpirvWords,
            const aru::graphics::handle::TimelineSemaphore& retireTimeline,
            uint64_t                                        retireValue
        );
        [[nodiscard]] uint32_t                    spriteCount() const noexcept;
        [[nodiscard]] uint32_t                    lastDrawCallCount() const noexcept;
        void                                      destroy(aru::graphics::handle::Device& device) noexcept;
    };
}
```

### Layout GPU & Kontrak Shader (`shaders/sprite2d.slang`)

Seluruh layout C++ terverifikasi `static_assert` persis cocok dengan struct Slang di [shaders/sprite2d.slang](../../shaders/sprite2d.slang) (entry point `vsMain` & `fsMain`, `BlendMode::AlphaBlend`, `useBindlessTextures = true`):

| Struktur | Ukuran | Field & Urutan | Keterangan |
| :--- | :--- | :--- | :--- |
| **`GpuSpriteInstance`** *(non-exported di `sprite_batch.cppm`)* | **80 byte** | `Vec4 posAndSize`, `Vec4 uvRect`, `Vec4 color`, `Vec4 originAndRot`, `uint32_t textureIndex`, `uint32_t pad0`, `uint32_t pad1`, `uint32_t pad2` | `std::is_trivially_copyable_v`; disimpan di storage buffer `CpuToGpu` *persistently mapped* dengan BDA per frame-in-flight |
| **`PushConstants` / `SpritePushConstants`** | **80 byte** | `Vec4 vpCol0`, `Vec4 vpCol1`, `Vec4 vpCol2`, `Vec4 vpCol3`, `uint64_t instancesAddress` (pointer `GpuSpriteInstance*` di Slang), `uint32_t instanceCount`, `uint32_t pad0` | Kolom matriks `viewProjectionMatrix()` dikirim eksplisit per `Vec4` agar bebas perbedaan packing matrix antara C++ dan SPIR-V |

- **Bindless Sampling:** `shaders/sprite2d.slang` mendeklarasikan array global `Sampler2D gTextures[1024]` pada slot descriptor `(0, 0)`. Nilai `bindlessTextureIndex == 0u` dirender sebagai quad berwarna solid (`input.color`) tanpa sampling tekstur; nilai selain `0u` disampel dengan `NonUniformResourceIndex(input.textureIndex)` lalu dikalikan `input.color`.
- **Sorting Stabil:** `drawSprite()` mendeteksi apakah urutan `sortLayer` turun; bila ya, `end()` (dan pengaman di `flush()`) menjalankan `std::stable_sort` menaik berdasarkan `sortLayer`.
- **Dynamic Buffer Growth:** bila jumlah sprite melebihi `capacitySprites` pada slot `frameSlot`, `flush()` menggandakan kapasitas (`max(capacity * 2, count)`, dibatasi `UINT32_MAX / 6`), mengalokasikan buffer baru, lalu menghancurkan buffer lama pada slot tersebut.
- **Safe Pipeline Hot-Reload (`reloadPipeline()` — *Phase 7C*):** Memvalidasi `shaderSpirvWords` tidak kosong, `colorFormat != Format::Unknown`, dan `retireTimeline.isValid()`, lalu mengompilasi pipeline baru **terlebih dahulu**. Jika kompilasi gagal, pipeline aktif tetap utuh tanpa diubah. Jika sukses, pipeline lama dijadwalkan untuk dihancurkan secara aman lewat `device.deferDestroyPipeline(batch.pipeline, retireTimeline, retireValue)` (bila penjadwalan gagal, pipeline baru langsung dihancurkan agar tidak terjadi leak) sebelum mengganti `batch.pipeline`.
- **1 GPU Draw Call:** seluruh `count` sprite dipancarkan lewat satu panggilan `cmd.draw(count * 6u)`. `flush()` mengembalikan `0u` tanpa error bila tidak ada sprite atau `targetExtent` memiliki lebar/tinggi `0`.
- **Shutdown Bersih:** selalu panggil `spriteBatch.destroy(device)` setelah `device.waitIdle()` agar seluruh buffer instance per-slot dan pipeline terbebas sebelum destruksi device.

---

## 6. `aru.renderer:render3d.Camera3D` *(Phase 6B–7A)*

Sumber: [camera3d.cppm](../../engine/modules/renderer/render3d/camera3d.cppm) · Namespace: `aru::render3d`

Value type sinar `Ray3D` dan kamera orbit 3D `Camera3D` yang masing-masing **`std::is_trivially_copyable_v`** dan bebas alokasi heap, dengan konvensi **Vulkan NDC** (kedalaman `[0, 1]` dan *Y-flip* aktif).

```cpp
struct Ray3D {
    aru::math::Vec3 origin{};
    aru::math::Vec3 direction{0.0f, 0.0f, -1.0f};
};

struct Camera3D {
    aru::math::Vec3 target{0.0f, 0.5f, 0.0f};
    float           distance{5.8f};
    float           yawRadians{0.62f};
    float           pitchRadians{0.40f};
    float           fovYRadians{0.78539816f};
    float           nearPlane{0.1f};
    float           farPlane{200.0f};
    aru::math::Vec2 viewportSize{1280.0f, 720.0f};

    static constexpr float minDistance = 0.8f;
    static constexpr float maxDistance = 80.0f;
    static constexpr float maxPitch    = 1.48f;

    [[nodiscard]] float           safeDistance() const noexcept;
    [[nodiscard]] float           aspectRatio() const noexcept;
    [[nodiscard]] aru::math::Vec3 position() const noexcept;
    [[nodiscard]] aru::math::Vec3 forward() const noexcept;
    [[nodiscard]] aru::math::Vec3 right() const noexcept;
    [[nodiscard]] aru::math::Vec3 up() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 projectionMatrix() const noexcept;
    [[nodiscard]] aru::math::Mat4 viewProjectionMatrix() const noexcept;
    [[nodiscard]] Ray3D           screenPointToRay(aru::math::Vec2 localPixel) const noexcept;
    void                          orbit(float deltaYaw, float deltaPitch) noexcept;
    void                          pan(float deltaRight, float deltaUp) noexcept;
    void                          zoom(float factor) noexcept;
    constexpr void                reset() noexcept;
};
```

- `safeDistance()` mengembalikan `5.8f` bila non-finite, atau di-clamp dalam `[minDistance, maxDistance]` (`[0.8f, 80.0f]`).
- `aspectRatio()` menjaga kedua komponen `viewportSize` minimal `1.0f`.
- `forward()`, `right()`, `up()` membentuk basis ortonormal *right-handed* dengan fallback aman saat degenerasi.
- `projectionMatrix()` memakai `aru::math::Mat4::perspective(safeFov, aspectRatio(), safeNear, safeFar, true)` (Vulkan NDC `[0, 1]`, `+Y` view → `-Y` NDC).
- `screenPointToRay(localPixel)` *(Phase 7A)* mengonversi koordinat piksel lokal viewport (origin kiri-atas, `+Y` ke bawah) ke `Ray3D` ternormalisasi dengan `origin = position()`, `ndcX = (2 * x / w) - 1`, `ndcY = 1 - (2 * y / h)`, dan fallback aman ke `forward()` bila hasil normalisasi degenerat.
- `orbit(deltaYaw, deltaPitch)` meng-clamp `pitchRadians` ke `[-maxPitch, maxPitch]` (`[-1.48f, 1.48f]`) dan mengabaikan input non-finite.
- `pan(deltaRight, deltaUp)` menggeser `target` sepanjang `right() * deltaRight + up() * deltaUp`.
- `zoom(factor)` mengabaikan `factor <= 0.0f` atau non-finite (NaN/Inf), lalu meng-clamp `distance` dalam `[0.8f, 80.0f]`.
- `reset()` mengembalikan seluruh parameter orbit/perspektif ke default sambil mempertahankan `viewportSize`.

---

## 7. `aru.renderer:render3d.Mesh` *(Phase 6B)*

Sumber: [mesh.cppm](../../engine/modules/renderer/render3d/mesh.cppm) · Implementasi: [mesh.cpp](../../engine/sources/renderer/render3d/mesh.cpp) · Namespace: `aru::render3d`

Representasi mesh 3D prosedural bawaan (**tanpa dependensi eksternal baru**) yang diunggah ke memori `GpuOnly` dengan **Buffer Device Address (BDA)** pada vertex buffer dan index buffer `Uint32`.

### Struktur Data

```cpp
struct alignas(16) Vertex3D {
    aru::math::Vec4 posU{};     // xyz = position, w = u
    aru::math::Vec4 normalV{};  // xyz = unit normal, w = v
    aru::math::Vec4 color{};    // rgba vertex color
};

static_assert(sizeof(Vertex3D) == 48u);
static_assert(std::is_trivially_copyable_v<Vertex3D>);

struct MeshData {
    std::vector<Vertex3D> vertices{};
    std::vector<uint32_t> indices{};
};

struct GpuMesh {
    aru::graphics::BufferHandle vertexBuffer{};
    aru::graphics::BufferHandle indexBuffer{};
    uint64_t                    vertexBufferAddress{0u};
    uint32_t                    vertexCount{0u};
    uint32_t                    indexCount{0u};

    [[nodiscard]] bool isValid() const noexcept;
};
```

### Builder Prosedural & Lifecycle GPU

```cpp
[[nodiscard]] MeshData makePyramidMesh(float baseSize = 1.4f, float height = 1.6f);
[[nodiscard]] MeshData makeCubeMesh(float size = 1.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
[[nodiscard]] MeshData makePlaneMesh(float width = 4.0f, float depth = 4.0f, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
[[nodiscard]] MeshData makeUvSphereMesh(float radius = 0.5f, uint32_t rings = 16u, uint32_t sectors = 24u, const aru::math::Vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});

[[nodiscard]] aru::base::Result<GpuMesh> uploadMesh(aru::graphics::handle::Device& device, const MeshData& data);
void                                     destroyMesh(aru::graphics::handle::Device& device, GpuMesh& mesh) noexcept;
```

- Seluruh builder menghasilkan winding **CCW outward** dan normal satuan. `makePyramidMesh()` memiliki alas pada `y = 0.0f` dan puncak pada `y = height`; `makeCubeMesh()` terpusat di `(0, 0, 0)` dengan rentang `y ∈ [-size/2, +size/2]`; `makePlaneMesh()` terletak pada `y = 0.0f`; `makeUvSphereMesh()` membatasi `rings`/`sectors` minimal `3u`.
- `uploadMesh()` memvalidasi `vertices`/`indices` tidak kosong (`InvalidArgument`), batas `uint32_t` dan seluruh indeks `< vertexCount` (`OutOfRange`), lalu membuat & mengunggah buffer `GpuOnly` (vertex buffer dengan `Vertex | DeviceAddress | TransferDst`, index buffer dengan `Index | TransferDst`). Bila tahap tengah gagal, buffer yang sudah dibuat langsung dibersihkan.
- `destroyMesh()` menghancurkan kedua buffer dan mereset `mesh` ke `{}` (pastikan GPU sudah selesai memakai buffer terlebih dahulu).

---

## 8. `aru.renderer:render3d.Renderer3D` *(Phase 6B)*

Sumber: [renderer3d.cppm](../../engine/modules/renderer/render3d/renderer3d.cppm) · Implementasi: [renderer3d.cpp](../../engine/sources/renderer/render3d/renderer3d.cpp) · Shader: [shaders/mesh3d.slang](../../shaders/mesh3d.slang), [shaders/grid3d.slang](../../shaders/grid3d.slang), [shaders/gizmo3d.slang](../../shaders/gizmo3d.slang) · Namespace: `aru::render3d`

Renderer 3D ringan/*stylized* berbasis **BDA vertex pulling**, **depth buffer** (`D32Sfloat` / `D24UnormS8Uint`), **infinite analytical 3D floor grid**, dan **3D transform gizmo + corner orientation triad**.

### Tipe Deskripsi & *Pinned Data Class*

```cpp
struct SceneLighting3D {
    aru::math::Vec3 lightDirection{-0.45f, -0.82f, -0.35f};
    float           lightIntensity{1.15f};
    aru::math::Vec4 skyColor{0.34f, 0.44f, 0.62f, 1.0f};
    aru::math::Vec4 groundColor{0.11f, 0.10f, 0.14f, 1.0f};
};

struct MeshDrawDesc {
    aru::math::Mat4 modelMatrix{aru::math::Mat4::identity()};
    aru::math::Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    aru::math::Vec4 rimColor{0.40f, 0.72f, 1.0f, 0.45f};
    float           rimPower{3.0f};
};

struct Grid3DDesc {
    float gridSpacing{1.0f};
    float majorInterval{5.0f};
    float fadeDistance{36.0f};
    float gridExtent{64.0f};
    float axisWidth{1.6f};
    float opacity{0.72f};
};

struct Gizmo3DDesc {
    aru::math::Vec3 origin{0.0f, 0.0f, 0.0f};
    float           worldScaleFactor{0.16f};
    bool            drawWorldGizmo{true};
    bool            drawCornerTriad{true};
    float           cornerNdcX{0.82f};
    float           cornerNdcY{-0.76f};
    float           cornerHalfSize{0.13f};
    uint32_t        highlightedAxis{0u}; // 0 = None, 1 = X, 2 = Y, 3 = Z
};

struct Renderer3DDesc {
    aru::graphics::Format     colorFormat{aru::graphics::Format::R8G8B8A8Unorm};
    aru::graphics::Format     depthFormat{aru::graphics::Format::D32Sfloat};
    std::span<const uint32_t> meshSpirvWords{};
    std::span<const uint32_t> gridSpirvWords{};
    std::span<const uint32_t> gizmoSpirvWords{};
    uint32_t                  maxFramesInFlight{2u};
    uint32_t                  initialDrawCapacity{256u};
};

struct Renderer3DReloadDesc {
    std::span<const uint32_t> meshSpirvWords{};
    std::span<const uint32_t> gridSpirvWords{};
    std::span<const uint32_t> gizmoSpirvWords{};
};

using Renderer3DOwner = aru::base::Owner<Renderer3D>;

[[nodiscard]] aru::base::Result<Renderer3DOwner> createRenderer3D(
    aru::graphics::handle::Device& device,
    const Renderer3DDesc&          desc
);
```

- `Renderer3D` memenuhi konsep `aru::base::PinnedDataClass<Renderer3D>` (copy & move `= delete`, konstruktor `private`, destruktor `public noexcept`).
- `handle::Renderer3D` memegang referensi non-owning `Renderer3D&` dan menyediakan seluruh API publik:

```cpp
namespace handle {
    class Renderer3D {
        public:
        explicit Renderer3D(aru::render3d::Renderer3D& target) noexcept;

        void                                      begin(const Camera3D& camera, const SceneLighting3D& lighting = {}) noexcept;
        void                                      drawMesh(const GpuMesh& mesh, const MeshDrawDesc& drawDesc);
        void                                      end() noexcept;
        [[nodiscard]] aru::base::Result<void>     uploadFrameData(aru::graphics::handle::Device& device, uint32_t frameSlot);
        [[nodiscard]] aru::base::Result<uint32_t> flushMeshes(
            aru::graphics::handle::Device&              device,
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            bool                                        wireframe = false
        );
        [[nodiscard]] aru::base::Result<uint32_t> flushGrid(
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            const Grid3DDesc&                           gridDesc = {}
        );
        [[nodiscard]] aru::base::Result<uint32_t> flushGizmo(
            const aru::graphics::handle::CommandBuffer& cmd,
            uint32_t                                    frameSlot,
            aru::graphics::Extent2D                     targetExtent,
            const Gizmo3DDesc&                          gizmoDesc = {}
        );
        [[nodiscard]] aru::base::Result<void>     reloadPipelines(
            aru::graphics::handle::Device&                  device,
            const Renderer3DReloadDesc&                     desc,
            const aru::graphics::handle::TimelineSemaphore& retireTimeline,
            uint64_t                                        retireValue
        );
        [[nodiscard]] bool                        isWireframeSupported() const noexcept;
        [[nodiscard]] uint32_t                    queuedMeshCount() const noexcept;
        [[nodiscard]] uint32_t                    lastMeshDrawCalls() const noexcept;
        void                                      destroy(aru::graphics::handle::Device& device) noexcept;
    };
}
```

### Shader Slang, Pencahayaan, Grid, Gizmo & Layout GPU

| Shader | Pipeline State Utama | Layout Data & Push Constant | Fitur Visual |
| :--- | :--- | :--- | :--- |
| [shaders/mesh3d.slang](../../shaders/mesh3d.slang) → `mesh3d.spv` | Solid (`PolygonMode::Fill`, `CullMode::Back`) & opsional Wireframe (`PolygonMode::Line`, `CullMode::None` bila `fillModeNonSolid` didukung); `BlendMode::Opaque`, `depthTestEnable = true`, `depthWriteEnable = true`, `CompareOp::LessOrEqual` | `GpuFrame3D` (**192B**), `GpuMeshDrawItem` (**144B**, kolom model & normal matrix eksplisit), `MeshPushConstants` (**32B**: `frameAddress`, `drawsAddress`, `verticesAddress`, `drawIndex`, `pad0`) | *Stylized* **directional wrapped + toon-banded diffuse**, **hemisphere ambient** (`groundColor ↔ skyColor`), dan **Fresnel rim light** (`rimColor`, `rimPower`) |
| [shaders/grid3d.slang](../../shaders/grid3d.slang) → `grid3d.spv` | `CullMode::None`, `BlendMode::AlphaBlend`, **`depthTestEnable = true`, `depthWriteEnable = false`**, `CompareOp::LessOrEqual` | `GridPushConstants` (**32B**: `frameAddress`, `gridSpacing`, `majorInterval`, `fadeDistance`, `gridExtent`, `axisWidth`, `opacity`) | **Infinite 3D floor grid** analitis berbasis **`fwidth`** (garis minor, major, sumbu X merah & sumbu Z biru, *radial fade* + *grazing fade*), **tanpa `discard`** |
| [shaders/gizmo3d.slang](../../shaders/gizmo3d.slang) → `gizmo3d.spv` | `CullMode::None`, `BlendMode::AlphaBlend`, **`depthTestEnable = false`, `depthWriteEnable = false`**, `CompareOp::Always` | `GizmoVertex` (**32B**, vertex buffer `GpuOnly` statis), `GizmoPushConstants` (**64B**: `frameAddress`, `verticesAddress`, `originAndScale`, `cornerRect`, `mode`, `highlightedAxis`, `pad1`, `pad2`) | **3D transform gizmo** di ruang dunia (`mode = 0u`, panah X/Y/Z, quad bidang XY/XZ/YZ, kubus origin, **highlight kuning `float4(1.0, 0.92, 0.28, 1.0)`** untuk sumbu `highlightedAxis` `1=X, 2=Y, 3=Z` saat hover/drag) + **corner orientation triad** di ruang NDC (`mode = 1u`, selalu `highlightedAxis = 0u`) |

- **Pertumbuhan Dinamis Draw Buffer:** Bila `queuedMeshCount()` melebihi `capacityDraws` pada `frameSlot`, `flushMeshes()` menggandakan kapasitas buffer (`max(capacity * 2, drawCount)`, dibatasi `maxDrawCapacity = 1u << 22u`).
- **Safe Pipeline Hot-Reload (`reloadPipelines()` — *Phase 7C*):** Setiap field `Renderer3DReloadDesc` bersifat opsional (span kosong dilewati; bila ketiganya kosong langsung mengembalikan `{}`). Seluruh pipeline yang diminta (*solid* + opsional *wireframe* mesh, grid, gizmo) dikompilasi **terlebih dahulu** sebelum menyentuh pipeline aktif. Jika satu pun gagal, seluruh pipeline kandidat baru langsung dihancurkan dan pipeline lama tetap utuh tanpa diubah. Sebelum menukar handle, kevalidan handle lama dicek lalu dipensiunkan secara aman melalui `device.deferDestroyPipeline(..., retireTimeline, retireValue)`.
- **Normal Matrix Aman:** `drawMesh()` menghitung matriks normal *inverse-transpose* kolom 3×3 menggunakan kofaktor dengan fallback aman bila determinan mendekati nol (`<= 1e-8f`).
- **Empty / Zero-Extent Guard:** `flushMeshes()`, `flushGrid()`, dan `flushGizmo()` mengembalikan `0u` tanpa error saat `targetExtent` nol atau antrean kosong / kedua opsi gizmo nonaktif.
- **Shutdown Bersih:** Panggil `renderer3d.destroy(device)` dan `destroyMesh(device, mesh)` setelah `device.waitIdle()`.

---

## 9. Contoh Penggunaan (`import aru;`) — 1.024 Sprite dalam 1 Draw Call

Contoh berikut mengasumsikan `device`, `cmd` (sudah berada di dalam `beginRendering()`), `sampler`, `iconTexture`, dan `spriteSpirvWords` (`sprite2d.spv`) sudah aktif:

```cpp
#include <cstdint>
#include <span>
#include <utility>

import aru;

aru::base::Result<uint32_t> render1024Sprites(
    aru::graphics::handle::Device&              device,
    const aru::graphics::handle::CommandBuffer& cmd,
    const aru::render2d::Texture2D&             iconTexture,
    std::span<const uint32_t>                   spriteSpirvWords,
    aru::graphics::Extent2D                     targetExtent,
    uint32_t                                    frameSlot
) {
    auto batchResult = aru::render2d::createSpriteBatch(device, aru::render2d::SpriteBatchDesc{
        .colorFormat           = aru::graphics::Format::R8G8B8A8Unorm,
        .shaderSpirvWords      = spriteSpirvWords,
        .maxFramesInFlight     = 2u,
        .initialSpriteCapacity = 1024u
    });
    if (!batchResult.has_value()) {
        return aru::base::makeUnexpected(batchResult.error().code, batchResult.error().message);
    }

    aru::render2d::SpriteBatchOwner    batchOwner = std::move(batchResult.value());
    aru::render2d::handle::SpriteBatch spriteBatch{*batchOwner};

    aru::render2d::Camera2D camera{};
    camera.viewportSize = {static_cast<float>(targetExtent.width), static_cast<float>(targetExtent.height)};

    spriteBatch.begin(camera);
    for (uint32_t i = 0u; i < 1024u; ++i) {
        const float x          = -384.0f + static_cast<float>(i % 32u) * 24.0f;
        const float y          = -384.0f + static_cast<float>(i / 32u) * 24.0f;
        const bool  isTextured = (i & 1u) == 0u;
        spriteBatch.drawSprite(aru::render2d::SpriteDesc{
            .position             = {x, y},
            .size                 = {18.0f, 18.0f},
            .origin               = {0.5f, 0.5f},
            .rotationRadians      = 0.0f,
            .uvMin                = {0.0f, 0.0f},
            .uvMax                = {1.0f, 1.0f},
            .color                = {1.0f, isTextured ? 1.0f : 0.6f, isTextured ? 1.0f : 0.3f, 1.0f},
            .bindlessTextureIndex = isTextured ? iconTexture.bindlessIndex : 0u,
            .sortLayer            = static_cast<float>(i % 8u)
        });
    }
    spriteBatch.end();

    const auto drawCalls = spriteBatch.flush(device, cmd, frameSlot, targetExtent);
    spriteBatch.destroy(device); // pastikan GPU sudah selesai memakai buffer sebelum destroy di aplikasi nyata
    return drawCalls; // bernilai 1u untuk seluruh 1.024 sprite
}
```

---

## 10. Status Verifikasi

- **Unit test ([tests/renderer_tests.cpp](../../tests/renderer_tests.cpp), `aru_renderer_tests`):** **9/9 PASS**
  1. `renderer.RenderGraph lifecycle and pass stats` — registrasi, lookup ID/nama, `setPassEnabled()`, `setPassClearColor()`, reset `beginFrameStats()`, eksklusi pass nonaktif dari `totalDrawCalls()`/`totalPrimitives()`.
  2. `renderer.Camera2D ortho, screenToWorld, worldToScreen, pan, and zoomAt` — round-trip dengan rotasi+zoom, cek Vulkan NDC Y-down, `pan()`, `panByScreenDelta()`, `zoomAt()` tahan NaN/Inf/negatif & clamp `0.05f`.
  3. `renderer.Texture2D stb_image decode and procedural fallback` — decode `assets/icon.png` dari file & memori, error path kosong/hilang/korup, dan `makeCheckerboardImage(64, 64, 8)`.
  4. `renderer.SpriteBatch 1024 sprites in 1 GPU draw call` — kapasitas awal **`256`** tumbuh dinamis ke **`1024`**, campuran sprite bertekstur & solid dengan `sortLayer` acak dirender dalam **`1` GPU draw call**, `0` leaks (`images=0`, `samplers=0`, `bindless=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `pending=0`, `allocations=0`), **0 Vulkan validation errors & warnings**.
  5. `renderer.Camera3D orbit, pan, zoom, and Vulkan NDC projection` — basis ortonormal, jarak `safeDistance()`, proyeksi perspektif Vulkan NDC `[0, 1]` Y-flip, clamp `orbit()`/`zoom()`, tahan NaN/Inf/negatif, dan `reset()`.
  6. `renderer.Camera3D screenPointToRay` *(Phase 7A)* — verifikasi arah sinar tengah sejajar `forward()`, komponen kiri/kanan/atas/bawah sesuai layar lokal, dan panjang vektor arah satuan.
  7. `renderer.Procedural 3D meshes winding, indices, and normals` — validasi indeks, jumlah kelipatan 3, panjang normal satuan, dan rentang tinggi/posisi untuk `pyramid`, `cube`, `plane`, dan `sphere`.
  8. `renderer.Renderer3D meshes, grid, gizmo with D32Sfloat depth buffer` — upload & render 3 mesh (pertumbuhan buffer `2 → >=3`), mode solid + wireframe kondisional, `flushGrid()`, `flushGizmo()` (termasuk `highlightedAxis`), guard extent nol & antrean kosong, **0 leaks**, **0 Vulkan validation errors & warnings**.
  9. `renderer.Pipeline hot-reload and deferred destruction` *(Phase 7C)* — verifikasi `reloadPipeline()` (`SpriteBatch`) & `reloadPipelines()` (`Renderer3D`), ketahanan terhadap SPIR-V rusak (pipeline lama tetap utuh), dan pelepasan *deferred destruction* via `TimelineSemaphore` dengan **0 leaks** & **0 Vulkan validation errors/warnings**.
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada seluruh tipe utama 2D/3D, `static_assert(aru::base::PinnedDataClass<aru::render2d::SpriteBatch>)`, `static_assert(aru::base::PinnedDataClass<aru::render3d::Renderer3D>)`, `static_assert(std::is_trivially_copyable_v<aru::render2d::Camera2D>)`, `static_assert(std::is_trivially_copyable_v<aru::render3d::Camera3D>)`, `static_assert(std::is_trivially_copyable_v<aru::render3d::Ray3D>)`, `static_assert(sizeof(GpuSpriteInstance) == 80u)`, `static_assert(sizeof(SpritePushConstants) == 80u)`, `static_assert(sizeof(Vertex3D) == 48u)`, `static_assert(sizeof(GpuFrame3D) == 192u)`, `static_assert(sizeof(GpuMeshDrawItem) == 144u)`, `static_assert(sizeof(GizmoVertex) == 32u)`, `static_assert(sizeof(MeshPushConstants) == 32u)`, `static_assert(sizeof(GridPushConstants) == 32u)`, dan `static_assert(sizeof(GizmoPushConstants) == 64u)`.

---

## 11. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Referensi API Math](math.md) — `aru::math::Vec2`, `Vec3`, `Vec4`, `Mat4::ortho`, & `Mat4::perspective`
- [Referensi API Graphics](graphics.md) — `ImageHandle`, `SamplerHandle`, *depth buffer*, *bindless textures*, & BDA
- [Referensi API Engine](engine.md) — `aru.engine` (`Scene`, `StepApp`, `ARUCSN 1`, `AssetRegistry`)
- [Referensi API Editor](editor.md) — Integrasi *live* `RenderGraph`, `Camera3D`, `Renderer3D`, `Camera2D`, `SpriteBatch`, & `ViewportInteraction` di `aru_editor.exe`
- [Panduan Build](../building.md) — Target `aru_renderer`, shader Slang (`sprite2d.spv`, `mesh3d.spv`, `grid3d.spv`, `gizmo3d.spv`), & integrasi `FetchContent(stb)`
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 6A–7A & rencana Phase 7B–7D
