# Referensi API Renderer — `aru.renderer`

Dokumen ini adalah referensi API resmi untuk primary module **`aru.renderer`** (target pustaka CMake **`aru_renderer`**). Seluruh deklarasi, nilai default, struktur data, enum, ukuran layout GPU, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 6A**.

> **Konvensi & Isolasi Dependensi Utama:**
> - Primary module adalah **`aru.renderer`** dengan dua subnamespace: **`aru::renderer`** (graf pass) dan **`aru::render2d`** (kamera, tekstur, & sprite batch 2D) — tanpa prefiks `core::`.
> - **`aru.renderer` diekspor ulang oleh facade publik `aru`** ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) bersama `aru.core`. Target runtime **`aru`** dan **`aru_sandbox.exe`** tetap memiliki **0 byte** `aru_ui`, `aru_editor_lib`, maupun `stb_truetype`.
> - **`stb_image.h` terisolasi penuh** di dalam satu translation unit implementasi ([engine/sources/renderer/stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp)) dengan *warning suppression* lokal (`-w` / `/w`) dan `stbi_set_flip_vertically_on_load(0)` — nol kebocoran header maupun simbol backend ke file `.cppm`.
> - **Zero Exceptions & Zero Virtualism:** Seluruh operasi yang dapat gagal mengembalikan `aru::base::Result<T>` (`std::expected<T, Error>`), tanpa `throw`/`try`/`catch`, `virtual`, RTTI, maupun `std::function`.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.renderer:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Namespace | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.renderer` | [engine/modules/renderer/lib.cppm](../../engine/modules/renderer/lib.cppm) | — (*facade*) | — | Me-re-export `:graph.RenderGraph`, `:render2d.Camera2D`, `:render2d.Texture2D`, `:render2d.SpriteBatch` |
| `aru.renderer:graph.RenderGraph` | [render_graph.cppm](../../engine/modules/renderer/graph/render_graph.cppm) | [render_graph.cpp](../../engine/sources/renderer/graph/render_graph.cpp) | `aru::renderer` | `RenderPassId`, `invalidRenderPassId`, `RenderPassKind`, `renderPassKindName()`, `RenderPassDesc`, `RenderPassInfo`, `RenderGraph` |
| `aru.renderer:render2d.Camera2D` | [camera2d.cppm](../../engine/modules/renderer/render2d/camera2d.cppm) | — (*interface-only*) | `aru::render2d` | Value type trivially copyable `Camera2D` (proyeksi ortografis Vulkan, konversi koordinat, `pan`, `zoomAt`) |
| `aru.renderer:render2d.Texture2D` | [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) | [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) | `aru::render2d` | `DecodedImage`, `Texture2D`, `decodeImageFile()`, `decodeImageMemory()`, `makeCheckerboardImage()`, `createTexture2D()`, `loadTexture2D()`, `destroyTexture2D()` |
| `aru.renderer:render2d.SpriteBatch` | [sprite_batch.cppm](../../engine/modules/renderer/render2d/sprite_batch.cppm) | [sprite_batch.cpp](../../engine/sources/renderer/render2d/sprite_batch.cpp) | `aru::render2d` | `SpriteDesc`, `SpriteBatchDesc`, *pinned data class* `SpriteBatch`, `SpriteBatchOwner`, `createSpriteBatch()`, `handle::SpriteBatch` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Graph[":graph.RenderGraph"]
    Cam[":render2d.Camera2D"]
    Tex[":render2d.Texture2D"]
    Batch[":render2d.SpriteBatch"]
    Facade["aru.renderer"]
    Aru["aru (runtime facade)"]

    Core --> Graph
    Core --> Cam
    Core --> Tex
    Core --> Batch
    Cam --> Batch
    Graph --> Facade
    Cam --> Facade
    Tex --> Facade
    Batch --> Facade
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

Sumber: [texture2d.cppm](../../engine/modules/renderer/render2d/texture2d.cppm) · Implementasi: [texture2d.cpp](../../engine/sources/renderer/render2d/texture2d.cpp), [stb_image_bridge.hpp](../../engine/sources/renderer/stb_image_bridge.hpp), [stb_image_impl.cpp](../../engine/sources/renderer/stb_image_impl.cpp) · Namespace: `aru::render2d`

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

- **Isolasi `stb_image`:** `stb_image_impl.cpp` mengisolasi `#define STB_IMAGE_IMPLEMENTATION` dan `#include <stb_image.h>` di balik antarmuka privat `aru::render2d::detail::decodeRgba8FromFile()` / `decodeRgba8FromMemory()` ([stb_image_bridge.hpp](../../engine/sources/renderer/stb_image_bridge.hpp)) dengan *warning suppression* lokal (`-w` / `/w`). Kedua fungsi memanggil `stbi_set_flip_vertically_on_load(0)` dan memaksa output 4 kanal RGBA8.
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
- **1 GPU Draw Call:** seluruh `count` sprite dipancarkan lewat satu panggilan `cmd.draw(count * 6u)`. `flush()` mengembalikan `0u` tanpa error bila tidak ada sprite atau `targetExtent` memiliki lebar/tinggi `0`.
- **Shutdown Bersih:** selalu panggil `spriteBatch.destroy(device)` setelah `device.waitIdle()` agar seluruh buffer instance per-slot dan pipeline terbebas sebelum destruksi device.

