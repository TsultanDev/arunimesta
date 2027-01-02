# Referensi API Graphics — `aru.core:graphics.*` (Phase 3A–6B)

Dokumen ini adalah referensi API resmi untuk seluruh **14 partisi** Layer 3 (*Vulkan 1.3/1.4 Bootstrap, Presentation, Memory/Buffer, Image/Sampler/Bindless, Shader, Dynamic Rendering Pipeline & Depth Buffer*) pada primary module **`aru.core`** (partisi `:graphics.*`). Seluruh deklarasi, tipe, konstanta, enum, struct, nilai default, dan signature di bawah mengacu langsung pada implementasi aktual **C++26 GCC** pasca-refaktor *single pinned `class T` + caller-owned RAII `Handle<T>`*.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:graphics.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::graphics`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `uint64_t`, `int32_t`, `int64_t`, `float`, `size_t`).
> - Penamaan: `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (seluruh variabel, konstanta modul, parameter, member privat, & field struct publik seperti `*Desc`).
> - **Kepemilikan Hybrid:**
>   - *Hierarki Inti* (`Loader`, `Surface`, `Instance`, `Device`, `Swapchain`, `CommandPool`, `CommandBuffer`, `BinarySemaphore`, `TimelineSemaphore`): satu **`class T`** tunggal *pinned* (`= delete("...")`) dengan kepemilikan RAII caller via **`aru::base::Handle<T>`** (`*Handle`). Tanpa `namespace handle`.
>   - *Parent-owned Non-Creatable* (`Adapter`, `Queue`, `Swapchain::renderFinishedSemaphore`): dikembalikan sebagai **`std::reference_wrapper<...>`** (tidak bisa diinstansiasi atau dihancurkan langsung oleh caller).
>   - *Resource GPU Dinamis* (`Buffer`, `Image`, `Sampler`, `Shader`, `Pipeline`): disimpan di `ResourcePool` milik `Device` dan diakses via **`GenerationalHandle`** (`BufferHandle`, `ImageHandle`, `SamplerHandle`, `ShaderHandle`, `PipelineHandle`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, RTTI (`-fno-rtti`), maupun `std::function`.
> - **Isolasi Backend Penuh:** Seluruh file `.cppm` bebas dari header, tipe, maupun simbol OS/Vulkan/alokator (`<vulkan/vulkan.h>`, `<windows.h>`, `Vk*`, `vk*`, `HWND`, `HINSTANCE`, `DWORD`).

---

## 1. Ringkasan Modul & Pemetaan File

Seluruh 14 partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), lalu oleh facade [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.core:graphics.Types` | [types.cppm](../../engine/modules/core/graphics/types.cppm) | — (*interface-only*) | `ApiVersion`, `AdapterType`, `adapterTypeName()`, `AdapterPreference`, `QueueFlag`, `FeatureFlag`, `Format`, `PresentMode`, `ImageUsageFlag`, `infinite_timeout`, `ImageLayout`, `LoadOp`, `StoreOp`, `PipelineStageFlag`, `CompareOp`, `ClearDepthStencil`, `isDepthFormat()`, `isStencilFormat()`, `ShaderStageFlag`, `IndexType`, `Viewport`, `Rect2D`, `MemoryUsage`, `BufferUsageFlag`, `MemoryStats`, `SwapchainStatus`, `ClearColor`, `Extent2D`, `QueueFamilyInfo` |
| `aru.core:graphics.Loader` | [loader.cppm](../../engine/modules/core/graphics/loader.cppm) | [loader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/loader_vulkan.cpp) | `Loader`, `LoaderHandle`, `createLoader()` |
| `aru.core:graphics.Surface` | [surface.cppm](../../engine/modules/core/graphics/surface.cppm) | [surface_vulkan.cpp](../../engine/sources/core/graphics/vulkan/surface_vulkan.cpp) | `Surface`, `SurfaceHandle` (dibuat lewat `Instance::createSurface()`) |
| `aru.core:graphics.Adapter` | [adapter.cppm](../../engine/modules/core/graphics/adapter.cppm) | [adapter_vulkan.cpp](../../engine/sources/core/graphics/vulkan/adapter_vulkan.cpp) | `AdapterInfo`, `Adapter`, `AdapterHandle` (diakses via `std::reference_wrapper<const Adapter>` dari `Instance`) |
| `aru.core:graphics.Sync` | [sync.cppm](../../engine/modules/core/graphics/sync.cppm) | [sync_vulkan.cpp](../../engine/sources/core/graphics/vulkan/sync_vulkan.cpp) | `BinarySemaphore`, `BinarySemaphoreHandle`, `TimelineSemaphore`, `TimelineSemaphoreHandle`, `BinarySemaphoreOp`, `TimelineSemaphoreOp` |
| `aru.core:graphics.Swapchain` | [swapchain.cppm](../../engine/modules/core/graphics/swapchain.cppm) | [swapchain_vulkan.cpp](../../engine/sources/core/graphics/vulkan/swapchain_vulkan.cpp) | `SwapchainDesc`, `AcquiredImage`, `Swapchain`, `SwapchainHandle` |
| `aru.core:graphics.Buffer` | [buffer.cppm](../../engine/modules/core/graphics/buffer.cppm) | [buffer_vulkan.cpp](../../engine/sources/core/graphics/vulkan/buffer_vulkan.cpp), [vma_impl.cpp](../../engine/sources/core/graphics/vulkan/vma_impl.cpp) | `BufferTag`, `BufferHandle`, `BufferDesc`, `BufferInfo`, `BufferCopyRegion` |
| `aru.core:graphics.Image` | [image.cppm](../../engine/modules/core/graphics/image.cppm) | [image_vulkan.cpp](../../engine/sources/core/graphics/vulkan/image_vulkan.cpp) | `ImageTag`, `ImageHandle`, `SamplerTag`, `SamplerHandle`, `invalid_bindless_index`, `max_bindless_textures`, `FilterMode`, `AddressMode`, `ImageDesc`, `ImageInfo`, `SamplerDesc` |
| `aru.core:graphics.Shader` | [shader.cppm](../../engine/modules/core/graphics/shader.cppm) | [shader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/shader_vulkan.cpp) | `ShaderTag`, `ShaderHandle`, `ShaderDesc`, `ShaderStageDesc` |
| `aru.core:graphics.Pipeline` | [pipeline.cppm](../../engine/modules/core/graphics/pipeline.cppm) | [pipeline_vulkan.cpp](../../engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp) | `PipelineTag`, `PipelineHandle`, `PrimitiveTopology`, `PolygonMode`, `CullMode`, `FrontFace`, `BlendMode`, `PushConstantRange`, `GraphicsPipelineDesc` |
| `aru.core:graphics.Command` | [command.cppm](../../engine/modules/core/graphics/command.cppm) | [command_vulkan.cpp](../../engine/sources/core/graphics/vulkan/command_vulkan.cpp) | `CommandPoolFlag`, `CommandPoolDesc`, `CommandBufferUsageFlag`, `ColorAttachmentDesc`, `DepthAttachmentDesc`, `CommandBuffer`, `CommandBufferHandle`, `CommandPool`, `CommandPoolHandle` |
| `aru.core:graphics.Queue` | [queue.cppm](../../engine/modules/core/graphics/queue.cppm) | [queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp) | `QueueSubmitDesc`, `QueuePresentDesc`, `Queue`, `QueueHandle` |
| `aru.core:graphics.Device` | [device.cppm](../../engine/modules/core/graphics/device.cppm) | [device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp) | `DeviceDesc`, `Device`, `DeviceHandle` |
| `aru.core:graphics.Instance` | [instance.cppm](../../engine/modules/core/graphics/instance.cppm) | [instance_vulkan.cpp](../../engine/sources/core/graphics/vulkan/instance_vulkan.cpp) | `ValidationMode`, `InstanceDesc`, `Instance`, `InstanceHandle`, `createInstance()` |

Header internal privat (hanya di-`#include` di GMF file `vulkan/*.cpp`):
- [engine/headers/core/graphics/vulkan/vulkan_internal.hpp](../../engine/headers/core/graphics/vulkan/vulkan_internal.hpp) (`VK_NO_PROTOTYPES`, tabel dispatch dinamis)
- [engine/headers/core/graphics/vulkan/vma_internal.hpp](../../engine/headers/core/graphics/vulkan/vma_internal.hpp) (`VMA_STATIC_VULKAN_FUNCTIONS 0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS 0`, `VMA_VULKAN_VERSION 1004000`)

---

## 2. `aru.core:graphics.Types`

Sumber: [engine/modules/core/graphics/types.cppm](../../engine/modules/core/graphics/types.cppm) · Namespace: `aru::graphics`

```cpp
struct ApiVersion {
    uint32_t major{0u};
    uint32_t minor{0u};
    uint32_t patch{0u};

    [[nodiscard]] constexpr bool operator==(const ApiVersion&) const noexcept  = default;
    [[nodiscard]] constexpr auto operator<=>(const ApiVersion&) const noexcept = default;
    [[nodiscard]] constexpr bool isAtLeast(uint32_t required_major, uint32_t required_minor) const noexcept;
    [[nodiscard]] std::string    format() const;
};

enum class AdapterType : uint32_t { Unknown = 0, Discrete = 1, Integrated = 2, Virtual = 3, Cpu = 4 };
[[nodiscard]] constexpr std::string_view adapterTypeName(AdapterType type) noexcept;

enum class AdapterPreference : uint32_t { HighPerformance = 0, LowPower = 1, Any = 2 };

enum class QueueFlag : uint32_t { None = 0x0, Graphics = 0x1, Compute = 0x2, Transfer = 0x4, Present = 0x8, FlagMax = 0xFFFFFFFF };
using QueueFlagBits = uint32_t;

enum class FeatureFlag : uint32_t {
    None = 0x0, DynamicRendering = 0x1, Synchronization2 = 0x2, TimelineSemaphore = 0x4,
    BufferDeviceAddress = 0x8, DescriptorIndexing = 0x10, Swapchain = 0x20, Api14 = 0x40, FlagMax = 0xFFFFFFFF
};
using FeatureFlagBits = uint32_t;

enum class Format : uint32_t {
    Unknown = 0, R8G8B8A8Unorm = 1, R8G8B8A8Srgb = 2, B8G8R8A8Unorm = 3,
    B8G8R8A8Srgb = 4, D32Sfloat = 5, D24UnormS8Uint = 6, R16G16B16A16Sfloat = 7
};

enum class PresentMode : uint32_t { Immediate = 0, Mailbox = 1, Fifo = 2, FifoRelaxed = 3 };

enum class ImageUsageFlag : uint32_t {
    None = 0x0, TransferSrc = 0x1, TransferDst = 0x2, Sampled = 0x4,
    Storage = 0x8, ColorAttachment = 0x10, DepthStencilAttachment = 0x20, FlagMax = 0xFFFFFFFF
};
using ImageUsageFlagBits = uint32_t;

inline constexpr auto infinite_timeout = std::numeric_limits<uint64_t>::max();

enum class ImageLayout : uint32_t {
    Undefined = 0, General = 1, ColorAttachment = 2, DepthStencilAttachment = 3,
    ShaderReadOnly = 4, TransferSrc = 5, TransferDst = 6, PresentSrc = 7
};

enum class LoadOp : uint32_t { Load = 0, Clear = 1, DontCare = 2 };
enum class StoreOp : uint32_t { Store = 0, DontCare = 1 };

enum class PipelineStageFlag : uint32_t {
    None = 0x0, TopOfPipe = 0x1, ColorAttachmentOutput = 0x2, Transfer = 0x4,
    BottomOfPipe = 0x8, AllCommands = 0x10, Host = 0x20, VertexShader = 0x40,
    FragmentShader = 0x80, EarlyFragmentTests = 0x100, LateFragmentTests = 0x200, FlagMax = 0xFFFFFFFF
};
using PipelineStageFlagBits = uint32_t;

enum class CompareOp : uint32_t {
    Never = 0, Less = 1, Equal = 2, LessOrEqual = 3,
    Greater = 4, NotEqual = 5, GreaterOrEqual = 6, Always = 7
};

struct ClearDepthStencil {
    float    depth{1.0f};
    uint32_t stencil{0u};
};

[[nodiscard]] constexpr bool isDepthFormat(Format format) noexcept;
[[nodiscard]] constexpr bool isStencilFormat(Format format) noexcept;

enum class ShaderStageFlag : uint32_t { None = 0x0, Vertex = 0x1, Fragment = 0x2, Compute = 0x4, AllGraphics = 0x3, FlagMax = 0xFFFFFFFF };
using ShaderStageFlagBits = uint32_t;

enum class IndexType : uint32_t { Uint16 = 0, Uint32 = 1 };

struct Viewport {
    float x{0.0f}, y{0.0f}, width{0.0f}, height{0.0f}, min_depth{0.0f}, max_depth{1.0f};
    [[nodiscard]] constexpr bool operator==(const Viewport&) const noexcept = default;
};

struct Rect2D {
    int32_t  x{0}, y{0};
    uint32_t width{0u}, height{0u};
    [[nodiscard]] constexpr bool operator==(const Rect2D&) const noexcept = default;
};

enum class MemoryUsage : uint32_t { GpuOnly = 0, CpuToGpu = 1, GpuToCpu = 2 };

enum class BufferUsageFlag : uint32_t {
    None = 0x0, TransferSrc = 0x1, TransferDst = 0x2, Uniform = 0x4,
    Storage = 0x8, Index = 0x10, Vertex = 0x20, Indirect = 0x40,
    DeviceAddress = 0x80, FlagMax = 0xFFFFFFFF
};
using BufferUsageFlagBits = uint32_t;

struct MemoryStats {
    uint64_t allocation_count{0u};
    uint64_t allocated_bytes{0u};
    uint64_t block_count{0u};
    uint64_t block_bytes{0u};
};

enum class SwapchainStatus : uint32_t { Ok = 0, Suboptimal = 1, OutOfDate = 2 };

struct ClearColor { float r{0.0f}, g{0.0f}, b{0.0f}, a{1.0f}; };

struct Extent2D {
    uint32_t width{0u}, height{0u};
    [[nodiscard]] constexpr bool operator==(const Extent2D&) const noexcept = default;
};

struct QueueFamilyInfo {
    uint32_t                    family_index{aru::base::invalid_index};
    uint32_t                    queue_count{0u};
    aru::base::Flags<QueueFlag> flags{};
};
```

---

## 3. `aru.core:graphics.Loader`

Sumber: [loader.cppm](../../engine/modules/core/graphics/loader.cppm) · Implementasi: [loader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/loader_vulkan.cpp)

```cpp
class Loader;
using LoaderHandle = aru::base::Handle<Loader>;

[[nodiscard]] aru::base::Result<LoaderHandle> createLoader(std::string_view override_library_path = {});

class Loader {
    // PinnedObject; copy & move = delete("Pinned engine object; manage via Handle<T>")
    public:
    ~Loader() noexcept;

    [[nodiscard]] bool             isLoaded() const noexcept;
    [[nodiscard]] std::string_view libraryPath() const noexcept;
    [[nodiscard]] ApiVersion       runtimeApiVersion() const noexcept;
};
```

Memuat `vulkan-1.dll` (Windows) atau `libvulkan.so.1` (Linux) secara dinamis lewat `aru::windowing::loadDynLib()`. Saat `createInstance()` berhasil, `LoaderHandle` dipindahkan ke dalam `Instance`.

---

## 4. `aru.core:graphics.Surface`

Sumber: [surface.cppm](../../engine/modules/core/graphics/surface.cppm) · Implementasi: [surface_vulkan.cpp](../../engine/sources/core/graphics/vulkan/surface_vulkan.cpp)

```cpp
class Surface {
    // PinnedObject; memiliki Instance* owner_instance untuk detach aman saat ~Surface()
    public:
    ~Surface() noexcept;

    [[nodiscard]] uint32_t id() const noexcept;
    [[nodiscard]] bool     isValid() const noexcept;
};

using SurfaceHandle = aru::base::Handle<Surface>;
```

Dibuat lewat `Instance::createSurface(const aru::windowing::NativeSurfaceHandle& window_surface)` yang mengembalikan `Result<SurfaceHandle>`. Method `destroySurface()` **telah dihapus** — `Surface` dihancurkan deterministik saat `SurfaceHandle` di-reset atau keluar dari scope (dan aman terhadap *out-of-order parent teardown* via `teardownResources()` + `InstanceInternal::detachSurface()`).

---

## 5. `aru.core:graphics.Adapter`

Sumber: [adapter.cppm](../../engine/modules/core/graphics/adapter.cppm) · Implementasi: [adapter_vulkan.cpp](../../engine/sources/core/graphics/vulkan/adapter_vulkan.cpp)

```cpp
struct AdapterInfo {
    uint32_t                      adapter_index{0u};
    std::string                   name{};
    uint32_t                      vendor_id{0u};
    uint32_t                      device_id{0u};
    AdapterType                   type{AdapterType::Unknown};
    ApiVersion                    api_version{};
    uint64_t                      dedicated_video_memory_bytes{0u};
    aru::base::Flags<FeatureFlag> supported_features{};
    uint32_t                      graphics_queue_family{aru::base::invalid_index};
    uint32_t                      compute_queue_family{aru::base::invalid_index};
    uint32_t                      transfer_queue_family{aru::base::invalid_index};

    [[nodiscard]] bool meetsMinimumRequirements() const noexcept;
};

class Adapter {
    // PinnedObject; dimiliki penuh oleh Instance
    public:
    ~Adapter() noexcept;

    [[nodiscard]] const AdapterInfo&               info() const noexcept;
    [[nodiscard]] std::span<const QueueFamilyInfo> queueFamilies() const noexcept;
    [[nodiscard]] bool                             supportsFeature(FeatureFlag feature) const noexcept;
    [[nodiscard]] bool                             supportsPresent(const Surface& surface) const noexcept;
};

using AdapterHandle = aru::base::Handle<Adapter>;
```

`Instance::adapter(size_t index)` dan `Instance::selectBestAdapter(...)` mengembalikan `aru::base::Result<std::reference_wrapper<const Adapter>>`.

---

## 6. `aru.core:graphics.Sync`

Sumber: [sync.cppm](../../engine/modules/core/graphics/sync.cppm) · Implementasi: [sync_vulkan.cpp](../../engine/sources/core/graphics/vulkan/sync_vulkan.cpp)

```cpp
class BinarySemaphore;
using BinarySemaphoreHandle = aru::base::Handle<BinarySemaphore>;

class TimelineSemaphore;
using TimelineSemaphoreHandle = aru::base::Handle<TimelineSemaphore>;

class BinarySemaphore {
    // PinnedObject; memiliki Device* owner_device untuk detach aman
    public:
    ~BinarySemaphore() noexcept;

    [[nodiscard]] uint32_t id() const noexcept;
    [[nodiscard]] bool     isValid() const noexcept;
};

class TimelineSemaphore {
    // PinnedObject; memiliki Device* owner_device untuk detach aman
    public:
    ~TimelineSemaphore() noexcept;

    [[nodiscard]] uint32_t                    id() const noexcept;
    [[nodiscard]] bool                        isValid() const noexcept;
    [[nodiscard]] aru::base::Result<uint64_t> value() const;
    [[nodiscard]] aru::base::Result<bool>     wait(uint64_t target_value, uint64_t timeout_nanoseconds = infinite_timeout) const;
    [[nodiscard]] aru::base::Result<void>     signal(uint64_t next_value) const;
};

struct BinarySemaphoreOp {
    const BinarySemaphore*              semaphore{};
    aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
};

struct TimelineSemaphoreOp {
    const TimelineSemaphore*            semaphore{};
    uint64_t                            value{0u};
    aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
};
```

Dibuat lewat `Device::createBinarySemaphore()` / `Device::createTimelineSemaphore(initial_value)` yang mengembalikan `Result<BinarySemaphoreHandle>` / `Result<TimelineSemaphoreHandle>`.

---

## 7. `aru.core:graphics.Swapchain`

Sumber: [swapchain.cppm](../../engine/modules/core/graphics/swapchain.cppm) · Implementasi: [swapchain_vulkan.cpp](../../engine/sources/core/graphics/vulkan/swapchain_vulkan.cpp)

```cpp
struct SwapchainDesc {
    Extent2D                         desired_extent{1280u, 720u};
    Format                           preferred_format{Format::B8G8R8A8Srgb};
    PresentMode                      preferred_present_mode{PresentMode::Fifo};
    uint32_t                         preferred_image_count{3u};
    aru::base::Flags<ImageUsageFlag> image_usage{ImageUsageFlag::ColorAttachment};
    bool                             clipped{true};
};

struct AcquiredImage {
    uint32_t        image_index{aru::base::invalid_index};
    SwapchainStatus status{SwapchainStatus::Ok};
};

class Swapchain {
    // PinnedObject; memiliki vector<BinarySemaphoreHandle> present_semaphores
    public:
    ~Swapchain() noexcept;

    [[nodiscard]] uint32_t                                                         id() const noexcept;
    [[nodiscard]] bool                                                             isValid() const noexcept;
    [[nodiscard]] Extent2D                                                         extent() const noexcept;
    [[nodiscard]] Format                                                           format() const noexcept;
    [[nodiscard]] PresentMode                                                      presentMode() const noexcept;
    [[nodiscard]] uint32_t                                                         imageCount() const noexcept;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<const BinarySemaphore>> renderFinishedSemaphore(uint32_t image_index) const;
    [[nodiscard]] aru::base::Result<AcquiredImage>                                 acquireNextImage(const BinarySemaphore& signal_semaphore, uint64_t timeout_nanoseconds = infinite_timeout);
    [[nodiscard]] aru::base::Result<void>                                          recreate(const SwapchainDesc& desc);
};

using SwapchainHandle = aru::base::Handle<Swapchain>;
```

- Default `PresentMode::Fifo` dengan fallback aman.
- `renderFinishedSemaphore(image_index)` mengembalikan `std::reference_wrapper<const BinarySemaphore>` milik per-swapchain-image.
- `SwapchainStatus::OutOfDate`: tidak ada image yang di-acquire — recreate sebelum frame berikutnya. `Suboptimal`: selesaikan submit & present frame ini lalu recreate untuk frame berikutnya.

---

## 8. `aru.core:graphics.Buffer`, `:graphics.Image`, `:graphics.Shader`, `:graphics.Pipeline`

Keempat partisi ini adalah **Resource GPU Dinamis** berbasis `ResourcePool` + `GenerationalHandle`.

### `aru.core:graphics.Buffer` ([buffer.cppm](../../engine/modules/core/graphics/buffer.cppm))

```cpp
struct BufferTag {};
using BufferHandle = aru::base::GenerationalHandle<BufferTag>;

struct BufferDesc {
    uint64_t                          size{0u};
    aru::base::Flags<BufferUsageFlag> usage{};
    MemoryUsage                       memory_usage{MemoryUsage::GpuOnly};
    bool                              persistently_mapped{false};
};

struct BufferInfo {
    uint64_t                          size{0u};
    aru::base::Flags<BufferUsageFlag> usage{};
    MemoryUsage                       memory_usage{MemoryUsage::GpuOnly};
    uint64_t                          device_address{0u};
    bool                              host_visible{false};
};

struct BufferCopyRegion {
    uint64_t src_offset{0u};
    uint64_t dst_offset{0u};
    uint64_t size{0u};
};
```

### `aru.core:graphics.Image` ([image.cppm](../../engine/modules/core/graphics/image.cppm))

```cpp
struct ImageTag {};
using ImageHandle = aru::base::GenerationalHandle<ImageTag>;

struct SamplerTag {};
using SamplerHandle = aru::base::GenerationalHandle<SamplerTag>;

inline constexpr auto invalid_bindless_index = uint32_t{0u};
inline constexpr auto max_bindless_textures  = uint32_t{1024u};

enum class FilterMode : uint32_t { Nearest = 0, Linear = 1 };
enum class AddressMode : uint32_t { ClampToEdge = 0, Repeat = 1 };

struct ImageDesc {
    Extent2D                         extent{};
    Format                           format{Format::R8G8B8A8Unorm};
    aru::base::Flags<ImageUsageFlag> usage{};
};

struct ImageInfo {
    Extent2D                         extent{};
    Format                           format{Format::Unknown};
    aru::base::Flags<ImageUsageFlag> usage{};
    uint32_t                         bytes_per_pixel{4u};
};

struct SamplerDesc {
    FilterMode  min_filter{FilterMode::Linear};
    FilterMode  mag_filter{FilterMode::Linear};
    AddressMode address_u{AddressMode::ClampToEdge};
    AddressMode address_v{AddressMode::ClampToEdge};
};
```

- Mendukung format warna (`R8G8B8A8Unorm`, `R8G8B8A8Srgb`, `B8G8R8A8Unorm`, `B8G8R8A8Srgb`) maupun depth (`D32Sfloat`, `D24UnormS8Uint`).
- Slot bindless aktif: `1u .. 1023u` (`0u` adalah sentinel `invalid_bindless_index`).

### `aru.core:graphics.Shader` ([shader.cppm](../../engine/modules/core/graphics/shader.cppm))

```cpp
struct ShaderTag {};
using ShaderHandle = aru::base::GenerationalHandle<ShaderTag>;

struct ShaderDesc {
    std::span<const uint32_t> spirv_words{};
};

struct ShaderStageDesc {
    ShaderHandle     shader{};
    ShaderStageFlag  stage{ShaderStageFlag::Vertex};
    std::string_view entry_point{"main"};
};
```

### `aru.core:graphics.Pipeline` ([pipeline.cppm](../../engine/modules/core/graphics/pipeline.cppm))

```cpp
struct PipelineTag {};
using PipelineHandle = aru::base::GenerationalHandle<PipelineTag>;

enum class PrimitiveTopology : uint32_t { TriangleList = 0, TriangleStrip = 1, LineList = 2, PointList = 3 };
enum class PolygonMode : uint32_t { Fill = 0, Line = 1 };
enum class CullMode : uint32_t { None = 0, Front = 1, Back = 2 };
enum class FrontFace : uint32_t { CounterClockwise = 0, Clockwise = 1 };
enum class BlendMode : uint32_t { Opaque = 0, AlphaBlend = 1, Additive = 2 };

struct PushConstantRange {
    aru::base::Flags<ShaderStageFlag> stages{ShaderStageFlag::AllGraphics};
    uint32_t                          offset{0u};
    uint32_t                          size{0u};
};

struct GraphicsPipelineDesc {
    ShaderStageDesc                    vertex_stage{.shader = {}, .stage = ShaderStageFlag::Vertex, .entry_point = "vsMain"};
    ShaderStageDesc                    fragment_stage{.shader = {}, .stage = ShaderStageFlag::Fragment, .entry_point = "fsMain"};
    std::span<const Format>            color_attachment_formats{};
    Format                             depth_attachment_format{Format::Unknown};
    std::span<const PushConstantRange> push_constant_ranges{};
    PrimitiveTopology                  topology{PrimitiveTopology::TriangleList};
    PolygonMode                        polygon_mode{PolygonMode::Fill};
    CullMode                           cull_mode{CullMode::None};
    FrontFace                          front_face{FrontFace::CounterClockwise};
    BlendMode                          blend_mode{BlendMode::Opaque};
    bool                               use_bindless_textures{false};
    bool                               depth_test_enable{true};
    bool                               depth_write_enable{true};
    CompareOp                          depth_compare_op{CompareOp::LessOrEqual};
    bool                               depth_bias_enable{false};
    float                              depth_bias_constant_factor{0.0f};
    float                              depth_bias_slope_factor{0.0f};
};
```

- *Dynamic Rendering* dengan *vertex input* kosong (*BDA vertex pulling*) serta *dynamic viewport & scissor*.
- Mendukung **depth-only pipeline** (`color_attachment_formats` kosong selama `depth_attachment_format != Format::Unknown`; `fragment_stage.shader` opsional untuk pass *vertex-only* seperti shadow map).
- `depth_bias_enable = true` memvalidasi nilai `depth_bias_constant_factor` dan `depth_bias_slope_factor` bersifat *finite*.
- `PolygonMode::Line` memerlukan fitur device `fillModeNonSolid` (bila tidak tersedia → `ErrorCode::NotSupported`).

---

## 9. `aru.core:graphics.Command`

Sumber: [command.cppm](../../engine/modules/core/graphics/command.cppm) · Implementasi: [command_vulkan.cpp](../../engine/sources/core/graphics/vulkan/command_vulkan.cpp)

```cpp
enum class CommandPoolFlag : uint32_t { None = 0x0, Transient = 0x1, ResetCommandBuffer = 0x2, FlagMax = 0xFFFFFFFF };
using CommandPoolFlagBits = uint32_t;

struct CommandPoolDesc {
    uint32_t                          queue_family_index{aru::base::invalid_index};
    aru::base::Flags<CommandPoolFlag> flags{CommandPoolFlag::ResetCommandBuffer};
};

enum class CommandBufferUsageFlag : uint32_t { None = 0x0, OneTimeSubmit = 0x1, FlagMax = 0xFFFFFFFF };
using CommandBufferUsageFlagBits = uint32_t;

struct ColorAttachmentDesc {
    LoadOp     load_op{LoadOp::Clear};
    StoreOp    store_op{StoreOp::Store};
    ClearColor clear_color{0.0f, 0.0f, 0.0f, 1.0f};
};

struct DepthAttachmentDesc {
    LoadOp            load_op{LoadOp::Clear};
    StoreOp           store_op{StoreOp::DontCare};
    ClearDepthStencil clear_value{};
};

class CommandBuffer {
    // PinnedObject; memiliki CommandPool* owner_pool untuk detach aman
    public:
    ~CommandBuffer() noexcept;

    [[nodiscard]] bool                    isValid() const noexcept;
    [[nodiscard]] aru::base::Result<void> reset() const;
    [[nodiscard]] aru::base::Result<void> begin(aru::base::Flags<CommandBufferUsageFlag> usage = CommandBufferUsageFlag::OneTimeSubmit) const;
    [[nodiscard]] aru::base::Result<void> end() const;
    [[nodiscard]] aru::base::Result<void> transitionSwapchainImage(const Swapchain& swapchain, uint32_t image_index, ImageLayout old_layout, ImageLayout new_layout) const;
    [[nodiscard]] aru::base::Result<void> transitionImage(ImageHandle image, ImageLayout old_layout, ImageLayout new_layout) const;
    [[nodiscard]] aru::base::Result<void> copyBuffer(BufferHandle src_buffer, BufferHandle dst_buffer, const BufferCopyRegion& region) const;
    [[nodiscard]] aru::base::Result<void> bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> src_stage, aru::base::Flags<PipelineStageFlag> dst_stage) const;
    [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const Swapchain& swapchain, uint32_t image_index, const ColorAttachmentDesc& color_attachment) const;
    [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const Swapchain& swapchain, uint32_t image_index, const ColorAttachmentDesc& color_attachment, ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
    [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle color_target, const ColorAttachmentDesc& color_attachment) const;
    [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle color_target, const ColorAttachmentDesc& color_attachment, ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
    [[nodiscard]] aru::base::Result<void> beginDepthRendering(ImageHandle depth_target, const DepthAttachmentDesc& depth_attachment) const;
    void                                  endRendering() const noexcept;
    void                                  setViewport(const Viewport& viewport) const noexcept;
    void                                  setScissor(const Rect2D& scissor) const noexcept;
    [[nodiscard]] aru::base::Result<void> bindGraphicsPipeline(PipelineHandle pipeline) const;
    [[nodiscard]] aru::base::Result<void> pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const;
    [[nodiscard]] aru::base::Result<void> bindIndexBuffer(BufferHandle buffer, uint64_t offset = 0u, IndexType index_type = IndexType::Uint32) const;
    void                                  draw(uint32_t vertex_count, uint32_t instance_count = 1u, uint32_t first_vertex = 0u, uint32_t first_instance = 0u) const noexcept;
    void                                  drawIndexed(uint32_t index_count, uint32_t instance_count = 1u, uint32_t first_index = 0u, int32_t vertex_offset = 0, uint32_t first_instance = 0u) const noexcept;
};
using CommandBufferHandle = aru::base::Handle<CommandBuffer>;

class CommandPool {
    // PinnedObject; memiliki Device* owner_device untuk detach aman
    public:
    ~CommandPool() noexcept;

    [[nodiscard]] uint32_t                               id() const noexcept;
    [[nodiscard]] bool                                   isValid() const noexcept;
    [[nodiscard]] uint32_t                               queueFamilyIndex() const noexcept;
    [[nodiscard]] aru::base::Result<void>                reset() const;
    [[nodiscard]] aru::base::Result<CommandBufferHandle> allocateCommandBuffer();
    [[nodiscard]] size_t                                 commandBufferCount() const noexcept;
};
using CommandPoolHandle = aru::base::Handle<CommandPool>;
```

---

## 10. `aru.core:graphics.Queue`

Sumber: [queue.cppm](../../engine/modules/core/graphics/queue.cppm) · Implementasi: [queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp)

```cpp
struct QueueSubmitDesc {
    std::span<const CommandBuffer* const> command_buffers{};
    std::span<const BinarySemaphoreOp>    wait_binary_semaphores{};
    std::span<const TimelineSemaphoreOp>  wait_timeline_semaphores{};
    std::span<const BinarySemaphoreOp>    signal_binary_semaphores{};
    std::span<const TimelineSemaphoreOp>  signal_timeline_semaphores{};
};

struct QueuePresentDesc {
    const Swapchain*                        swapchain{};
    uint32_t                                image_index{aru::base::invalid_index};
    std::span<const BinarySemaphore* const> wait_semaphores{};
};

class Queue {
    // PinnedObject; dimiliki penuh oleh Device (akses via std::reference_wrapper<Queue>)
    public:
    ~Queue() noexcept;

    [[nodiscard]] uint32_t                         familyIndex() const noexcept;
    [[nodiscard]] uint32_t                         queueIndex() const noexcept;
    [[nodiscard]] aru::base::Flags<QueueFlag>      flags() const noexcept;
    [[nodiscard]] bool                             isValid() const noexcept;
    [[nodiscard]] aru::base::Result<void>          submit(const QueueSubmitDesc& desc) const;
    [[nodiscard]] aru::base::Result<SwapchainStatus> present(const QueuePresentDesc& desc) const;
    [[nodiscard]] aru::base::Result<void>          waitIdle() const;
};

using QueueHandle = aru::base::Handle<Queue>;
```

---

## 11. `aru.core:graphics.Device`

Sumber: [device.cppm](../../engine/modules/core/graphics/device.cppm) · Implementasi: [device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp)

```cpp
struct DeviceDesc {
    uint32_t adapter_index{0u};
    bool     enable_api_14_if_supported{true};
    bool     request_dedicated_transfer_queue{true};
    bool     request_dedicated_compute_queue{true};
};

class Device {
    // PinnedObject; memiliki Instance* owner_instance untuk detach aman
    public:
    ~Device() noexcept;

    [[nodiscard]] uint32_t                                         id() const noexcept;
    [[nodiscard]] const AdapterInfo&                               adapterInfo() const noexcept;
    [[nodiscard]] ApiVersion                                       activeApiVersion() const noexcept;
    [[nodiscard]] aru::base::Flags<FeatureFlag>                    enabledFeatures() const noexcept;

    [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>> graphicsQueue() const;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>> presentQueue() const;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>> computeQueue() const;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<Queue>> transferQueue() const;

    [[nodiscard]] aru::base::Result<SwapchainHandle>               createSwapchain(const Surface& surface, const SwapchainDesc& desc = {});
    [[nodiscard]] aru::base::Result<CommandPoolHandle>             createCommandPool(const CommandPoolDesc& desc = {});
    [[nodiscard]] aru::base::Result<BinarySemaphoreHandle>         createBinarySemaphore();
    [[nodiscard]] aru::base::Result<TimelineSemaphoreHandle>       createTimelineSemaphore(uint64_t initial_value = 0u);

    [[nodiscard]] aru::base::Result<BufferHandle>                  createBuffer(const BufferDesc& desc);
    [[nodiscard]] bool                                             isBufferAlive(BufferHandle buffer) const noexcept;
    [[nodiscard]] aru::base::Result<BufferInfo>                    bufferInfo(BufferHandle buffer) const;
    [[nodiscard]] aru::base::Result<void>                          writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const;
    [[nodiscard]] aru::base::Result<void>                          readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> out_data) const;
    [[nodiscard]] bool                                             destroyBuffer(BufferHandle buffer) noexcept;
    [[nodiscard]] aru::base::Result<void>                          deferDestroyBuffer(BufferHandle buffer, const TimelineSemaphore& timeline, uint64_t retire_value);
    size_t                                                         collectDeferredDestructions() noexcept;
    [[nodiscard]] aru::base::Result<void>                          uploadBufferData(BufferHandle dst_buffer, uint64_t dst_offset, std::span<const std::byte> data) const;

    [[nodiscard]] aru::base::Result<ImageHandle>                   createImage(const ImageDesc& desc);
    [[nodiscard]] bool                                             isImageAlive(ImageHandle image) const noexcept;
    [[nodiscard]] aru::base::Result<ImageInfo>                     imageInfo(ImageHandle image) const;
    [[nodiscard]] bool                                             destroyImage(ImageHandle image) noexcept;
    [[nodiscard]] aru::base::Result<void>                          deferDestroyImage(ImageHandle image, const TimelineSemaphore& timeline, uint64_t retire_value);
    [[nodiscard]] aru::base::Result<void>                          uploadImageData(ImageHandle dst_image, std::span<const std::byte> pixel_data, ImageLayout final_layout = ImageLayout::ShaderReadOnly) const;
    [[nodiscard]] size_t                                           imageCount() const noexcept;

    [[nodiscard]] aru::base::Result<SamplerHandle>                 createSampler(const SamplerDesc& desc = {});
    [[nodiscard]] bool                                             isSamplerAlive(SamplerHandle sampler) const noexcept;
    [[nodiscard]] bool                                             destroySampler(SamplerHandle sampler) noexcept;
    [[nodiscard]] size_t                                           samplerCount() const noexcept;
    [[nodiscard]] aru::base::Result<uint32_t>                      registerBindlessTexture(ImageHandle image, SamplerHandle sampler);
    [[nodiscard]] bool                                             unregisterBindlessTexture(uint32_t bindless_index) noexcept;
    [[nodiscard]] size_t                                           bindlessTextureCount() const noexcept;

    [[nodiscard]] aru::base::Result<ShaderHandle>                  createShader(const ShaderDesc& desc);
    [[nodiscard]] bool                                             isShaderAlive(ShaderHandle shader) const noexcept;
    [[nodiscard]] bool                                             destroyShader(ShaderHandle shader) noexcept;

    [[nodiscard]] aru::base::Result<PipelineHandle>                createGraphicsPipeline(const GraphicsPipelineDesc& desc);
    [[nodiscard]] bool                                             isPipelineAlive(PipelineHandle pipeline) const noexcept;
    [[nodiscard]] bool                                             destroyPipeline(PipelineHandle pipeline) noexcept;
    [[nodiscard]] aru::base::Result<void>                          deferDestroyPipeline(PipelineHandle pipeline, const TimelineSemaphore& timeline, uint64_t retire_value);

    [[nodiscard]] size_t                                           swapchainCount() const noexcept;
    [[nodiscard]] size_t                                           commandPoolCount() const noexcept;
    [[nodiscard]] size_t                                           bufferCount() const noexcept;
    [[nodiscard]] size_t                                           shaderCount() const noexcept;
    [[nodiscard]] size_t                                           pipelineCount() const noexcept;
    [[nodiscard]] size_t                                           pendingDestructionCount() const noexcept;
    [[nodiscard]] MemoryStats                                      memoryStats() const noexcept;
    [[nodiscard]] aru::base::Result<void>                          waitIdle() const;
};

using DeviceHandle = aru::base::Handle<Device>;
```

- Method `destroySwapchain()`, `destroyCommandPool()`, `destroyBinarySemaphore()`, dan `destroyTimelineSemaphore()` **telah dihapus** — seluruhnya dilepas deterministik lewat `Handle<T>`.
- `collectDeferredDestructions()` memensiunkan antrean gabungan **pipeline**, **image**, dan **buffer** berdasarkan nilai `TimelineSemaphore`.
- Destruksi `Instance`/`Device` secara *out-of-order* ditangani aman oleh `teardownResources()` + `InstanceInternal::detachDevice()` / `DeviceInternal::detach*()`.

---

## 12. `aru.core:graphics.Instance`

Sumber: [instance.cppm](../../engine/modules/core/graphics/instance.cppm) · Implementasi: [instance_vulkan.cpp](../../engine/sources/core/graphics/vulkan/instance_vulkan.cpp)

```cpp
enum class ValidationMode : uint32_t { Auto = 0, Enabled = 1, Disabled = 2 };

struct InstanceDesc {
    std::string    application_name{"Arunimesta"};
    ApiVersion     application_version{0u, 1u, 0u};
    ValidationMode validation{ValidationMode::Auto};
    bool           require_validation{false};
    bool           enable_surface_extensions{true};
    std::string    override_library_path{};
};

class Instance;
using InstanceHandle = aru::base::Handle<Instance>;

[[nodiscard]] aru::base::Result<InstanceHandle> createInstance(const InstanceDesc& desc = {});

class Instance {
    // PinnedObject; memiliki LoaderHandle, vector<AdapterHandle>, serta back-pointer Surface*/Device*
    public:
    ~Instance() noexcept;

    [[nodiscard]] ApiVersion                                               apiVersion() const noexcept;
    [[nodiscard]] bool                                                     isValidationActive() const noexcept;
    [[nodiscard]] uint64_t                                                 validationErrorCount() const noexcept;
    [[nodiscard]] uint64_t                                                 validationWarningCount() const noexcept;
    [[nodiscard]] size_t                                                   adapterCount() const noexcept;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<const Adapter>> adapter(size_t index) const;
    [[nodiscard]] aru::base::Result<std::reference_wrapper<const Adapter>> selectBestAdapter(AdapterPreference pref = AdapterPreference::HighPerformance, const Surface* optional_surface = nullptr) const;
    [[nodiscard]] aru::base::Result<SurfaceHandle>                         createSurface(const aru::windowing::NativeSurfaceHandle& window_surface);
    [[nodiscard]] aru::base::Result<DeviceHandle>                          createDevice(const DeviceDesc& desc, const Surface* present_surface = nullptr);
    [[nodiscard]] size_t                                                   surfaceCount() const noexcept;
    [[nodiscard]] size_t                                                   deviceCount() const noexcept;
};
```

---

## 13. Kontrak Arsitektural & Status Verifikasi

- **Vulkan 1.3 Baseline + Opt-in 1.4:** Fitur wajib (`DynamicRendering`, `Synchronization2`, `TimelineSemaphore`, `BufferDeviceAddress`, `DescriptorIndexing`, `Swapchain`), fitur kondisional (`shaderDemoteToHelperInvocation`, `shaderDrawParameters`, `fillModeNonSolid`), dan dynamic loading `vulkan-1.dll` / `libvulkan.so.1` tanpa `vulkan-1.lib`.
- **`ValidationMode::Auto`:** Aktif pada `ARU_DEBUG=1` (Debug), nonaktif pada `ARU_DEBUG=0` (Release).
- **Urutan Destruksi Deterministik (Disarankan & Defensif):** Lepas `SwapchainHandle`/`CommandPoolHandle`/`CommandBufferHandle`/semaphore → `DeviceHandle` → `SurfaceHandle` → `InstanceHandle` → `WindowHandle` → `ContextHandle`. Bila parent hancur lebih dulu, `teardownResources()` melepas resource native lebih awal agar destruksi child berikutnya tetap aman (*zero crash / zero use-after-free*).
- **Unit test ([tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp), `aru_core_graphics_tests`) — 16 test:**
  1. `graphics.ApiVersion comparison and formatting`
  2. `graphics.Loader default load and missing library failure`
  3. `graphics.Instance validation modes and adapter enumeration`
  4. `graphics.Instance end-to-end Surface, Adapter, Device, and Queue lifecycle`
  5. `graphics.Instance repeated full lifecycle cycles`
  6. `graphics.Sync`
  7. `graphics.Command`
  8. `graphics.Swapchain and Clear Screen loop`
  9. `graphics.Memory and Buffer lifecycle`
  10. `graphics.Buffer GPU staging upload and readback round-trip`
  11. `graphics.Buffer deferred destruction via TimelineSemaphore`
  12. `graphics.Shader and Pipeline lifecycle`
  13. `graphics.First Triangle draw and indexed draw`
  14. `graphics.Image, Sampler, and Bindless Offscreen Rendering`
  15. `graphics.Depth attachment, image transitions, and pipeline state`
  16. `graphics.Defensive out-of-order parent teardown`

---

## 14. Contoh Ringkas Penggunaan C++26

```cpp
#include <array>
#include <cstdint>
#include <span>

import aru;

void recordClearAndPresent(
    aru::graphics::Queue&         graphics_queue,
    aru::graphics::Queue&         present_queue,
    aru::graphics::Swapchain&     swapchain,
    aru::graphics::CommandPool&   command_pool,
    aru::graphics::CommandBuffer& cmd,
    aru::graphics::BinarySemaphore& acquire_sem,
    aru::graphics::TimelineSemaphore& frame_timeline,
    uint64_t                      next_value
) {
    namespace gfx = aru::graphics;

    auto acquired = swapchain.acquireNextImage(acquire_sem);
    if (!acquired.has_value() || acquired.value().status == gfx::SwapchainStatus::OutOfDate) {
        return;
    }

    const auto image_index = acquired.value().image_index;
    auto       render_done = swapchain.renderFinishedSemaphore(image_index);
    if (!render_done.has_value()) {
        return;
    }

    static_cast<void>(command_pool.reset());
    static_cast<void>(cmd.begin());
    static_cast<void>(cmd.transitionSwapchainImage(swapchain, image_index, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment));
    static_cast<void>(cmd.beginSwapchainRendering(swapchain, image_index, gfx::ColorAttachmentDesc{.clear_color = {0.1f, 0.2f, 0.35f, 1.0f}}));
    cmd.endRendering();
    static_cast<void>(cmd.transitionSwapchainImage(swapchain, image_index, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc));
    static_cast<void>(cmd.end());

    const auto cmd_list = std::array<const gfx::CommandBuffer*, 1>{&cmd};
    const auto wait_bin = std::array<gfx::BinarySemaphoreOp, 1>{{&acquire_sem, gfx::PipelineStageFlag::ColorAttachmentOutput}};
    const auto sig_bin  = std::array<gfx::BinarySemaphoreOp, 1>{{&render_done.value().get(), gfx::PipelineStageFlag::AllCommands}};
    const auto sig_time = std::array<gfx::TimelineSemaphoreOp, 1>{{&frame_timeline, next_value, gfx::PipelineStageFlag::AllCommands}};

    static_cast<void>(graphics_queue.submit(gfx::QueueSubmitDesc{
        .command_buffers          = cmd_list,
        .wait_binary_semaphores   = wait_bin,
        .signal_binary_semaphores = sig_bin,
        .signal_timeline_semaphores = sig_time
    }));

    const auto present_wait = std::array<const gfx::BinarySemaphore*, 1>{&render_done.value().get()};
    static_cast<void>(present_queue.present(gfx::QueuePresentDesc{
        .swapchain       = &swapchain,
        .image_index     = image_index,
        .wait_semaphores = present_wait
    }));
}
```

Contoh lengkap interaktif, `--smoke`, dan `--scene` tersedia di [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp).

---

## 14A. `aru.core:graphics.Query` & `PipelineCache` (`Phase 11A`)

Sumber: [query.cppm](../../engine/modules/core/graphics/query.cppm) · Implementasi: [query_vulkan.cpp](../../engine/sources/core/graphics/vulkan/query_vulkan.cpp) · Namespace: `aru::graphics`

- **`PipelineCache` pada `Device`:** dibuat otomatis di `createDevice()` dan diteruskan ke setiap `vkCreateGraphicsPipelines()`. API: `hasPipelineCache()`, `loadPipelineCacheData()`, `savePipelineCacheData()`, `loadPipelineCacheFile()` (*cold-start no-op* bila file belum ada), dan `savePipelineCacheFile()`.
- **Timestamp Query Pool:** `QueryPoolTag`, `QueryPoolHandle`, `TimestampQueryPoolDesc`, `TimestampQueryPoolInfo`, `Device::isTimestampQuerySupported()`, `timestampPeriodNs()`, `createTimestampQueryPool()`, `isQueryPoolAlive()`, `queryPoolInfo()`, `readTimestampQueryResults()`, `destroyQueryPool()`, `queryPoolCount()`.
- **`CommandBuffer`:** `resetQueryPool(pool, first_query, query_count)` dan `writeTimestamp(pool, query_index, stage)`.

---

## 15. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul C++26, hybrid ownership, Zero Exceptions / Zero Virtualism
- [Referensi API Base](base.md) — `Handle<T>`, `PinnedObject<T>`, `ResourcePool`, `Result<T>`
- [Referensi API Windowing](windowing.md) — `NativeSurfaceHandle` & lifecycle `Window`/`Context`
- [Referensi API Renderer](renderer.md) — `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`)
- [Panduan Build](../building.md) — `Vulkan::Headers`, `slangc`, VMA `v3.5.0`, & `aru_core_graphics_tests`
- [Arsitektur Besar](../architecture.md) — Desain layer & pemetaan Vulkan 1.3/1.4
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, & isolasi `.cppm`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