---

## 6. Contoh Penggunaan (`import aru;`) — 1.024 Sprite dalam 1 Draw Call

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

## 7. Status Verifikasi

- **Unit test ([tests/renderer_tests.cpp](../../tests/renderer_tests.cpp), `aru_renderer_tests`):** **4/4 PASS**
  1. `renderer.RenderGraph lifecycle and pass stats` — registrasi, lookup ID/nama, `setPassEnabled()`, `setPassClearColor()`, reset `beginFrameStats()`, eksklusi pass nonaktif dari `totalDrawCalls()`/`totalPrimitives()`.
  2. `renderer.Camera2D ortho, screenToWorld, worldToScreen, pan, and zoomAt` — round-trip dengan rotasi+zoom, cek Vulkan NDC Y-down, `pan()`, `panByScreenDelta()`, `zoomAt()` tahan NaN/Inf/negatif & clamp `0.05f`.
  3. `renderer.Texture2D stb_image decode and procedural fallback` — decode `assets/icon.png` dari file & memori, error path kosong/hilang/korup, dan `makeCheckerboardImage(64, 64, 8)`.
  4. `renderer.SpriteBatch 1024 sprites in 1 GPU draw call` — kapasitas awal **`256`** tumbuh dinamis ke **`1024`**, campuran sprite bertekstur & solid dengan `sortLayer` acak dirender dalam **`1` GPU draw call**, `0` leaks (`images=0`, `samplers=0`, `bindless=0`, `pipelines=0`, `shaders=0`, `buffers=0`, `pending=0`, `allocations=0`), **0 Vulkan validation errors & warnings**.
- **Static checks:** `static_assert(!std::is_polymorphic_v<...>)` pada seluruh tipe utama, `static_assert(aru::base::PinnedDataClass<aru::render2d::SpriteBatch>)`, `static_assert(std::is_trivially_copyable_v<aru::render2d::Camera2D>)`, serta `static_assert(sizeof(GpuSpriteInstance) == 80u)` & `static_assert(sizeof(SpritePushConstants) == 80u)`.

---

## 8. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Referensi API Math](math.md) — `aru::math::Vec2`, `Vec4`, & `Mat4::ortho`
- [Referensi API Graphics](graphics.md) — `ImageHandle`, `SamplerHandle`, *bindless textures*, & BDA
- [Referensi API Editor](editor.md) — Integrasi *live* `RenderGraph`, `Camera2D`, & `SpriteBatch` di `aru_editor.exe`
- [Panduan Build](../building.md) — Target `aru_renderer`, `sprite2d.spv`, & integrasi bersama `FetchContent(stb)`
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 6A & rencana Phase 6B
