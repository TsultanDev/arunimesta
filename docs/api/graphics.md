# Referensi API Graphics — `aru.core:graphics.*` (Phase 3A–6B)

Dokumen ini adalah referensi API resmi untuk seluruh partisi Layer 3 (*Vulkan 1.3/1.4 Bootstrap, Presentation, Memory/Buffer, Image/Sampler/Bindless, Shader, Dynamic Rendering Pipeline & Depth Buffer*) tahap **Phase 3A–6B** pada primary module **`aru.core`** (partisi `:graphics.*`). Seluruh deklarasi, tipe, konstanta, enum, struct, nilai default, dan signature di bawah mengacu langsung pada implementasi aktual Phase 3A–6B.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:graphics.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::graphics`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `uint64_t`, `int32_t`, `int64_t`, `float`, `size_t`) tanpa alias pendek Rust-style.
> - **Zero Exceptions & Zero Virtualism:** Tidak ada `throw`/`try`/`catch`, `virtual`, vtable, RTTI (`dynamic_cast`), maupun `std::function`. Kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).
> - **Isolasi Backend Penuh:** Seluruh file `.cppm` bebas dari header, tipe, maupun penamaan simbol OS/Vulkan/alokator (`<vulkan/vulkan.h>`, `<windows.h>`, header alokator, prefiks tipe/fungsi backend, maupun handle OS). Handle native disimpan secara opaque sebagai `void*` (atau `uint64_t` untuk handle *non-dispatchable* agar aman pada arsitektur 32/64-bit).

> **Cakupan Phase 3A–6B:** Dokumen ini mencakup **keempat belas partisi** Layer 3: tujuh partisi bootstrap Phase 3A (`Types`, `Loader`, `Surface`, `Adapter`, `Queue`, `Device`, `Instance`), tiga partisi presentasi & command recording Phase 3B (`Sync`, `Swapchain`, `Command`), partisi memori/buffer GPU Phase 4A (`Buffer` berbasis VulkanMemoryAllocator `v3.5.0`, staging upload, dan *deferred destruction* berbasis timeline semaphore), dua partisi shader & pipeline Phase 4B (`Shader` dari SPIR-V hasil `slangc` dan `Pipeline` *Dynamic Rendering* dengan *push constants*, *BDA vertex pulling*, `draw()`, dan `drawIndexed()`), partisi Phase 5C (`Image`: image 2D, sampler, offscreen rendering, dan tabel tekstur bindless global), serta perluasan **Phase 6B** (dukungan *depth buffer* `D32Sfloat`/`D24UnormS8Uint`, `CompareOp`, `ClearDepthStencil`, `DepthAttachmentDesc`, overload rendering dengan target depth, transisi depth Sync2, dan state depth pipeline yang dapat dikonfigurasi). Renderer 2D/3D modular berada di `aru.renderer` (lihat [Referensi API Renderer](renderer.md)).

---

## 1. Ringkasan Modul & Pemetaan File

### Partisi `aru.core:graphics.*`

Seluruh empat belas partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), yang pada gilirannya diekspor ulang oleh facade publik [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:graphics.Types` | `aru::graphics` | [types.cppm](../../engine/modules/core/graphics/types.cppm) | — (*interface-only*) | `ApiVersion`, `AdapterType`, `adapterTypeName()`, `AdapterPreference`, `QueueFlag`, `FeatureFlag`, `Format`, `PresentMode`, `ImageUsageFlag`, `infiniteTimeout`, `ImageLayout`, `LoadOp`, `StoreOp`, `PipelineStageFlag` (`Host`, `VertexShader`, `FragmentShader`, `EarlyFragmentTests`, `LateFragmentTests`), `CompareOp`, `ClearDepthStencil`, `isDepthFormat()`, `isStencilFormat()`, `ShaderStageFlag`, `IndexType`, `Viewport`, `Rect2D`, `MemoryUsage`, `BufferUsageFlag`, `MemoryStats`, `SwapchainStatus`, `ClearColor`, `Extent2D`, `QueueFamilyInfo` |
| `aru.core:graphics.Loader` | `aru::graphics` | [loader.cppm](../../engine/modules/core/graphics/loader.cppm) | [loader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/loader_vulkan.cpp) | `Loader`, `LoaderOwner`, `createLoader()`, `handle::Loader` |
| `aru.core:graphics.Surface` | `aru::graphics` | [surface.cppm](../../engine/modules/core/graphics/surface.cppm) | [surface_vulkan.cpp](../../engine/sources/core/graphics/vulkan/surface_vulkan.cpp) | `Surface`, `SurfaceOwner`, `handle::Surface`, serta `createSurface()`, `destroySurface()`, `surfaceCount()` pada `handle::Instance` |
| `aru.core:graphics.Adapter` | `aru::graphics` | [adapter.cppm](../../engine/modules/core/graphics/adapter.cppm) | [adapter_vulkan.cpp](../../engine/sources/core/graphics/vulkan/adapter_vulkan.cpp) | `AdapterInfo`, `Adapter`, `AdapterOwner`, `handle::Adapter`, serta `adapterCount()`, `adapter()`, `selectBestAdapter()` pada `handle::Instance` |
| `aru.core:graphics.Sync` | `aru::graphics` | [sync.cppm](../../engine/modules/core/graphics/sync.cppm) | [sync_vulkan.cpp](../../engine/sources/core/graphics/vulkan/sync_vulkan.cpp) | `BinarySemaphore`, `TimelineSemaphore`, `handle::BinarySemaphore`, `handle::TimelineSemaphore`, `BinarySemaphoreOp`, `TimelineSemaphoreOp` |
| `aru.core:graphics.Swapchain` | `aru::graphics` | [swapchain.cppm](../../engine/modules/core/graphics/swapchain.cppm) | [swapchain_vulkan.cpp](../../engine/sources/core/graphics/vulkan/swapchain_vulkan.cpp) | `SwapchainDesc`, `AcquiredImage`, `Swapchain`, `SwapchainOwner`, `handle::Swapchain`, serta `createSwapchain()`, `destroySwapchain()`, `swapchainCount()` pada `handle::Device` |
| `aru.core:graphics.Buffer` | `aru::graphics` | [buffer.cppm](../../engine/modules/core/graphics/buffer.cppm) | [buffer_vulkan.cpp](../../engine/sources/core/graphics/vulkan/buffer_vulkan.cpp), [vma_impl.cpp](../../engine/sources/core/graphics/vulkan/vma_impl.cpp) | `BufferTag`, `BufferHandle`, `BufferDesc`, `BufferInfo`, `BufferCopyRegion`, serta internal non-ekspor `BufferRecord`, `PendingBufferDestroy`; operasi buffer, staging upload, *deferred destruction*, dan `memoryStats()` berada pada `handle::Device` |
| `aru.core:graphics.Image` | `aru::graphics` | [image.cppm](../../engine/modules/core/graphics/image.cppm) | [image_vulkan.cpp](../../engine/sources/core/graphics/vulkan/image_vulkan.cpp) | `ImageTag`, `ImageHandle`, `SamplerTag`, `SamplerHandle`, `invalidBindlessIndex`, `maxBindlessTextures`, `FilterMode`, `AddressMode`, `ImageDesc`, `ImageInfo`, `SamplerDesc`, serta internal non-ekspor `ImageRecord`, `PendingImageDestroy`, `SamplerRecord` |
| `aru.core:graphics.Shader` | `aru::graphics` | [shader.cppm](../../engine/modules/core/graphics/shader.cppm) | [shader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/shader_vulkan.cpp) | `ShaderTag`, `ShaderHandle`, `ShaderDesc`, `ShaderStageDesc`, serta internal non-ekspor `ShaderRecord`; operasi shader (`createShader()`, `isShaderAlive()`, `destroyShader()`, `shaderCount()`) berada pada `handle::Device` |
| `aru.core:graphics.Pipeline` | `aru::graphics` | [pipeline.cppm](../../engine/modules/core/graphics/pipeline.cppm) | [pipeline_vulkan.cpp](../../engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp) | `PipelineTag`, `PipelineHandle`, `PrimitiveTopology`, `PolygonMode`, `CullMode`, `FrontFace`, `BlendMode`, `PushConstantRange`, `GraphicsPipelineDesc` (`useBindlessTextures`, `depthTestEnable`, `depthWriteEnable`, `depthCompareOp`), serta internal non-ekspor `PipelineRecord`, `PendingPipelineDestroy`; operasi pipeline & *deferred destruction* berada pada `handle::Device` |
| `aru.core:graphics.Command` | `aru::graphics` | [command.cppm](../../engine/modules/core/graphics/command.cppm) | [command_vulkan.cpp](../../engine/sources/core/graphics/vulkan/command_vulkan.cpp) | `CommandPoolFlag`, `CommandPoolDesc`, `CommandBufferUsageFlag`, `ColorAttachmentDesc`, `DepthAttachmentDesc`, `CommandBuffer` (`transitionImage()` warna & depth, `beginRendering()` & `beginSwapchainRendering()` termasuk overload depth, `copyBuffer()`, `bufferBarrier()`, `setViewport()`, `setScissor()`, `bindGraphicsPipeline()`, `pushConstants()`, `bindIndexBuffer()`, `draw()`, `drawIndexed()`), `CommandPool`, `handle::*`, serta `createCommandPool()`, `destroyCommandPool()`, `commandPoolCount()` pada `handle::Device` |
| `aru.core:graphics.Queue` | `aru::graphics` | [queue.cppm](../../engine/modules/core/graphics/queue.cppm) | [queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp) | `Queue`, `QueueOwner`, `QueueSubmitDesc`, `QueuePresentDesc`, `handle::Queue` (`submit()`, `present()`, `waitIdle()`) |
| `aru.core:graphics.Device` | `aru::graphics` | [device.cppm](../../engine/modules/core/graphics/device.cppm) | [device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp) | `DeviceDesc`, `Device`, `DeviceOwner`, `handle::Device` (queue, swapchain, command pool, binary & timeline semaphore, buffer/image/sampler/shader/pipeline pool, bindless texture table, staging upload, *deferred destruction* terpadu buffer/image/pipeline, `memoryStats()`) |
| `aru.core:graphics.Instance` | `aru::graphics` | [instance.cppm](../../engine/modules/core/graphics/instance.cppm) | [instance_vulkan.cpp](../../engine/sources/core/graphics/vulkan/instance_vulkan.cpp) | `ValidationMode`, `InstanceDesc`, `Instance`, `InstanceOwner`, `createInstance()`, `handle::Instance` |

Header internal privat khusus backend Vulkan & alokator (hanya di-`#include` pada Global Module Fragment di `vulkan/*.cpp` atau unit implementasi privat `vma_impl.cpp`, **tidak** diekspor ke modul mana pun):
- [engine/headers/core/graphics/vulkan/vulkan_internal.hpp](../../engine/headers/core/graphics/vulkan/vulkan_internal.hpp) — mendefinisikan `VK_NO_PROTOTYPES` (serta `WIN32_LEAN_AND_MEAN`, `NOMINMAX`, `<windows.h>`, dan `VK_USE_PLATFORM_WIN32_KHR` di Windows), meng-`#include <vulkan/vulkan.h>`, mendeklarasikan tabel dispatch internal (`GlobalDispatch`, `InstanceDispatch`, `DeviceDispatch` termasuk fungsi alokasi memori, bind, requirements, buffer/image, `cmdCopyBuffer`, `getBufferDeviceAddress`, `createShaderModule`/`destroyShaderModule`, `createPipelineLayout`/`destroyPipelineLayout`, `createGraphicsPipelines`/`destroyPipeline`, `cmdSetViewport`, `cmdSetScissor`, `cmdBindPipeline`, `cmdPushConstants`, `cmdBindIndexBuffer`, `cmdDraw`, dan `cmdDrawIndexed`), state native opaque (`LoaderNativeState`, `InstanceNativeState`, `DeviceNativeState` dengan `allocatorHandle`, `ownerDevicePtr`, `maxPushConstantsSize`, dan `fillModeNonSolid`, `SwapchainNativeState`), helper pemuat simbol (`loadGlobalProc`, `loadInstanceProc`, `loadDeviceProc`), konversi handle 64-bit (`handleToUint64`, `uint64ToHandle`, `uint64ToSurface`), konversi enum `uint32_t`-based (diverifikasi `static_assert` pada file `.cpp` terkait), decoding versi API, dan pemetaan nama status error backend.
- [engine/headers/core/graphics/vulkan/vma_internal.hpp](../../engine/headers/core/graphics/vulkan/vma_internal.hpp) — meng-`#include "vulkan_internal.hpp"`, mengonfigurasi `VMA_STATIC_VULKAN_FUNCTIONS 0`, `VMA_DYNAMIC_VULKAN_FUNCTIONS 0`, dan `VMA_VULKAN_VERSION 1004000`, lalu meng-`#include <vk_mem_alloc.h>`.
- [engine/sources/core/graphics/vulkan/vma_impl.cpp](../../engine/sources/core/graphics/vulkan/vma_impl.cpp) — mendefinisikan `VMA_IMPLEMENTATION` dan meng-`#include "vma_internal.hpp"` sebagai unit kompilasi terpisah dengan warning suppression lokal (`-w` / `/w`).

### Grafik Impor Internal

Seluruh grafik impor antar-interface `.cppm` bersifat asiklik (DAG murni): `Types → Buffer/Image/Shader/Pipeline → Command → Queue → Device → Instance` (berdampingan dengan `Types → Sync → Swapchain → Command`).

```mermaid
flowchart LR
    BaseTypes[":base.Types"]
    BaseOwner[":base.Owner"]
    BaseError[":base.Error"]
    BaseFlags[":base.Flags"]
    BasePool[":base.Pool"]
    WinDynLib[":windowing.DynLib"]
    WinWindow[":windowing.Window"]

    GfxTypes[":graphics.Types"]
    GfxLoader[":graphics.Loader"]
    GfxSurface[":graphics.Surface"]
    GfxAdapter[":graphics.Adapter"]
    GfxSync[":graphics.Sync"]
    GfxSwapchain[":graphics.Swapchain"]
    GfxBuffer[":graphics.Buffer"]
    GfxImage[":graphics.Image"]
    GfxShader[":graphics.Shader"]
    GfxPipeline[":graphics.Pipeline"]
    GfxCommand[":graphics.Command"]
    GfxQueue[":graphics.Queue"]
    GfxDevice[":graphics.Device"]
    GfxInstance[":graphics.Instance"]

    GfxTypes --> BaseTypes
    GfxTypes --> BaseFlags

    GfxLoader --> BaseOwner
    GfxLoader --> BaseError
    GfxLoader --> WinDynLib
    GfxLoader --> GfxTypes

    GfxSurface --> BaseOwner
    GfxSurface --> WinWindow

    GfxAdapter --> GfxTypes
    GfxAdapter --> GfxSurface

    GfxSync --> GfxTypes

    GfxSwapchain --> GfxTypes
    GfxSwapchain --> GfxSurface
    GfxSwapchain --> GfxSync

    GfxBuffer --> BaseTypes
    GfxBuffer --> BaseError
    GfxBuffer --> BaseFlags
    GfxBuffer --> BasePool
    GfxBuffer --> GfxTypes

    GfxImage --> BaseTypes
    GfxImage --> BaseFlags
    GfxImage --> BasePool
    GfxImage --> GfxTypes

    GfxShader --> BaseTypes
    GfxShader --> BasePool
    GfxShader --> GfxTypes

    GfxPipeline --> BaseTypes
    GfxPipeline --> BaseFlags
    GfxPipeline --> BasePool
    GfxPipeline --> GfxTypes
    GfxPipeline --> GfxShader

    GfxCommand --> GfxTypes
    GfxCommand --> GfxSwapchain
    GfxCommand --> GfxBuffer
    GfxCommand --> GfxImage
    GfxCommand --> GfxPipeline

    GfxQueue --> GfxTypes
    GfxQueue --> GfxSync
    GfxQueue --> GfxSwapchain
    GfxQueue --> GfxCommand

    GfxDevice --> BasePool
    GfxDevice --> GfxAdapter
    GfxDevice --> GfxSurface
    GfxDevice --> GfxSync
    GfxDevice --> GfxSwapchain
    GfxDevice --> GfxBuffer
    GfxDevice --> GfxImage
    GfxDevice --> GfxShader
    GfxDevice --> GfxPipeline
    GfxDevice --> GfxCommand
    GfxDevice --> GfxQueue

    GfxInstance --> WinWindow
    GfxInstance --> GfxLoader
    GfxInstance --> GfxSurface
    GfxInstance --> GfxAdapter
    GfxInstance --> GfxDevice
```

Unit implementasi `.cpp` memakai `module aru.core;` (kecuali `vma_impl.cpp` yang murni kompilasi C++ header pihak ketiga) dan meng-import partisi yang dibutuhkan:
- `loader_vulkan.cpp` → `:base.Owner`, `:base.Error`, `:windowing.DynLib`, `:graphics.Types`, `:graphics.Loader`
- `surface_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:windowing.Window`, `:graphics.Surface`, `:graphics.Instance`
- `adapter_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Instance`
- `sync_vulkan.cpp` → `:base.Owner`, `:base.Error`, `:graphics.Types`, `:graphics.Sync`
- `swapchain_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Sync`, `:graphics.Swapchain`, `:graphics.Device`
- `buffer_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:base.Pool`, `:graphics.Types`, `:graphics.Sync`, `:graphics.Buffer`, `:graphics.Queue`, `:graphics.Device`
- `image_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:base.Pool`, `:graphics.Types`, `:graphics.Sync`, `:graphics.Image`, `:graphics.Queue`, `:graphics.Device`
- `shader_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Pool`, `:graphics.Types`, `:graphics.Shader`, `:graphics.Device`
- `pipeline_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:base.Pool`, `:graphics.Types`, `:graphics.Sync`, `:graphics.Shader`, `:graphics.Pipeline`, `:graphics.Device`
- `command_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Swapchain`, `:graphics.Buffer`, `:graphics.Image`, `:graphics.Pipeline`, `:graphics.Command`, `:graphics.Device`
- `queue_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Sync`, `:graphics.Swapchain`, `:graphics.Command`, `:graphics.Queue`
- `device_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Sync`, `:graphics.Swapchain`, `:graphics.Buffer`, `:graphics.Image`, `:graphics.Shader`, `:graphics.Pipeline`, `:graphics.Command`, `:graphics.Queue`, `:graphics.Device`, `:graphics.Instance`
- `instance_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:base.Log`, `:graphics.Types`, `:graphics.Loader`, `:graphics.Adapter`, `:graphics.Instance`

### Cara Mengimpor

Aplikasi dan unit uji eksternal cukup menautkan target CMake `aru` dan mengimpor facade:

```cpp
import aru;
```

Konsumen internal yang hanya membutuhkan `aru.core` dapat menautkan `aru_core` dan memakai:

```cpp
import aru.core;
```

---

## 2. `aru.core:graphics.Types`

Sumber: [engine/modules/core/graphics/types.cppm](../../engine/modules/core/graphics/types.cppm) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Flags`

### Struct `ApiVersion`

```cpp
struct ApiVersion {
    uint32_t major{0u};
    uint32_t minor{0u};
    uint32_t patch{0u};

    [[nodiscard]] constexpr bool operator==(const ApiVersion&) const noexcept  = default;
    [[nodiscard]] constexpr auto operator<=>(const ApiVersion&) const noexcept = default;

    [[nodiscard]] constexpr bool isAtLeast(uint32_t requiredMajor, uint32_t requiredMinor) const noexcept {
        return (major > requiredMajor) || (major == requiredMajor && minor >= requiredMinor);
    }

    [[nodiscard]] std::string format() const {
        return std::format("{}.{}.{}", major, minor, patch);
    }
};
```

`isAtLeast()` hanya membandingkan `major` dan `minor` (mengabaikan `patch`). `format()` menghasilkan string `"<major>.<minor>.<patch>"` (contoh: `"1.3.290"` atau `"1.4.0"`).

### Enum `AdapterType` & `adapterTypeName()`

```cpp
enum class AdapterType : uint32_t {
    Unknown    = 0,
    Discrete   = 1,
    Integrated = 2,
    Virtual    = 3,
    Cpu        = 4
};

[[nodiscard]] constexpr std::string_view adapterTypeName(AdapterType type) noexcept;
```

Mengembalikan `"Discrete"`, `"Integrated"`, `"Virtual"`, `"Cpu"`, atau `"Unknown"` (termasuk fallback `default`).

### Enum `AdapterPreference`

```cpp
enum class AdapterPreference : uint32_t {
    HighPerformance = 0,
    LowPower        = 1,
    Any             = 2
};
```

### Enum `QueueFlag` & Alias `QueueFlagBits`

```cpp
enum class QueueFlag : uint32_t {
    None     = 0x00000000,
    Graphics = 0x00000001,
    Compute  = 0x00000002,
    Transfer = 0x00000004,
    Present  = 0x00000008,
    FlagMax  = 0xFFFFFFFF
};

using QueueFlagBits = uint32_t;
```

### Enum `FeatureFlag` & Alias `FeatureFlagBits`

```cpp
enum class FeatureFlag : uint32_t {
    None                = 0x00000000,
    DynamicRendering    = 0x00000001,
    Synchronization2    = 0x00000002,
    TimelineSemaphore   = 0x00000004,
    BufferDeviceAddress = 0x00000008,
    DescriptorIndexing  = 0x00000010,
    Swapchain           = 0x00000020,
    Api14               = 0x00000040,
    FlagMax             = 0xFFFFFFFF
};

using FeatureFlagBits = uint32_t;
```

### Enum & Value Types (Presentasi, Sinkronisasi, Rendering, Buffer, Shader & Pipeline — Phase 3B–4B)

```cpp
enum class Format : uint32_t {
    Unknown        = 0,
    R8G8B8A8Unorm  = 1,
    R8G8B8A8Srgb   = 2,
    B8G8R8A8Unorm  = 3,
    B8G8R8A8Srgb   = 4,
    D32Sfloat      = 5,
    D24UnormS8Uint = 6
};

enum class PresentMode : uint32_t {
    Immediate   = 0,
    Mailbox     = 1,
    Fifo        = 2,
    FifoRelaxed = 3
};

enum class ImageUsageFlag : uint32_t {
    None                   = 0x00000000,
    TransferSrc            = 0x00000001,
    TransferDst            = 0x00000002,
    Sampled                = 0x00000004,
    Storage                = 0x00000008,
    ColorAttachment        = 0x00000010,
    DepthStencilAttachment = 0x00000020,
    FlagMax                = 0xFFFFFFFF
};

using ImageUsageFlagBits = uint32_t;

inline constexpr uint64_t infiniteTimeout = std::numeric_limits<uint64_t>::max();

enum class ImageLayout : uint32_t {
    Undefined              = 0,
    General                = 1,
    ColorAttachment        = 2,
    DepthStencilAttachment = 3,
    ShaderReadOnly         = 4,
    TransferSrc            = 5,
    TransferDst            = 6,
    PresentSrc             = 7
};

enum class LoadOp : uint32_t {
    Load     = 0,
    Clear    = 1,
    DontCare = 2
};

enum class StoreOp : uint32_t {
    Store    = 0,
    DontCare = 1
};

enum class PipelineStageFlag : uint32_t {
    None                  = 0x00000000,
    TopOfPipe             = 0x00000001,
    ColorAttachmentOutput = 0x00000002,
    Transfer              = 0x00000004,
    BottomOfPipe          = 0x00000008,
    AllCommands           = 0x00000010,
    Host                  = 0x00000020,
    VertexShader          = 0x00000040,
    FragmentShader        = 0x00000080,
    EarlyFragmentTests    = 0x00000100,
    LateFragmentTests     = 0x00000200,
    FlagMax               = 0xFFFFFFFF
};

using PipelineStageFlagBits = uint32_t;

enum class CompareOp : uint32_t {
    Never          = 0,
    Less           = 1,
    Equal          = 2,
    LessOrEqual    = 3,
    Greater        = 4,
    NotEqual       = 5,
    GreaterOrEqual = 6,
    Always         = 7
};

struct ClearDepthStencil {
    float    depth{1.0f};
    uint32_t stencil{0u};
};

[[nodiscard]] constexpr bool isDepthFormat(Format format) noexcept {
    return (format == Format::D32Sfloat) || (format == Format::D24UnormS8Uint);
}

[[nodiscard]] constexpr bool isStencilFormat(Format format) noexcept {
    return format == Format::D24UnormS8Uint;
}

enum class ShaderStageFlag : uint32_t {
    None        = 0x00000000,
    Vertex      = 0x00000001,
    Fragment    = 0x00000002,
    Compute     = 0x00000004,
    AllGraphics = 0x00000003,
    FlagMax     = 0xFFFFFFFF
};

using ShaderStageFlagBits = uint32_t;

enum class IndexType : uint32_t {
    Uint16 = 0,
    Uint32 = 1
};

struct Viewport {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};
    float minDepth{0.0f};
    float maxDepth{1.0f};

    [[nodiscard]] constexpr bool operator==(const Viewport&) const noexcept = default;
};

struct Rect2D {
    int32_t  x{0};
    int32_t  y{0};
    uint32_t width{0u};
    uint32_t height{0u};

    [[nodiscard]] constexpr bool operator==(const Rect2D&) const noexcept = default;
};

enum class MemoryUsage : uint32_t {
    GpuOnly  = 0,
    CpuToGpu = 1,
    GpuToCpu = 2
};

enum class BufferUsageFlag : uint32_t {
    None          = 0x00000000,
    TransferSrc   = 0x00000001,
    TransferDst   = 0x00000002,
    Uniform       = 0x00000004,
    Storage       = 0x00000008,
    Index         = 0x00000010,
    Vertex        = 0x00000020,
    Indirect      = 0x00000040,
    DeviceAddress = 0x00000080,
    FlagMax       = 0xFFFFFFFF
};

using BufferUsageFlagBits = uint32_t;

struct MemoryStats {
    uint64_t allocationCount{0u};
    uint64_t allocatedBytes{0u};
    uint64_t blockCount{0u};
    uint64_t blockBytes{0u};
};

enum class SwapchainStatus : uint32_t {
    Ok         = 0,
    Suboptimal = 1,
    OutOfDate  = 2
};

struct ClearColor {
    float r{0.0f};
    float g{0.0f};
    float b{0.0f};
    float a{1.0f};
};

struct Extent2D {
    uint32_t width{0u};
    uint32_t height{0u};

    [[nodiscard]] constexpr bool operator==(const Extent2D&) const noexcept = default;
};

struct QueueFamilyInfo {
    uint32_t                    familyIndex{aru::base::invalidIndex};
    uint32_t                    queueCount{0u};
    aru::base::Flags<QueueFlag> flags{};
};
```

---

## 3. `aru.core:graphics.Loader`

Sumber: [engine/modules/core/graphics/loader.cppm](../../engine/modules/core/graphics/loader.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/loader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/loader_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Owner`, `:base.Error`, `:windowing.DynLib`, `:graphics.Types`

### Deklarasi Publik

```cpp
namespace handle {
    class Loader;
    class Instance;
}

class Instance;
class Loader;
using LoaderOwner = aru::base::Owner<Loader>;

[[nodiscard]] aru::base::Result<LoaderOwner> createLoader(std::string_view overrideLibraryPath = {});

class Loader {
    aru::windowing::DynLibOwner library{};
    void*                       nativeState{};
    ApiVersion                  runtimeApiVersion{};

    Loader(aru::windowing::DynLibOwner loadedLibrary, void* state, ApiVersion apiVersion) noexcept;

    friend struct LoaderInternal;
    friend class handle::Loader;
    friend class Instance;
    friend class handle::Instance;
    friend aru::base::Result<LoaderOwner> createLoader(std::string_view overrideLibraryPath);

    public:
    ~Loader() noexcept;

    Loader(const Loader&)            = delete;
    Loader& operator=(const Loader&) = delete;

    Loader(Loader&&) noexcept            = delete;
    Loader& operator=(Loader&&) noexcept = delete;
};

namespace handle {
    class Loader {
        aru::graphics::Loader& baseLoader;

        public:
        explicit Loader(aru::graphics::Loader& target) noexcept;

        Loader(const Loader&) noexcept = default;
        Loader(Loader&&) noexcept      = default;

        [[nodiscard]] bool             isLoaded() const noexcept;
        [[nodiscard]] std::string_view libraryPath() const noexcept;
        [[nodiscard]] ApiVersion       runtimeApiVersion() const noexcept;
    };
}
```

### Kontrak & Error Code

| Kondisi | Kode Error (`aru::base::ErrorCode`) | Perilaku |
| :--- | :--- | :--- |
| Platform tidak memiliki nama library Vulkan default dan `overrideLibraryPath` kosong | `NotSupported` | Mengembalikan error sebelum pemuatan DLL |
| Gagal memuat pustaka dinamis (`aru::windowing::loadDynLib`) | *Diteruskan apa adanya* (`LibraryLoadFailed` / `InvalidArgument`) | Error asli dari `:windowing.DynLib` dipertahankan beserta `nativeCode` |
| Simbol entry-point loader global gagal di-resolve atau bernilai null | `GraphicsFailure` | Menyertakan `nativeCode` bila tersedia dari `symbolRaw()` |
| Salah satu fungsi global wajib (`enumerateInstanceExtensionProperties`, `enumerateInstanceLayerProperties`, `createInstance`) tidak tersedia | `GraphicsFailure` | Loader tidak dikembalikan |
| Query versi runtime (`enumerateInstanceVersion`) mengembalikan error | `GraphicsFailure` | Menyertakan `nativeCode` dari hasil backend |

- **Pustaka Default per OS:** `"vulkan-1.dll"` di Windows (`_WIN32`), `"libvulkan.so.1"` di Linux (`__linux__`). Tidak ada penautan ke import library `vulkan-1.lib`.
- **Fallback Versi Pra-1.1:** Jika simbol query versi runtime tidak tersedia pada loader lama, `runtimeApiVersion()` melaporkan `1.0.0`. Penolakan versi di bawah `1.3.0` dilakukan pada tahap `createInstance()`, bukan di `createLoader()`.
- **Kepemilikan:** `Loader` memenuhi `aru::base::PinnedDataClass<Loader>`. Saat `createInstance()` berhasil, `LoaderOwner` dipindahkan ke dalam `Instance` dan dilepas paling akhir di `~Instance()`.
- **Handle Assignment:** Copy/move constructor `handle::Loader` aktif (`= default`), sedangkan copy/move assignment ter-delete secara implisit karena member referensi `baseLoader`.

---

## 4. `aru.core:graphics.Surface`

Sumber: [engine/modules/core/graphics/surface.cppm](../../engine/modules/core/graphics/surface.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/surface_vulkan.cpp](../../engine/sources/core/graphics/vulkan/surface_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Owner`, `:windowing.Window`

### Deklarasi Publik

```cpp
namespace handle {
    class Surface;
    class Instance;
    class Adapter;
    class Device;
}

class Instance;
class Adapter;
class Device;

class Surface {
    uint32_t                            id{0u};
    uint64_t                            nativeHandle{0u};
    void*                               ownerInstanceState{};
    aru::windowing::NativeSurfaceHandle windowSurface{};

    Surface(uint32_t surfaceId, uint64_t rawHandle, void* instanceState, aru::windowing::NativeSurfaceHandle nativeWindowSurface) noexcept;

    friend struct SurfaceInternal;
    friend class handle::Surface;
    friend class handle::Instance;
    friend class handle::Adapter;
    friend class handle::Device;
    friend class Instance;
    friend class Adapter;
    friend class Device;

    public:
    ~Surface() noexcept;

    Surface(const Surface&)            = delete;
    Surface& operator=(const Surface&) = delete;

    Surface(Surface&&) noexcept            = delete;
    Surface& operator=(Surface&&) noexcept = delete;
};

using SurfaceOwner = aru::base::Owner<Surface>;

namespace handle {
    class Surface {
        aru::graphics::Surface& baseSurface;

        friend class Adapter;
        friend class Device;
        friend class Instance;

        public:
        explicit Surface(aru::graphics::Surface& target) noexcept;

        Surface(const Surface&) noexcept = default;
        Surface(Surface&&) noexcept      = default;

        [[nodiscard]] uint32_t id() const noexcept;
        [[nodiscard]] bool     isValid() const noexcept;
    };
}
```

### Pembuatan & Penghancuran (pada `handle::Instance`)

| Method pada `handle::Instance` | Kode Error / Hasil | Keterangan |
| :--- | :--- | :--- |
| `createSurface(const aru::windowing::NativeSurfaceHandle& windowSurface)` | `InvalidArgument` | `windowSurface.isValid()` bernilai `false` |
| `createSurface(...)` | `InvalidState` | Instance belum terinisialisasi atau handle native instance bernilai null |
| `createSurface(...)` | `NotSupported` | Platform tidak cocok dengan backend aktif (saat ini hanya Win32 pada `_WIN32`) atau ekstensi `VK_KHR_win32_surface` tidak diaktifkan |
| `createSurface(...)` | `GraphicsFailure` | Pembuatan surface native gagal (menyertakan `nativeCode`) |
| `destroySurface(uint32_t surfaceId) noexcept` | `bool` | Menghapus `SurfaceOwner` berdasarkan ID (`true` jika ditemukan dan dihancurkan, `false` jika tidak ada) |
| `surfaceCount() const noexcept` | `size_t` | Jumlah `Surface` aktif yang dimiliki `Instance` |

- **Penyimpanan Handle 64-bit:** `nativeHandle` bertipe `uint64_t` agar aman menampung handle surface pointer maupun non-dispatchable 64-bit lintas arsitektur.
- **ID Monoton:** `nextSurfaceId` dimulai dari `1u` dan tidak pernah dipakai ulang selama umur `Instance`.
- **Aturan Lifetime:** `Surface` merujuk pada `windowSurface` milik `Window` dan pada `ownerInstanceState` milik `Instance`. Oleh karena itu, hancurkan `Device` yang menggunakan surface terlebih dahulu, lalu `Surface` (atau seluruh `InstanceOwner`) **sebelum** `Window` dan `ContextOwner`.

---

## 5. `aru.core:graphics.Adapter`

Sumber: [engine/modules/core/graphics/adapter.cppm](../../engine/modules/core/graphics/adapter.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/adapter_vulkan.cpp](../../engine/sources/core/graphics/vulkan/adapter_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`

### Struct `AdapterInfo`

```cpp
struct AdapterInfo {
    uint32_t                      adapterIndex{0u};
    std::string                   name{};
    uint32_t                      vendorId{0u};
    uint32_t                      deviceId{0u};
    AdapterType                   type{AdapterType::Unknown};
    ApiVersion                    apiVersion{};
    uint64_t                      dedicatedVideoMemoryBytes{0u};
    aru::base::Flags<FeatureFlag> supportedFeatures{};
    uint32_t                      graphicsQueueFamily{aru::base::invalidIndex};
    uint32_t                      computeQueueFamily{aru::base::invalidIndex};
    uint32_t                      transferQueueFamily{aru::base::invalidIndex};

    [[nodiscard]] bool meetsMinimumRequirements() const noexcept;
};
```

- `dedicatedVideoMemoryBytes` adalah total ukuran seluruh memory heap berjenis *device-local*.
- `meetsMinimumRequirements()` bernilai `true` hanya apabila:
  1. `apiVersion.isAtLeast(1u, 3u)`
  2. `graphicsQueueFamily != aru::base::invalidIndex`
  3. Seluruh enam fitur baseline terpenuhi di `supportedFeatures`: `DynamicRendering`, `Synchronization2`, `TimelineSemaphore`, `BufferDeviceAddress`, `DescriptorIndexing`, dan `Swapchain`.
- Pemilihan queue family default saat enumerasi di `instance_vulkan.cpp`:
  - `graphicsQueueFamily`: family pertama dengan `queueCount > 0` dan flag `Graphics`.
  - `computeQueueFamily`: prioritas *dedicated compute* (`Compute` tanpa `Graphics`), lalu family pertama dengan `Compute`, atau fallback ke `graphicsQueueFamily`.
  - `transferQueueFamily`: prioritas *dedicated transfer* (`Transfer` tanpa `Graphics` dan tanpa `Compute`), lalu *non-graphics transfer* (`Transfer` tanpa `Graphics`), lalu family pertama dengan `Transfer`, atau fallback ke `computeQueueFamily`.

### Data Class `Adapter` & `handle::Adapter`

```cpp
namespace handle {
    class Adapter;
    class Instance;
}

class Instance;

class Adapter {
    void*                        nativeHandle{};
    void*                        ownerInstanceState{};
    AdapterInfo                  info{};
    std::vector<QueueFamilyInfo> queueFamilies{};

    Adapter(void* rawHandle, void* instanceState, AdapterInfo adapterInfo, std::vector<QueueFamilyInfo> families) noexcept;

    friend struct AdapterInternal;
    friend class handle::Adapter;
    friend class handle::Instance;
    friend class Instance;

    public:
    ~Adapter() noexcept;

    Adapter(const Adapter&)            = delete;
    Adapter& operator=(const Adapter&) = delete;

    Adapter(Adapter&&) noexcept            = delete;
    Adapter& operator=(Adapter&&) noexcept = delete;
};

using AdapterOwner = aru::base::Owner<Adapter>;

namespace handle {
    class Adapter {
        aru::graphics::Adapter& baseAdapter;

        public:
        explicit Adapter(aru::graphics::Adapter& target) noexcept;

        Adapter(const Adapter&) noexcept = default;
        Adapter(Adapter&&) noexcept      = default;

        [[nodiscard]] const AdapterInfo&               info() const noexcept;
        [[nodiscard]] std::span<const QueueFamilyInfo> queueFamilies() const noexcept;
        [[nodiscard]] bool                             supportsFeature(FeatureFlag feature) const noexcept;
        [[nodiscard]] bool                             supportsPresent(const Surface& surface) const noexcept;
    };
}
```

### Enumerasi & Pemilihan (pada `handle::Instance`)

| Method pada `handle::Instance` | Kode Error / Hasil | Keterangan |
| :--- | :--- | :--- |
| `adapterCount() const noexcept` | `size_t` | Jumlah adapter fisik yang berhasil dienumerasi |
| `adapter(size_t index) const` | `OutOfRange` | `index >= adapterCount()` |
| `selectBestAdapter(AdapterPreference pref = AdapterPreference::HighPerformance, const Surface* optionalSurface = nullptr) const` | `NotFound` / `NotSupported` | `NotFound` jika daftar adapter kosong; `NotSupported` jika tidak ada adapter yang memenuhi syarat minimum Vulkan 1.3 dan dukungan present (bila `optionalSurface != nullptr`) |

Skema skor `selectBestAdapter()`:

| `AdapterType` | `HighPerformance` / `Any` | `LowPower` |
| :--- | :---: | :---: |
| `Discrete` | `40` | `30` |
| `Integrated` | `30` | `40` |
| `Virtual` | `20` | `20` |
| `Cpu` | `10` | `10` |
| `Unknown` | `0` | `0` |

Jika skor sama, pemenang ditentukan berdasarkan **`dedicatedVideoMemoryBytes` terbesar**. `handle::Adapter::supportsPresent(surface)` memverifikasi bahwa `surface` valid dan berasal dari `Instance` yang sama, lalu memeriksa `graphicsQueueFamily` terlebih dahulu sebelum iterasi ke family lain.

---

## 6. `aru.core:graphics.Sync` *(Phase 3B)*

Sumber: [engine/modules/core/graphics/sync.cppm](../../engine/modules/core/graphics/sync.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/sync_vulkan.cpp](../../engine/sources/core/graphics/vulkan/sync_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`

Arunimesta menggunakan **`TimelineSemaphore`** untuk sinkronisasi CPU↔GPU lintas *frames-in-flight* (menggantikan *fence* legacy) dan **`BinarySemaphore`** khusus operasi WSI swapchain (*acquire* per-frame & *renderFinished* per-swapchain-image).

### Deklarasi Publik

```cpp
class BinarySemaphore;
using BinarySemaphoreOwner = aru::base::Owner<BinarySemaphore>;

class TimelineSemaphore;
using TimelineSemaphoreOwner = aru::base::Owner<TimelineSemaphore>;

namespace handle {
    class BinarySemaphore {
        aru::graphics::BinarySemaphore& baseSemaphore;

        public:
        explicit BinarySemaphore(aru::graphics::BinarySemaphore& target) noexcept;

        BinarySemaphore(const BinarySemaphore&) noexcept = default;
        BinarySemaphore(BinarySemaphore&&) noexcept      = default;

        [[nodiscard]] uint32_t id() const noexcept;
        [[nodiscard]] bool     isValid() const noexcept;
    };

    class TimelineSemaphore {
        aru::graphics::TimelineSemaphore& baseSemaphore;

        public:
        explicit TimelineSemaphore(aru::graphics::TimelineSemaphore& target) noexcept;

        TimelineSemaphore(const TimelineSemaphore&) noexcept = default;
        TimelineSemaphore(TimelineSemaphore&&) noexcept      = default;

        [[nodiscard]] uint32_t                    id() const noexcept;
        [[nodiscard]] bool                        isValid() const noexcept;
        [[nodiscard]] aru::base::Result<uint64_t> value() const;
        [[nodiscard]] aru::base::Result<bool>     wait(uint64_t targetValue, uint64_t timeoutNanoseconds = infiniteTimeout) const;
        [[nodiscard]] aru::base::Result<void>     signal(uint64_t nextValue) const;
    };
}

struct BinarySemaphoreOp {
    handle::BinarySemaphore             semaphore;
    aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
};

struct TimelineSemaphoreOp {
    handle::TimelineSemaphore           semaphore;
    uint64_t                            value{0u};
    aru::base::Flags<PipelineStageFlag> stage{PipelineStageFlag::AllCommands};
};
```

- `TimelineSemaphore::wait()` mengembalikan `true` saat counter mencapai `>= targetValue`, `false` bila timeout habis tanpa error, atau `Error` bila backend gagal.
- `BinarySemaphore` dan `TimelineSemaphore` dibuat & dimiliki oleh `Device` (`createBinarySemaphore()`, `destroyBinarySemaphore()`, `createTimelineSemaphore(initialValue)`, `destroyTimelineSemaphore()`).

---

## 7. `aru.core:graphics.Swapchain` *(Phase 3B)*

Sumber: [engine/modules/core/graphics/swapchain.cppm](../../engine/modules/core/graphics/swapchain.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/swapchain_vulkan.cpp](../../engine/sources/core/graphics/vulkan/swapchain_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Sync`

### Deklarasi Publik

```cpp
struct SwapchainDesc {
    Extent2D                         desiredExtent{1280u, 720u};
    Format                           preferredFormat{Format::B8G8R8A8Srgb};
    PresentMode                      preferredPresentMode{PresentMode::Fifo};
    uint32_t                         preferredImageCount{3u};
    aru::base::Flags<ImageUsageFlag> imageUsage{ImageUsageFlag::ColorAttachment};
    bool                             clipped{true};
};

struct AcquiredImage {
    uint32_t        imageIndex{aru::base::invalidIndex};
    SwapchainStatus status{SwapchainStatus::Ok};
};

using SwapchainOwner = aru::base::Owner<Swapchain>;

namespace handle {
    class Swapchain {
        aru::graphics::Swapchain& baseSwapchain;

        public:
        explicit Swapchain(aru::graphics::Swapchain& target) noexcept;

        Swapchain(const Swapchain&) noexcept = default;
        Swapchain(Swapchain&&) noexcept      = default;

        [[nodiscard]] uint32_t                           id() const noexcept;
        [[nodiscard]] bool                               isValid() const noexcept;
        [[nodiscard]] Extent2D                           extent() const noexcept;
        [[nodiscard]] Format                             format() const noexcept;
        [[nodiscard]] PresentMode                        presentMode() const noexcept;
        [[nodiscard]] uint32_t                           imageCount() const noexcept;
        [[nodiscard]] aru::base::Result<BinarySemaphore> renderFinishedSemaphore(uint32_t imageIndex) const;
        [[nodiscard]] aru::base::Result<AcquiredImage>   acquireNextImage(const handle::BinarySemaphore& signalSemaphore, uint64_t timeoutNanoseconds = infiniteTimeout);
        [[nodiscard]] aru::base::Result<void>            recreate(const SwapchainDesc& desc);
    };
}
```

### Kontrak Penting Swapchain
- **Default `PresentMode::Fifo`:** Selalu didukung oleh seluruh driver dan hemat daya; `preferredPresentMode` lain (`Mailbox`/`Immediate`) otomatis fallback ke `Fifo` bila tidak tersedia.
- **`renderFinishedSemaphore(imageIndex)` per-swapchain-image:** `Swapchain` memiliki satu `BinarySemaphoreOwner` untuk setiap image swapchain dan membuatnya ulang bersama swapchain saat `recreate()`. Gunakan `swapchain.renderFinishedSemaphore(acquired.imageIndex)` sebagai semaphore signal submit dan semaphore wait `present()` agar bebas dari validation error reuse semaphore WSI. Indeks di luar jangkauan mengembalikan `ErrorCode::OutOfRange`.
- **`Suboptimal` vs `OutOfDate` pada `acquireNextImage()`:**
  - `SwapchainStatus::OutOfDate`: tidak ada image yang di-acquire dan `signalSemaphore` tidak di-signal — lewati submit/present lalu panggil `recreate()`.
  - `SwapchainStatus::Suboptimal`: image **tetap** di-acquire dan `signalSemaphore` **sudah** di-signal — selesaikan record, submit, dan present frame ini terlebih dahulu, baru tandai `recreate()` untuk frame berikutnya.
- **Keamanan `recreate()` (`oldSwapchainRetired`):** `desiredExtent == {0, 0}` ditolak dengan `ErrorCode::InvalidArgument` tanpa merusak swapchain aktif. Bila pembuatan swapchain baru sudah berhasil (`oldSwapchainRetired = true`) namun pembuatan image view / semaphore gagal, resource baru dan state lama dibersihkan ke kondisi kosong yang aman sehingga pemanggilan `recreate()` berikutnya tetap dapat dicoba ulang.

---

## 8. `aru.core:graphics.Buffer` *(Phase 4A)*

Sumber: [engine/modules/core/graphics/buffer.cppm](../../engine/modules/core/graphics/buffer.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/buffer_vulkan.cpp](../../engine/sources/core/graphics/vulkan/buffer_vulkan.cpp), [engine/sources/core/graphics/vulkan/vma_impl.cpp](../../engine/sources/core/graphics/vulkan/vma_impl.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Error`, `:base.Flags`, `:base.Pool`, `:graphics.Types`

Partisi ini menerapkan kategori kepemilikan **Resource GPU Dinamis** (lihat [Arsitektur Besar](../architecture.md)): seluruh buffer disimpan di dalam `aru::base::ResourcePool<BufferRecord, BufferTag>` milik `Device` dan diakses melalui handle generational ringan **`BufferHandle`** (`index` + `generation`), **bukan** melalui `Owner<T>` ataupun `handle::Buffer`.

### Deklarasi Publik

```cpp
struct BufferTag {};

using BufferHandle = aru::base::GenerationalHandle<BufferTag>;

struct BufferDesc {
    uint64_t                          size{0u};
    aru::base::Flags<BufferUsageFlag> usage{};
    MemoryUsage                       memoryUsage{MemoryUsage::GpuOnly};
    bool                              persistentlyMapped{false};
};

struct BufferInfo {
    uint64_t                          size{0u};
    aru::base::Flags<BufferUsageFlag> usage{};
    MemoryUsage                       memoryUsage{MemoryUsage::GpuOnly};
    uint64_t                          deviceAddress{0u};
    bool                              hostVisible{false};
};

struct BufferCopyRegion {
    uint64_t srcOffset{0u};
    uint64_t dstOffset{0u};
    uint64_t size{0u};
};
```

> **Tipe Internal Non-Ekspor:** Di dalam `buffer.cppm` (namespace `aru::graphics` tanpa `export`), dideklarasikan record internal `BufferRecord` (`nativeBuffer`, `nativeAllocation`, `mappedPointer`, `info`) dan `PendingBufferDestroy` (`nativeBuffer`, `nativeAllocation`, `timelineId`, `retireValue`) agar tidak bocor ke API publik maupun membawa tipe backend/alokator ke antarmuka modul.

### Kontrak `ResourcePool`, `GenerationalHandle`, & Proteksi ABA

- `BufferHandle` adalah `aru::base::GenerationalHandle<BufferTag>` sehingga secara statis terpisah dari tag resource GPU lain di masa mendatang (seperti `ImageTag` atau `PipelineTag`).
- Setiap slot baru mulai dengan `generation = 1u`. Ketika `destroyBuffer(handle)` atau `deferDestroyBuffer(handle, ...)` dipanggil, slot di-`reset()` dan `generation` dinaikkan (melompati `invalidGeneration` / `0u` ke `1u` bila terjadi wrap 32-bit).
- Penggunaan handle lama setelah penghancuran atau setelah slot dipakai ulang (*ABA protection*) gagal dengan aman:
  - `isBufferAlive(stale)` → `false`
  - `destroyBuffer(stale)` → `false`
  - `bufferInfo(stale)` / `writeBuffer(stale, ...)` / `readBuffer(stale, ...)` / `uploadBufferData(stale, ...)` / `deferDestroyBuffer(stale, ...)` / `copyBuffer(...)` / `bufferBarrier(...)` → `ErrorCode::InvalidHandle`.
- Karena `ResourcePool::emplace()` melakukan `freeIndices.reserve(slots.size() + 1u)` di muka, `destroy()` dan `clear()` tidak pernah mengalokasi memori baru dan aman dipanggil dalam konteks `noexcept`.

### Catatan `MemoryUsage`, `persistentlyMapped`, & `DeviceAddress`

- Pemetaan mode memori ke VulkanMemoryAllocator (`v3.5.0`) di `buffer_vulkan.cpp`:
  - `MemoryUsage::GpuOnly` → preferensi memori device-local (`hostVisible = false`).
  - `MemoryUsage::CpuToGpu` → akses host *sequential write* + **dipetakan persisten** (`hostVisible = true`).
  - `MemoryUsage::GpuToCpu` → akses host *random* + **dipetakan persisten** (`hostVisible = true`).
- **`persistentlyMapped`:** Jika `memoryUsage == MemoryUsage::GpuOnly` **dan** `persistentlyMapped == true`, `createBuffer()` mengembalikan `ErrorCode::InvalidArgument`. Untuk buffer `CpuToGpu` dan `GpuToCpu`, implementasi saat ini **selalu** memetakan alokasi secara persisten (`mappedPointer != nullptr`, `hostVisible = true`) terlepas dari nilai bool `persistentlyMapped`.
- **`BufferUsageFlag::DeviceAddress`:** Alokator pada `Device` selalu diaktifkan dengan dukungan *Buffer Device Address* (selaras dengan fitur baseline wajib Vulkan 1.2/1.3). Bila `usage` menyertakan `BufferUsageFlag::DeviceAddress`, `createBuffer()` otomatis meng-query alamat 64-bit dan menyimpannya pada `BufferInfo::deviceAddress` (gagal dengan `GraphicsFailure` bila alamat bernilai `0u`, atau `InvalidState` bila fungsi query belum ter-resolve). Bila flag tersebut tidak diset, `deviceAddress` bernilai `0u`.
- **`writeBuffer()` / `readBuffer()` pada `GpuOnly`:** Ditolak dengan **`ErrorCode::NotSupported`** karena tidak host-visible; gunakan `uploadBufferData()` (atau `copyBuffer()` ke/dari staging buffer) untuk transfer ke/dari buffer `GpuOnly`.

---

## 9. `aru.core:graphics.Image` *(Phase 5C)*

Sumber: [engine/modules/core/graphics/image.cppm](../../engine/modules/core/graphics/image.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/image_vulkan.cpp](../../engine/sources/core/graphics/vulkan/image_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Flags`, `:base.Pool`, `:graphics.Types`

Partisi ini menerapkan kategori **Resource GPU Dinamis**: image 2D dan sampler disimpan di `ResourcePool` milik `Device` dan diakses melalui **`ImageHandle`** serta **`SamplerHandle`**.

### Deklarasi Publik

```cpp
struct ImageTag {};

using ImageHandle = aru::base::GenerationalHandle<ImageTag>;

struct SamplerTag {};

using SamplerHandle = aru::base::GenerationalHandle<SamplerTag>;

inline constexpr uint32_t invalidBindlessIndex = 0u;
inline constexpr uint32_t maxBindlessTextures  = 1024u;

enum class FilterMode : uint32_t {
    Nearest = 0,
    Linear  = 1
};

enum class AddressMode : uint32_t {
    ClampToEdge = 0,
    Repeat      = 1
};

struct ImageDesc {
    Extent2D                         extent{};
    Format                           format{Format::R8G8B8A8Unorm};
    aru::base::Flags<ImageUsageFlag> usage{};
};

struct ImageInfo {
    Extent2D                         extent{};
    Format                           format{Format::Unknown};
    aru::base::Flags<ImageUsageFlag> usage{};
    uint32_t                         bytesPerPixel{4u};
};

struct SamplerDesc {
    FilterMode  minFilter{FilterMode::Linear};
    FilterMode  magFilter{FilterMode::Linear};
    AddressMode addressU{AddressMode::ClampToEdge};
    AddressMode addressV{AddressMode::ClampToEdge};
};
```

> **Tipe Internal Non-Ekspor:** `image.cppm` mendeklarasikan record non-ekspor `ImageRecord` (`nativeImage`, `nativeView`, `nativeAllocation`, `info`), `PendingImageDestroy`, dan `SamplerRecord` (`nativeSampler`) sehingga tidak ada simbol backend yang bocor ke interface modul.

### Catatan Image *Transfer-Only* & Tabel Tekstur Bindless

- **Pembuatan Image View Bersyarat:** Di `image_vulkan.cpp`, image view native (`VkImageView`) **hanya dibuat** bila `desc.usage` menyertakan minimal satu flag *viewable* (`Sampled`, `Storage`, `ColorAttachment`, atau `DepthStencilAttachment`). Untuk image *transfer-only* (mis. hanya `TransferSrc` / `TransferDst`), `nativeView` bernilai `0u` agar mematuhi aturan validasi Vulkan untuk image non-viewable.
- **Format & Validasi Usage *(diperluas Phase 6B)*:** `createImage()` mendukung format warna `R8G8B8A8Unorm`, `R8G8B8A8Srgb`, `B8G8R8A8Unorm`, dan `B8G8R8A8Srgb` (`bytesPerPixel = 4u`) serta format depth `D32Sfloat` dan `D24UnormS8Uint` (`bytesPerPixel = 4u`), dengan `extent.width > 0` dan `extent.height > 0`. Aturan validasi usage:
  - Image berformat depth **wajib** menyertakan `ImageUsageFlag::DepthStencilAttachment` dan **dilarang** menyertakan `ImageUsageFlag::ColorAttachment` (`ErrorCode::InvalidArgument`).
  - Image berformat warna **dilarang** menyertakan `ImageUsageFlag::DepthStencilAttachment` (`ErrorCode::InvalidArgument`).
  - `uploadImageData()` **menolak** image berformat depth/stencil dengan `ErrorCode::InvalidArgument`.
- **Catatan View `D24UnormS8Uint` + `Sampled`:** Ketika `Format::D24UnormS8Uint` dibuat dengan kombinasi `ImageUsageFlag::Sampled | ImageUsageFlag::DepthStencilAttachment`, image view saat ini bersifat **depth-only** (bit aspek stencil tidak disertakan agar tetap valid untuk sampling). Hindari mengikat image tersebut sebagai combined stencil attachment sampai dukungan *dual views* (depth view & stencil view terpisah) diimplementasikan.
- **Slot Bindless Global (`maxBindlessTextures = 1024u`):** Slot `0u` dicadangkan sebagai sentinel `invalidBindlessIndex`. Slot yang dapat dipakai adalah `1u .. 1023u` (`1023` slot aktif). `registerBindlessTexture(image, sampler)` mensyaratkan `ImageUsageFlag::Sampled` dan image view yang valid.

---

## 10. `aru.core:graphics.Shader` *(Phase 4B)*

Sumber: [engine/modules/core/graphics/shader.cppm](../../engine/modules/core/graphics/shader.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/shader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/shader_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Pool`, `:graphics.Types`

Partisi ini juga menerapkan kategori **Resource GPU Dinamis**: shader module disimpan di `aru::base::ResourcePool<ShaderRecord, ShaderTag>` milik `Device` dan diakses melalui **`ShaderHandle`**.

### Deklarasi Publik

```cpp
struct ShaderTag {};

using ShaderHandle = aru::base::GenerationalHandle<ShaderTag>;

struct ShaderDesc {
    std::span<const uint32_t> spirvWords{};
};

struct ShaderStageDesc {
    ShaderHandle     shader{};
    ShaderStageFlag  stage{ShaderStageFlag::Vertex};
    std::string_view entryPoint{"main"};
};
```

> **Tipe Internal Non-Ekspor:** Di dalam `shader.cppm` (namespace `aru::graphics` tanpa `export`), dideklarasikan record internal `ShaderRecord` (`nativeModule`, `codeSizeBytes`) sehingga tipe backend tidak bocor ke interface modul.

### Kontrak & Validasi Shader

- `createShader(const ShaderDesc& desc)` memvalidasi bahwa device/dispatch siap (`InvalidState`), `desc.spirvWords` tidak kosong (`InvalidArgument`), serta word pertama cocok dengan magic number SPIR-V `0x07230203u` (`InvalidArgument`). Kegagalan pembuatan shader module native mengembalikan `GraphicsFailure` beserta `nativeCode`.
- Satu `ShaderHandle` (misalnya hasil kompilasi `shaders/triangle.slang` yang berisi entry point `vsMain` dan `fsMain`) dapat dirujuk sekaligus oleh `vertexStage` dan `fragmentStage` pada `GraphicsPipelineDesc`.
- Setelah `createGraphicsPipeline()` selesai mengompilasi pipeline, shader module **dapat langsung dihancurkan** dengan `device.destroyShader(shader)` tanpa memengaruhi pipeline yang sudah terbentuk.
- `isShaderAlive()`, `destroyShader()`, dan `shaderCount()` mengikuti kontrak proteksi ABA `ResourcePool` yang sama dengan buffer.

---

## 11. `aru.core:graphics.Pipeline` *(Phase 4B, diperluas Phase 5C & 6B)*

Sumber: [engine/modules/core/graphics/pipeline.cppm](../../engine/modules/core/graphics/pipeline.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp](../../engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Flags`, `:base.Pool`, `:graphics.Types`, `:graphics.Shader`

Partisi ini menerapkan kategori **Resource GPU Dinamis** berbasis **Vulkan 1.3 Dynamic Rendering** (tanpa objek `RenderPass` / `Framebuffer` legacy): pipeline disimpan di `aru::base::ResourcePool<PipelineRecord, PipelineTag>` milik `Device` dan diakses melalui **`PipelineHandle`**.

### Deklarasi Publik

```cpp
struct PipelineTag {};

using PipelineHandle = aru::base::GenerationalHandle<PipelineTag>;

enum class PrimitiveTopology : uint32_t {
    TriangleList  = 0,
    TriangleStrip = 1,
    LineList      = 2,
    PointList     = 3
};

enum class PolygonMode : uint32_t {
    Fill = 0,
    Line = 1
};

enum class CullMode : uint32_t {
    None  = 0,
    Front = 1,
    Back  = 2
};

enum class FrontFace : uint32_t {
    CounterClockwise = 0,
    Clockwise        = 1
};

enum class BlendMode : uint32_t {
    Opaque     = 0,
    AlphaBlend = 1
};

struct PushConstantRange {
    aru::base::Flags<ShaderStageFlag> stages{ShaderStageFlag::AllGraphics};
    uint32_t                          offset{0u};
    uint32_t                          size{0u};
};

struct GraphicsPipelineDesc {
    ShaderStageDesc                    vertexStage{.shader = {}, .stage = ShaderStageFlag::Vertex, .entryPoint = "vsMain"};
    ShaderStageDesc                    fragmentStage{.shader = {}, .stage = ShaderStageFlag::Fragment, .entryPoint = "fsMain"};
    std::span<const Format>            colorAttachmentFormats{};
    Format                             depthAttachmentFormat{Format::Unknown};
    std::span<const PushConstantRange> pushConstantRanges{};
    PrimitiveTopology                  topology{PrimitiveTopology::TriangleList};
    PolygonMode                        polygonMode{PolygonMode::Fill};
    CullMode                           cullMode{CullMode::None};
    FrontFace                          frontFace{FrontFace::CounterClockwise};
    BlendMode                          blendMode{BlendMode::Opaque};
    bool                               useBindlessTextures{false};
    bool                               depthTestEnable{true};
    bool                               depthWriteEnable{true};
    CompareOp                          depthCompareOp{CompareOp::LessOrEqual};
};
```

> **Tipe Internal Non-Ekspor:** Di dalam `pipeline.cppm` (namespace `aru::graphics` tanpa `export`), dideklarasikan `PipelineRecord` (`nativePipeline`, `nativeLayout`, `maxPushConstantSize`, `pushConstantStageMask`, `usesBindlessTextures`) dan `PendingPipelineDestroy` (`nativePipeline`, `nativeLayout`, `timelineId`, `retireValue`).

### Kontrak & Validasi Graphics Pipeline

- **Vertex Input Kosong (*BDA Vertex Pulling*):** Pipeline grafis Phase 4B menggunakan *vertex input state* kosong; vertex ditarik langsung oleh shader menggunakan alamat 64-bit buffer (*Buffer Device Address*) yang dikirim lewat push constant dan diindeks dengan `SV_VertexID` (atau indeks dari `bindIndexBuffer()` / `drawIndexed()`).
- **Dynamic Viewport & Scissor:** Setiap pipeline selalu mengaktifkan state dinamis *viewport* dan *scissor*; pemanggil wajib memanggil `cmd.setViewport()` dan `cmd.setScissor()` sebelum `draw()` / `drawIndexed()`.
- **Validasi `createGraphicsPipeline()`:**
  - `vertexStage.shader` dan `fragmentStage.shader` harus hidup di `shaderPool` (`InvalidHandle`).
  - `vertexStage.stage == ShaderStageFlag::Vertex`, `fragmentStage.stage == ShaderStageFlag::Fragment`, serta kedua `entryPoint` tidak kosong (`InvalidArgument`).
  - `colorAttachmentFormats` tidak kosong dan hanya berisi format warna valid (`R8G8B8A8Unorm`, `R8G8B8A8Srgb`, `B8G8R8A8Unorm`, `B8G8R8A8Srgb`); `depthAttachmentFormat` hanya menerima `Unknown`, `D32Sfloat`, atau `D24UnormS8Uint` (`InvalidArgument`). Untuk `D24UnormS8Uint`, format stencil attachment ikut diset ke format yang sama.
  - `topology`, `polygonMode`, `cullMode`, `frontFace`, `blendMode`, dan `depthCompareOp` harus bernilai enum yang didukung (`InvalidArgument`).
  - `PolygonMode::Line` memerlukan fitur device **`fillModeNonSolid`**; bila adapter tidak mendukungnya, dikembalikan **`ErrorCode::NotSupported`**.
  - Setiap `PushConstantRange`: `stages` tidak kosong & hanya memakai bit valid (`Vertex`, `Fragment`, `Compute`), `size > 0`, serta `offset` dan `size` kelipatan **4 byte** (`InvalidArgument`); rentang `offset + size` tidak boleh melampaui `maxPushConstantsSize` milik device (`OutOfRange`).
  - Jika pembuatan pipeline gagal setelah pipeline layout terbentuk, pipeline layout langsung dihancurkan sebelum mengembalikan `GraphicsFailure` beserta `nativeCode`.
- **Blend, Multisample & Depth State *(diperluas Phase 6B)*:** `BlendMode::Opaque` menonaktifkan blending; `BlendMode::AlphaBlend` mengaktifkan blending alfa standar (`SrcAlpha` / `OneMinusSrcAlpha` untuk RGB, `One` / `OneMinusSrcAlpha` untuk A). Multisampling diset tetap `1` sample per pixel. Bila `depthAttachmentFormat != Format::Unknown`, state depth aktif menggunakan `depthTestEnable` (default `true`), `depthWriteEnable` (default `true`), dan `depthCompareOp` (default `CompareOp::LessOrEqual`); *stencil test* saat ini tetap nonaktif (`stencilTestEnable = false`).
- **Tekstur Bindless (`useBindlessTextures = false` default):** Bila diset `true`, pipeline layout mengikat global bindless descriptor set layout pada set `0` (`binding 0`, `maxBindlessTextures` elemen), dan `handle::CommandBuffer::bindGraphicsPipeline()` otomatis mengikat descriptor set bindless global.

---

## 12. `aru.core:graphics.Command` *(Phase 3B–6B)*

Sumber: [engine/modules/core/graphics/command.cppm](../../engine/modules/core/graphics/command.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/command_vulkan.cpp](../../engine/sources/core/graphics/vulkan/command_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Swapchain`, `:graphics.Buffer`, `:graphics.Image`, `:graphics.Pipeline`

### Deklarasi Publik

```cpp
enum class CommandPoolFlag : uint32_t {
    None               = 0x00000000,
    Transient          = 0x00000001,
    ResetCommandBuffer = 0x00000002,
    FlagMax            = 0xFFFFFFFF
};

using CommandPoolFlagBits = uint32_t;

struct CommandPoolDesc {
    uint32_t                          queueFamilyIndex{aru::base::invalidIndex};
    aru::base::Flags<CommandPoolFlag> flags{CommandPoolFlag::ResetCommandBuffer};
};

enum class CommandBufferUsageFlag : uint32_t {
    None          = 0x00000000,
    OneTimeSubmit = 0x00000001,
    FlagMax       = 0xFFFFFFFF
};

using CommandBufferUsageFlagBits = uint32_t;

struct ColorAttachmentDesc {
    LoadOp     loadOp{LoadOp::Clear};
    StoreOp    storeOp{StoreOp::Store};
    ClearColor clearColor{0.0f, 0.0f, 0.0f, 1.0f};
};

struct DepthAttachmentDesc {
    LoadOp            loadOp{LoadOp::Clear};
    StoreOp           storeOp{StoreOp::DontCare};
    ClearDepthStencil clearValue{};
};

using CommandBufferOwner = aru::base::Owner<CommandBuffer>;
using CommandPoolOwner   = aru::base::Owner<CommandPool>;

namespace handle {
    class CommandBuffer {
        aru::graphics::CommandBuffer& baseBuffer;

        public:
        explicit CommandBuffer(aru::graphics::CommandBuffer& target) noexcept;

        CommandBuffer(const CommandBuffer&) noexcept = default;
        CommandBuffer(CommandBuffer&&) noexcept      = default;

        [[nodiscard]] bool                    isValid() const noexcept;
        [[nodiscard]] aru::base::Result<void> reset() const;
        [[nodiscard]] aru::base::Result<void> begin(aru::base::Flags<CommandBufferUsageFlag> usage = CommandBufferUsageFlag::OneTimeSubmit) const;
        [[nodiscard]] aru::base::Result<void> end() const;
        [[nodiscard]] aru::base::Result<void> transitionSwapchainImage(const handle::Swapchain& swapchain, uint32_t imageIndex, ImageLayout oldLayout, ImageLayout newLayout) const;
        [[nodiscard]] aru::base::Result<void> transitionImage(ImageHandle image, ImageLayout oldLayout, ImageLayout newLayout) const;
        [[nodiscard]] aru::base::Result<void> copyBuffer(BufferHandle srcBuffer, BufferHandle dstBuffer, const BufferCopyRegion& region) const;
        [[nodiscard]] aru::base::Result<void> bufferBarrier(BufferHandle buffer, aru::base::Flags<PipelineStageFlag> srcStage, aru::base::Flags<PipelineStageFlag> dstStage) const;
        [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const handle::Swapchain& swapchain, uint32_t imageIndex, const ColorAttachmentDesc& colorAttachment) const;
        [[nodiscard]] aru::base::Result<void> beginSwapchainRendering(const handle::Swapchain& swapchain, uint32_t imageIndex, const ColorAttachmentDesc& colorAttachment, ImageHandle depthTarget, const DepthAttachmentDesc& depthAttachment) const;
        [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle colorTarget, const ColorAttachmentDesc& colorAttachment) const;
        [[nodiscard]] aru::base::Result<void> beginRendering(ImageHandle colorTarget, const ColorAttachmentDesc& colorAttachment, ImageHandle depthTarget, const DepthAttachmentDesc& depthAttachment) const;
        void                                  endRendering() const noexcept;
        void                                  setViewport(const Viewport& viewport) const noexcept;
        void                                  setScissor(const Rect2D& scissor) const noexcept;
        [[nodiscard]] aru::base::Result<void> bindGraphicsPipeline(PipelineHandle pipeline) const;
        [[nodiscard]] aru::base::Result<void> pushConstants(PipelineHandle pipeline, aru::base::Flags<ShaderStageFlag> stages, uint32_t offset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<void> bindIndexBuffer(BufferHandle buffer, uint64_t offset = 0u, IndexType indexType = IndexType::Uint32) const;
        void                                  draw(uint32_t vertexCount, uint32_t instanceCount = 1u, uint32_t firstVertex = 0u, uint32_t firstInstance = 0u) const noexcept;
        void                                  drawIndexed(uint32_t indexCount, uint32_t instanceCount = 1u, uint32_t firstIndex = 0u, int32_t vertexOffset = 0, uint32_t firstInstance = 0u) const noexcept;
    };

    class CommandPool {
        aru::graphics::CommandPool& basePool;

        public:
        explicit CommandPool(aru::graphics::CommandPool& target) noexcept;

        CommandPool(const CommandPool&) noexcept = default;
        CommandPool(CommandPool&&) noexcept      = default;

        [[nodiscard]] uint32_t                         id() const noexcept;
        [[nodiscard]] bool                             isValid() const noexcept;
        [[nodiscard]] uint32_t                         queueFamilyIndex() const noexcept;
        [[nodiscard]] aru::base::Result<void>          reset() const;
        [[nodiscard]] aru::base::Result<CommandBuffer> allocateCommandBuffer();
        [[nodiscard]] size_t                           commandBufferCount() const noexcept;
    };
}
```

### Kontrak & Validasi `CommandBuffer`

- `transitionSwapchainImage()` menggunakan **Synchronization2** (`Undefined → ColorAttachment` & `ColorAttachment → PresentSrc` serta fallback aman untuk kombinasi lain).
- **`transitionImage(image, oldLayout, newLayout)` *(Phase 5C, diperluas Phase 6B)*:** Transisi layout **Synchronization2** untuk `ImageHandle` generik (menolak handle tidak valid dengan `InvalidHandle` dan target `ImageLayout::Undefined` dengan `InvalidArgument`). Untuk image warna, memetakan `Undefined ↔ ColorAttachment`, `ShaderReadOnly ↔ ColorAttachment`, `Undefined → TransferDst`, `TransferDst → ShaderReadOnly`, dan fallback aman untuk kombinasi lain. Untuk image berformat depth (`isDepthFormat()`), memetakan transisi depth Sync2 (`Undefined → DepthStencilAttachment`, `DepthStencilAttachment → ShaderReadOnly`, `ShaderReadOnly → DepthStencilAttachment`) memakai stage `EarlyFragmentTests` / `LateFragmentTests` dan aspek depth/stencil sesuai format.
- **`beginRendering()` & `beginSwapchainRendering()` *(diperluas Phase 6B)*:**
  - Kedua fungsi memiliki **overload depth** yang menerima `(ImageHandle depthTarget, const DepthAttachmentDesc& depthAttachment)` untuk merender dengan depth (dan otomatis mengisi stencil attachment bila `isStencilFormat(depthFormat)` bernilai `true`).
  - **Urutan pemeriksaan error `beginRendering()`:** (1) `ErrorCode::InvalidHandle` bila `colorTarget` tidak valid/kedaluwarsa → (2) `ErrorCode::InvalidArgument` bila `colorTarget` tidak dibuat dengan `ImageUsageFlag::ColorAttachment` → (3) `ErrorCode::InvalidState` bila `colorTarget` tidak memiliki image view valid.
  - **Validasi `depthTarget` pada overload depth:** `InvalidHandle` bila handle invalid/kedaluwarsa, `InvalidArgument` bila bukan format depth, `InvalidArgument` bila tidak memiliki `ImageUsageFlag::DepthStencilAttachment`, `InvalidState` bila image view kosong, dan `InvalidArgument` bila extent depth tidak sama dengan extent color target.
- **`copyBuffer(srcBuffer, dstBuffer, region)`:**
  - Memvalidasi command buffer (`InvalidState`), keberadaan kedua handle buffer di `bufferPool` device induk (`InvalidHandle`), flag `BufferUsageFlag::TransferSrc` pada `srcBuffer` dan `BufferUsageFlag::TransferDst` pada `dstBuffer` (`InvalidArgument`), serta batas `srcOffset + region.size <= srcSize` dan `dstOffset + region.size <= dstSize` tanpa integer overflow (`OutOfRange`).
  - **`region.size == 0u`:** Diperiksa **setelah** validasi handle, flag `TransferSrc`/`TransferDst`, dan batas offset; bila lolos, mengembalikan `{}` sebagai *no-op* tanpa merekam perintah copy dan tanpa memicu error overlap.
  - **Validasi overlap (*same-buffer*):** Bila `region.size > 0u` dan `srcBuffer == dstBuffer`, rentang `[srcOffset, srcOffset + size)` dan `[dstOffset, dstOffset + size)` yang saling tumpang tindih (`srcOffset < dstEnd && dstOffset < srcEnd`) ditolak dengan **`ErrorCode::InvalidArgument`**.
- **`bufferBarrier(buffer, srcStage, dstStage)`:**
  - Memvalidasi command buffer (`InvalidState`) dan handle `buffer` (`InvalidHandle`).
  - Merekam *buffer memory barrier* **Synchronization2** atas seluruh rentang buffer (`offset = 0`, whole size, tanpa transfer ownership antar-queue family).
  - Access mask diturunkan dari `srcStage` (bit write untuk `AllCommands`, `Transfer`, `Host`, `ColorAttachmentOutput`) dan `dstStage` (bit read + write untuk stage yang sama, ditambah akses *shader read* untuk `PipelineStageFlag::VertexShader` dan `PipelineStageFlag::FragmentShader`).
- `beginSwapchainRendering()` / `endRendering()` menggunakan **Dynamic Rendering** (tanpa objek `RenderPass` / `Framebuffer` legacy).
- **`setViewport(viewport)` & `setScissor(scissor)`:** Merekam state dinamis *viewport* / *scissor* tunggal pada index `0` (mengabaikan panggilan secara aman bila command buffer tidak valid atau dispatch null).
- **`bindGraphicsPipeline(pipeline)`:** Memvalidasi command buffer (`InvalidState`) dan keberadaan `pipeline` di `pipelinePool` device induk (`InvalidHandle`), lalu mengikat pipeline grafis. Bila pipeline dibuat dengan `useBindlessTextures = true`, otomatis ikut mengikat descriptor set bindless global pada set `0`.
- **`pushConstants(pipeline, stages, offset, data)`:** Memvalidasi command buffer (`InvalidState`), handle `pipeline` (`InvalidHandle`), `stages` non-empty & valid (`InvalidArgument`), `data` tidak kosong serta `offset` & `data.size()` kelipatan **4 byte** (`InvalidArgument`), `offset + data.size() <= pipeline.maxPushConstantSize` (`OutOfRange`), dan seluruh bit `stages` sudah dideklarasikan pada `pushConstantRanges` pipeline (`InvalidArgument`).
- **`bindIndexBuffer(buffer, offset, indexType)`:** Memvalidasi command buffer (`InvalidState`), handle `buffer` (`InvalidHandle`), flag `BufferUsageFlag::Index` (`InvalidArgument`), tipe indeks `Uint16` (alignment 2 byte) atau `Uint32` (alignment 4 byte) (`InvalidArgument`), alignment `offset` (`InvalidArgument`), serta `offset < buffer.size` (`OutOfRange`).
- **`draw(vertexCount, instanceCount, firstVertex, firstInstance)` & `drawIndexed(indexCount, instanceCount, firstIndex, vertexOffset, firstInstance)`:** Merekam perintah draw non-indexed atau indexed (aman *no-op* bila command buffer tidak valid atau dispatch null).
- Ketika `CommandPoolDesc::queueFamilyIndex == aru::base::invalidIndex`, `createCommandPool()` memakai `adapterInfo.graphicsQueueFamily`; pada sistem multi-queue di mana `createDevice()` memilih family graphics berbeda untuk presentasi, teruskan `graphicsQueue.familyIndex()` secara eksplisit.

---

## 13. `aru.core:graphics.Queue`

Sumber: [engine/modules/core/graphics/queue.cppm](../../engine/modules/core/graphics/queue.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Sync`, `:graphics.Swapchain`, `:graphics.Command`

### Deklarasi Publik

```cpp
struct QueueSubmitDesc {
    std::span<const handle::CommandBuffer> commandBuffers{};
    std::span<const BinarySemaphoreOp>     waitBinarySemaphores{};
    std::span<const TimelineSemaphoreOp>   waitTimelineSemaphores{};
    std::span<const BinarySemaphoreOp>     signalBinarySemaphores{};
    std::span<const TimelineSemaphoreOp>   signalTimelineSemaphores{};
};

struct QueuePresentDesc {
    const handle::Swapchain*                 swapchain{};
    uint32_t                                 imageIndex{aru::base::invalidIndex};
    std::span<const handle::BinarySemaphore> waitSemaphores{};
};

namespace handle {
    class Queue {
        aru::graphics::Queue& baseQueue;

        public:
        explicit Queue(aru::graphics::Queue& target) noexcept;

        Queue(const Queue&) noexcept = default;
        Queue(Queue&&) noexcept      = default;

        [[nodiscard]] uint32_t                         familyIndex() const noexcept;
        [[nodiscard]] uint32_t                         queueIndex() const noexcept;
        [[nodiscard]] aru::base::Flags<QueueFlag>      flags() const noexcept;
        [[nodiscard]] bool                             isValid() const noexcept;
        [[nodiscard]] aru::base::Result<void>          submit(const QueueSubmitDesc& desc) const;
        [[nodiscard]] aru::base::Result<SwapchainStatus> present(const QueuePresentDesc& desc) const;
        [[nodiscard]] aru::base::Result<void>          waitIdle() const;
    };
}
```

### Kontrak & Error Code

- `isValid()` mengembalikan `true` bila `nativeHandle != nullptr` dan `ownerDeviceState != nullptr`.
- `submit(desc)` mengeksekusi submission **Synchronization2** (mendukung campuran wait/signal binary & timeline semaphore dalam satu panggilan; memvalidasi seluruh handle berasal dari `Device` yang sama).
- `present(desc)` mengembalikan `SwapchainStatus::Ok`, `Suboptimal`, atau `OutOfDate` (memvalidasi `swapchain != nullptr`, kepemilikan device sama, dan `imageIndex < swapchain->imageCount()`).
- `waitIdle()`: `InvalidState` jika `!isValid()` atau dispatch null; `GraphicsFailure` (dengan `nativeCode`) jika sinkronisasi queue backend gagal.
- `~Queue()` hanya mengosongkan pointer internal karena queue native dimiliki secara implisit oleh logical device induknya.

---

## 14. `aru.core:graphics.Device`

Sumber: [engine/modules/core/graphics/device.cppm](../../engine/modules/core/graphics/device.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp), [engine/sources/core/graphics/vulkan/buffer_vulkan.cpp](../../engine/sources/core/graphics/vulkan/buffer_vulkan.cpp), [engine/sources/core/graphics/vulkan/image_vulkan.cpp](../../engine/sources/core/graphics/vulkan/image_vulkan.cpp), [engine/sources/core/graphics/vulkan/shader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/shader_vulkan.cpp), [engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp](../../engine/sources/core/graphics/vulkan/pipeline_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:base.Pool`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Sync`, `:graphics.Swapchain`, `:graphics.Buffer`, `:graphics.Image`, `:graphics.Shader`, `:graphics.Pipeline`, `:graphics.Command`, `:graphics.Queue`

### Struct `DeviceDesc`

```cpp
struct DeviceDesc {
    uint32_t adapterIndex{0u};
    bool     enableApi14IfSupported{true};
    bool     requestDedicatedTransferQueue{true};
    bool     requestDedicatedComputeQueue{true};
};
```

### Data Class `Device` & `handle::Device`

```cpp
namespace handle {
    class Device {
        aru::graphics::Device& baseDevice;

        public:
        explicit Device(aru::graphics::Device& target) noexcept;

        Device(const Device&) noexcept = default;
        Device(Device&&) noexcept      = default;

        [[nodiscard]] uint32_t                             id() const noexcept;
        [[nodiscard]] const AdapterInfo&                   adapterInfo() const noexcept;
        [[nodiscard]] ApiVersion                           activeApiVersion() const noexcept;
        [[nodiscard]] aru::base::Flags<FeatureFlag>        enabledFeatures() const noexcept;
        [[nodiscard]] aru::base::Result<Queue>             graphicsQueue() const;
        [[nodiscard]] aru::base::Result<Queue>             presentQueue() const;
        [[nodiscard]] aru::base::Result<Queue>             computeQueue() const;
        [[nodiscard]] aru::base::Result<Queue>             transferQueue() const;
        [[nodiscard]] aru::base::Result<Swapchain>         createSwapchain(const handle::Surface& surface, const SwapchainDesc& desc = {});
        [[nodiscard]] bool                                 destroySwapchain(uint32_t swapchainId) noexcept;
        [[nodiscard]] aru::base::Result<CommandPool>       createCommandPool(const CommandPoolDesc& desc = {});
        [[nodiscard]] bool                                 destroyCommandPool(uint32_t poolId) noexcept;
        [[nodiscard]] aru::base::Result<BinarySemaphore>   createBinarySemaphore();
        [[nodiscard]] bool                                 destroyBinarySemaphore(uint32_t semaphoreId) noexcept;
        [[nodiscard]] aru::base::Result<TimelineSemaphore> createTimelineSemaphore(uint64_t initialValue = 0u);
        [[nodiscard]] bool                                 destroyTimelineSemaphore(uint32_t semaphoreId) noexcept;
        [[nodiscard]] aru::base::Result<BufferHandle>      createBuffer(const BufferDesc& desc);
        [[nodiscard]] bool                                 isBufferAlive(BufferHandle buffer) const noexcept;
        [[nodiscard]] aru::base::Result<BufferInfo>        bufferInfo(BufferHandle buffer) const;
        [[nodiscard]] aru::base::Result<void>              writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<void>              readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> outData) const;
        [[nodiscard]] bool                                 destroyBuffer(BufferHandle buffer) noexcept;
        [[nodiscard]] aru::base::Result<void>              deferDestroyBuffer(BufferHandle buffer, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
        size_t                                             collectDeferredDestructions() noexcept;
        [[nodiscard]] aru::base::Result<void>              uploadBufferData(BufferHandle dstBuffer, uint64_t dstOffset, std::span<const std::byte> data) const;
        [[nodiscard]] aru::base::Result<ImageHandle>       createImage(const ImageDesc& desc);
        [[nodiscard]] bool                                 isImageAlive(ImageHandle image) const noexcept;
        [[nodiscard]] aru::base::Result<ImageInfo>         imageInfo(ImageHandle image) const;
        [[nodiscard]] bool                                 destroyImage(ImageHandle image) noexcept;
        [[nodiscard]] aru::base::Result<void>              deferDestroyImage(ImageHandle image, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
        [[nodiscard]] aru::base::Result<void>              uploadImageData(ImageHandle dstImage, std::span<const std::byte> pixelData, ImageLayout finalLayout = ImageLayout::ShaderReadOnly) const;
        [[nodiscard]] size_t                               imageCount() const noexcept;
        [[nodiscard]] aru::base::Result<SamplerHandle>     createSampler(const SamplerDesc& desc = {});
        [[nodiscard]] bool                                 isSamplerAlive(SamplerHandle sampler) const noexcept;
        [[nodiscard]] bool                                 destroySampler(SamplerHandle sampler) noexcept;
        [[nodiscard]] size_t                               samplerCount() const noexcept;
        [[nodiscard]] aru::base::Result<uint32_t>          registerBindlessTexture(ImageHandle image, SamplerHandle sampler);
        [[nodiscard]] bool                                 unregisterBindlessTexture(uint32_t bindlessIndex) noexcept;
        [[nodiscard]] size_t                               bindlessTextureCount() const noexcept;
        [[nodiscard]] aru::base::Result<ShaderHandle>      createShader(const ShaderDesc& desc);
        [[nodiscard]] bool                                 isShaderAlive(ShaderHandle shader) const noexcept;
        [[nodiscard]] bool                                 destroyShader(ShaderHandle shader) noexcept;
        [[nodiscard]] aru::base::Result<PipelineHandle>    createGraphicsPipeline(const GraphicsPipelineDesc& desc);
        [[nodiscard]] bool                                 isPipelineAlive(PipelineHandle pipeline) const noexcept;
        [[nodiscard]] bool                                 destroyPipeline(PipelineHandle pipeline) noexcept;
        [[nodiscard]] aru::base::Result<void>              deferDestroyPipeline(PipelineHandle pipeline, const handle::TimelineSemaphore& timeline, uint64_t retireValue);
        [[nodiscard]] size_t                               swapchainCount() const noexcept;
        [[nodiscard]] size_t                               commandPoolCount() const noexcept;
        [[nodiscard]] size_t                               bufferCount() const noexcept;
        [[nodiscard]] size_t                               shaderCount() const noexcept;
        [[nodiscard]] size_t                               pipelineCount() const noexcept;
        [[nodiscard]] size_t                               pendingDestructionCount() const noexcept;
        [[nodiscard]] MemoryStats                          memoryStats() const noexcept;
        [[nodiscard]] aru::base::Result<void>              waitIdle() const;
    };
}
```

### Kontrak Buffer, Shader, Pipeline, Staging Upload, & Deferred Destruction

| Method pada `handle::Device` | Kode Error / Hasil | Keterangan |
| :--- | :--- | :--- |
| `createBuffer(const BufferDesc& desc)` | `InvalidState`, `InvalidArgument`, `OutOfMemory`, `GraphicsFailure` | Menolak `size == 0`, `usage.empty()`, bit `usage` tak dikenal (di luar `0xFF`), `GpuOnly` + `persistentlyMapped == true`, dan `DeviceAddress` jika fungsi query belum ter-resolve atau mengembalikan `0` |
| `isBufferAlive(BufferHandle buffer) const noexcept` | `bool` | `true` hanya bila slot aktif dan generasi cocok |
| `bufferInfo(BufferHandle buffer) const` | `InvalidHandle` | Mengembalikan salinan `BufferInfo` (`size`, `usage`, `memoryUsage`, `deviceAddress`, `hostVisible`) |
| `writeBuffer(BufferHandle buffer, uint64_t offset, std::span<const std::byte> data) const` | `InvalidState`, `InvalidHandle`, `NotSupported`, `OutOfRange`, `GraphicsFailure` | Mengembalikan **`NotSupported`** untuk buffer `GpuOnly` (tidak host-visible); `data.empty()` kembali `{}` setelah validasi; melakukan salin memori + flush alokasi |
| `readBuffer(BufferHandle buffer, uint64_t offset, std::span<std::byte> outData) const` | `InvalidState`, `InvalidHandle`, `NotSupported`, `OutOfRange`, `GraphicsFailure` | Mengembalikan **`NotSupported`** untuk buffer `GpuOnly` (tidak host-visible); `outData.empty()` kembali `{}` setelah validasi; melakukan invalidate alokasi + salin memori |
| `destroyBuffer(BufferHandle buffer) noexcept` | `bool` | Menghancurkan buffer & alokasi VMA secara langsung (pemanggil wajib memastikan tidak *in-flight* di GPU) lalu menaikkan generasi slot; `false` bila handle tidak aktif |
| `deferDestroyBuffer(BufferHandle buffer, const handle::TimelineSemaphore& timeline, uint64_t retireValue)` | `InvalidState`, `InvalidHandle`, `InvalidArgument` | Memvalidasi `timeline` valid dan berasal dari `Device` ini, memindahkan handle native/alokasi ke antrean `deferredBufferDestructions`, lalu **langsung** menonaktifkan `BufferHandle` (`isBufferAlive() == false`, `bufferCount()` berkurang, `pendingDestructionCount()` bertambah) |
| `createShader(const ShaderDesc& desc)` | `InvalidState`, `InvalidArgument`, `GraphicsFailure` | Memvalidasi `spirvWords` tidak kosong dan magic number SPIR-V `0x07230203u`, lalu menyimpan modul ke `shaderPool` |
| `isShaderAlive(ShaderHandle shader) const noexcept` | `bool` | `true` hanya bila slot aktif dan generasi cocok |
| `destroyShader(ShaderHandle shader) noexcept` | `bool` | Menghancurkan shader module native lalu menaikkan generasi slot; aman dipanggil segera setelah `createGraphicsPipeline()` selesai |
| `createGraphicsPipeline(const GraphicsPipelineDesc& desc)` | `InvalidState`, `InvalidHandle`, `InvalidArgument`, `NotSupported`, `OutOfRange`, `GraphicsFailure` | Membangun pipeline layout + *Dynamic Rendering* graphics pipeline (dynamic viewport/scissor, validasi `fillModeNonSolid` untuk `PolygonMode::Line`, validasi `PushConstantRange` 4-byte aligned & `maxPushConstantsSize`) lalu menyimpannya ke `pipelinePool` |
| `isPipelineAlive(PipelineHandle pipeline) const noexcept` | `bool` | `true` hanya bila slot aktif dan generasi cocok |
| `destroyPipeline(PipelineHandle pipeline) noexcept` | `bool` | Menghancurkan pipeline & pipeline layout native secara langsung (pemanggil wajib memastikan tidak *in-flight* di GPU) lalu menaikkan generasi slot |
| `deferDestroyPipeline(PipelineHandle pipeline, const handle::TimelineSemaphore& timeline, uint64_t retireValue)` | `InvalidState`, `InvalidHandle`, `InvalidArgument` | Memvalidasi `timeline` valid dan berasal dari `Device` ini, memindahkan handle pipeline & layout ke `deferredPipelineDestructions`, lalu **langsung** menonaktifkan `PipelineHandle` (`isPipelineAlive() == false`, `pipelineCount()` berkurang, `pendingDestructionCount()` bertambah) |
| `createImage(const ImageDesc& desc)` | `InvalidState`, `InvalidArgument`, `OutOfMemory`, `GraphicsFailure` | Membuat image 2D `device-local` via VMA untuk format warna RGBA8/BGRA8 maupun depth `D32Sfloat`/`D24UnormS8Uint`; validasi usage depth/warna ketat; image view hanya dibuat bila `usage` memuat flag *viewable* (`Sampled`, `Storage`, `ColorAttachment`, `DepthStencilAttachment`). Untuk `D24UnormS8Uint` dengan `Sampled | DepthStencilAttachment`, view saat ini depth-only |
| `isImageAlive(ImageHandle image) const noexcept` | `bool` | `true` hanya bila slot aktif dan generasi cocok |
| `imageInfo(ImageHandle image) const` | `InvalidHandle` | Mengembalikan salinan `ImageInfo` (`extent`, `format`, `usage`, `bytesPerPixel`) |
| `destroyImage(ImageHandle image) noexcept` | `bool` | Menghancurkan image view (jika ada) & alokasi VMA image secara langsung lalu menaikkan generasi slot |
| `deferDestroyImage(ImageHandle image, const handle::TimelineSemaphore& timeline, uint64_t retireValue)` | `InvalidState`, `InvalidHandle`, `InvalidArgument` | Memindahkan handle image/view/alokasi ke `deferredImageDestructions` dan langsung menonaktifkan `ImageHandle` |
| `uploadImageData(ImageHandle dstImage, std::span<const std::byte> pixelData, ImageLayout finalLayout = ImageLayout::ShaderReadOnly) const` | `InvalidState`, `InvalidHandle`, `InvalidArgument`, `NotFound`, `OutOfMemory`, `GraphicsFailure` | Menolak format depth/stencil (`InvalidArgument`); mensyaratkan `ImageUsageFlag::TransferDst`, `pixelData.size() == width * height * bytesPerPixel`, dan `finalLayout != Undefined`; menyalin lewat staging buffer + transisi `Undefined → TransferDst → finalLayout` lalu menunggu timeline internal |
| `imageCount() const noexcept` | `size_t` | Jumlah image aktif di dalam `imagePool` |
| `createSampler(const SamplerDesc& desc = {})` | `InvalidState`, `InvalidArgument`, `GraphicsFailure` | Membuat sampler 2D (`Nearest`/`Linear`, `ClampToEdge`/`Repeat`) dan menyimpannya ke `samplerPool` |
| `isSamplerAlive(SamplerHandle sampler) const noexcept` | `bool` | `true` hanya bila slot aktif dan generasi cocok |
| `destroySampler(SamplerHandle sampler) noexcept` | `bool` | Menghancurkan sampler native dan menaikkan generasi slot |
| `samplerCount() const noexcept` | `size_t` | Jumlah sampler aktif di dalam `samplerPool` |
| `registerBindlessTexture(ImageHandle image, SamplerHandle sampler)` | `InvalidState`, `InvalidHandle`, `InvalidArgument`, `OutOfMemory` | Mendaftarkan pasangan image (`Sampled` + image view valid) & sampler ke slot bindless `1..1023`; mengembalikan indeks slot |
| `unregisterBindlessTexture(uint32_t bindlessIndex) noexcept` | `bool` | Mengembalikan slot aktif (`!= invalidBindlessIndex`) ke daftar kosong (`false` bila tidak valid/sudah kosong) |
| `bindlessTextureCount() const noexcept` | `size_t` | Jumlah slot tekstur bindless yang sedang terpakai |
| `collectDeferredDestructions() noexcept` | `size_t` | **Terpadu** untuk **pipeline**, **image**, dan **buffer**: meng-query counter setiap `TimelineSemaphore` tertunda; resource yang `currentValue >= retireValue` dihancurkan lalu mengembalikan total jumlah resource yang dihancurkan. Jika semaphore terkait sudah dihancurkan lebih dulu (`destroyTimelineSemaphore()`), entri dianggap *retired* dan langsung dihancurkan |
| `uploadBufferData(BufferHandle dstBuffer, uint64_t dstOffset, std::span<const std::byte> data) const` | `InvalidState`, `InvalidHandle`, `InvalidArgument`, `OutOfRange`, `NotFound`, `OutOfMemory`, `GraphicsFailure` | Perhatikan urutan parameter: **`(dstBuffer, dstOffset, data)`**. Mensyaratkan `BufferUsageFlag::TransferDst` pada `dstBuffer`; `data.empty()` kembali `{}` lebih awal; mengalokasikan staging buffer sementara `CpuToGpu` (`TransferSrc`), menyalin + flush, membuat command pool transient + command buffer *one-time-submit* + timeline semaphore sementara pada `graphicsQueue`, menjalankan `cmdCopyBuffer` dari offset staging `0` ke `dstOffset`, submit + wait `infiniteTimeout`, lalu membersihkan seluruh resource sementara lewat guard RAII (termasuk `deviceWaitIdle` bila gagal setelah submit) |
| `bufferCount() const noexcept` | `size_t` | Jumlah buffer hidup di dalam `bufferPool` (tidak termasuk entri di antrean *deferred destruction*) |
| `shaderCount() const noexcept` | `size_t` | Jumlah shader module hidup di dalam `shaderPool` |
| `pipelineCount() const noexcept` | `size_t` | Jumlah pipeline hidup di dalam `pipelinePool` (tidak termasuk entri di antrean *deferred destruction*) |
| `pendingDestructionCount() const noexcept` | `size_t` | Total entri tertunda gabungan: `deferredBufferDestructions.size() + deferredImageDestructions.size() + deferredPipelineDestructions.size()` |
| `memoryStats() const noexcept` | `MemoryStats` | Mengagregasi statistik total alokator (`allocationCount`, `allocatedBytes`, `blockCount`, `blockBytes`); bernilai nol bila device/allocator belum siap |

> **Catatan `deferDestroyBuffer()` / `deferDestroyPipeline()`:** Pertahankan `TimelineSemaphore` tetap hidup sampai `collectDeferredDestructions()` selesai memensiunkan entri yang menunggunya (atau panggil `device.waitIdle()` terlebih dahulu). Memanggil `destroyTimelineSemaphore()` terlalu dini menyebabkan `collectDeferredDestructions()` menganggap resource tersebut sudah *retired* dan langsung menghancurkannya.

### Pembuatan & Penghancuran (pada `handle::Instance`)

| Method pada `handle::Instance` | Kode Error / Hasil | Keterangan |
| :--- | :--- | :--- |
| `createDevice(const DeviceDesc& desc, const Surface* presentSurface = nullptr)` | `InvalidState` | Instance atau fungsi dispatch device pada instance belum siap, atau handle physical device null |
| `createDevice(...)` | `OutOfRange` | `desc.adapterIndex` tidak cocok dengan adapter mana pun |
| `createDevice(...)` | `NotSupported` | Adapter gagal `meetsMinimumRequirements()`, tidak mendukung present ke `presentSurface`, atau kekurangan fitur wajib Vulkan 1.2/1.3 |
| `createDevice(...)` | `InvalidArgument` | `presentSurface != nullptr` tetapi tidak valid atau bukan milik `Instance` ini |
| `createDevice(...)` | `GraphicsFailure` | Pembuatan device native gagal (dengan `nativeCode`), fungsi dispatch device wajib tidak ter-resolve, atau inisialisasi alokator VMA gagal |
| `destroyDevice(uint32_t deviceId) noexcept` | `bool` | Menghapus `DeviceOwner` berdasarkan ID (`true` jika ditemukan, `false` jika tidak) |
| `deviceCount() const noexcept` | `size_t` | Jumlah `Device` aktif yang dimiliki `Instance` |

- `graphicsQueue()`, `presentQueue()`, `computeQueue()`, dan `transferQueue()` mengembalikan `ErrorCode::NotFound` jika slot tidak tersedia (khususnya `presentQueue()` mengembalikan `NotFound` bila `createDevice()` dipanggil dengan `presentSurface == nullptr`).
- `waitIdle()` mengembalikan `InvalidState` bila device/dispatch belum siap atau `GraphicsFailure` (dengan `nativeCode`) jika panggilan backend gagal.

---

## 15. `aru.core:graphics.Instance`

Sumber: [engine/modules/core/graphics/instance.cppm](../../engine/modules/core/graphics/instance.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/instance_vulkan.cpp](../../engine/sources/core/graphics/vulkan/instance_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:windowing.Window`, `:graphics.Types`, `:graphics.Loader`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Device`

### Enum `ValidationMode` & Struct `InstanceDesc`

```cpp
enum class ValidationMode : uint32_t {
    Auto     = 0,
    Enabled  = 1,
    Disabled = 2
};

struct InstanceDesc {
    std::string    applicationName{"Arunimesta"};
    ApiVersion     applicationVersion{0u, 1u, 0u};
    ValidationMode validation{ValidationMode::Auto};
    bool           requireValidation{false};
    bool           enableSurfaceExtensions{true};
    std::string    overrideLibraryPath{};
};
```

### Data Class `Instance`, Factory `createInstance()`, & `handle::Instance`

```cpp
namespace handle {
    class Instance;
}

class Instance;
using InstanceOwner = aru::base::Owner<Instance>;

[[nodiscard]] aru::base::Result<InstanceOwner> createInstance(const InstanceDesc& desc = {});

class Instance {
    LoaderOwner               loader{};
    void*                     nativeState{};
    ApiVersion                negotiatedApiVersion{};
    bool                      validationActive{false};
    uint32_t                  nextSurfaceId{1u};
    uint32_t                  nextDeviceId{1u};
    std::vector<AdapterOwner> adapters{};
    std::vector<SurfaceOwner> surfaces{};
    std::vector<DeviceOwner>  devices{};

    Instance(LoaderOwner loadedRuntime, void* state, ApiVersion apiVersion, bool isValidationActive) noexcept;

    [[nodiscard]] static aru::base::Result<InstanceOwner> create(const InstanceDesc& desc);

    friend struct InstanceInternal;
    friend class handle::Instance;
    friend aru::base::Result<InstanceOwner> createInstance(const InstanceDesc& desc);

    public:
    ~Instance() noexcept;

    Instance(const Instance&)            = delete;
    Instance& operator=(const Instance&) = delete;

    Instance(Instance&&) noexcept            = delete;
    Instance& operator=(Instance&&) noexcept = delete;
};

namespace handle {
    class Instance {
        aru::graphics::Instance& baseInstance;

        public:
        explicit Instance(aru::graphics::Instance& target) noexcept;

        Instance(const Instance&) noexcept = default;
        Instance(Instance&&) noexcept      = default;

        [[nodiscard]] ApiVersion                 apiVersion() const noexcept;
        [[nodiscard]] bool                       isValidationActive() const noexcept;
        [[nodiscard]] uint64_t                   validationErrorCount() const noexcept;
        [[nodiscard]] uint64_t                   validationWarningCount() const noexcept;
        [[nodiscard]] size_t                     adapterCount() const noexcept;
        [[nodiscard]] aru::base::Result<Adapter> adapter(size_t index) const;
        [[nodiscard]] aru::base::Result<Adapter> selectBestAdapter(AdapterPreference pref = AdapterPreference::HighPerformance, const Surface* optionalSurface = nullptr) const;
        [[nodiscard]] aru::base::Result<Surface> createSurface(const aru::windowing::NativeSurfaceHandle& windowSurface);
        [[nodiscard]] bool                       destroySurface(uint32_t surfaceId) noexcept;
        [[nodiscard]] aru::base::Result<Device>  createDevice(const DeviceDesc& desc, const Surface* presentSurface = nullptr);
        [[nodiscard]] bool                       destroyDevice(uint32_t deviceId) noexcept;
        [[nodiscard]] size_t                     surfaceCount() const noexcept;
        [[nodiscard]] size_t                     deviceCount() const noexcept;
    };
}
```

### Error Code `createInstance()`

| Kondisi | Kode Error (`aru::base::ErrorCode`) | Keterangan |
| :--- | :--- | :--- |
| Gagal memuat loader Vulkan | *Diteruskan dari `createLoader()`* | Termasuk `LibraryLoadFailed` / `NotSupported` / `GraphicsFailure` |
| State native loader null | `InvalidState` | Pengaman internal |
| Versi runtime Vulkan `< 1.3.0` | `NotSupported` | Menyertakan versi runtime yang terdeteksi |
| Ekstensi surface (`VK_KHR_surface` / `VK_KHR_win32_surface`) tidak tersedia saat `enableSurfaceExtensions == true` | `NotSupported` | Diperiksa sebelum pembuatan instance |
| Layer `VK_LAYER_KHRONOS_validation` atau ekstensi `VK_EXT_debug_utils` tidak tersedia saat `requireValidation == true` | `NotSupported` | Jika `requireValidation == false`, engine mencatat peringatan (`logWarn`) dan tetap lanjut |
| Gagal membuat instance, gagal me-resolve dispatch wajib, gagal membuat debug messenger (saat `requireValidation == true`), atau gagal enumerasi device fisik | `GraphicsFailure` | Menyertakan `nativeCode` bila berasal dari backend |
| Tidak ada GPU kompatibel Vulkan (`deviceCount == 0`) | `NotFound` | — |

Pada setiap jalur gagal setelah pembuatan state native, helper RAII internal (`InstanceStateGuard`) otomatis menghancurkan debug messenger, native instance, dan state native secara deterministik sebelum error dikembalikan.

---

## 16. Kontrak Arsitektural Penting

### 16.1 Isolasi Vulkan C Header & Pemuatan Dinamis (Cara A)
- Seluruh `#include <vulkan/vulkan.h>` hanya berada di header internal privat [vulkan_internal.hpp](../../engine/headers/core/graphics/vulkan/vulkan_internal.hpp), sedangkan `<vk_mem_alloc.h>` hanya di-`#include` di [vma_internal.hpp](../../engine/headers/core/graphics/vulkan/vma_internal.hpp) (diimplementasikan di [vma_impl.cpp](../../engine/sources/core/graphics/vulkan/vma_impl.cpp)). Keduanya hanya digunakan di Global Module Fragment unit implementasi `engine/sources/core/graphics/vulkan/*.cpp`.
- `#define VK_NO_PROTOTYPES`, `VMA_STATIC_VULKAN_FUNCTIONS 0`, dan `VMA_DYNAMIC_VULKAN_FUNCTIONS 0` selalu aktif sehingga tidak ada prototipe fungsi global statis maupun penautan ke `vulkan-1.lib`.
- Pada [engine/CMakeLists.txt](../../engine/CMakeLists.txt), target `aru_core` menautkan **`PRIVATE Vulkan::Headers`** (header-only) dari `find_package(Vulkan REQUIRED)` dan menyertakan direktori include VMA `v3.5.0` sebagai **`SYSTEM PRIVATE`**.
- Seluruh fungsi Vulkan global, instance, dan device dimuat secara dinamis saat runtime melalui `aru::windowing::DynLib` (`vulkan-1.dll` di Windows atau `libvulkan.so.1` di Linux), disimpan di tabel dispatch privat (`GlobalDispatch`, `InstanceDispatch`, `DeviceDispatch`), lalu fungsi-fungsi yang diperlukan diteruskan secara eksplisit ke `vmaCreateAllocator()` lewat `pVulkanFunctions`.
- Seluruh file `.cppm` bebas 100% dari simbol, header, dan tipe backend; `Instance`, `Device`, `Adapter`, `Queue`, dan `Loader` memakai `void*` opaque, `Surface` memakai `uint64_t`, `BufferRecord`/`PendingBufferDestroy` menyimpan `nativeBuffer` sebagai `uint64_t` serta `nativeAllocation`/`mappedPointer` sebagai `void*`, dan `ShaderRecord`/`PipelineRecord`/`PendingPipelineDestroy` menyimpan handle native shader/pipeline/layout sebagai `uint64_t`.

### 16.2 Baseline Vulkan 1.3 & Opt-in Vulkan 1.4
- **Negosiasi Versi Instance:** Jika runtime mendukung `1.4+`, `createInstance()` meminta API `1.4.0` dan `handle::Instance::apiVersion()` melaporkan `1.4.0`; bila hanya `1.3.x`, meminta dan melaporkan `1.3.0`. Runtime di bawah `1.3.0` ditolak (`NotSupported`).
- **Fitur Baseline Wajib (diverifikasi pada `AdapterInfo::meetsMinimumRequirements()` dan diaktifkan pada `createDevice()`):**
  - `DynamicRendering`
  - `Synchronization2`
  - `TimelineSemaphore`
  - `BufferDeviceAddress` (juga diaktifkan pada alokator VMA)
  - `DescriptorIndexing` (beserta aktivasi kondisional untuk sub-fitur yang dilaporkan didukung perangkat: *runtime descriptor array*, *partially bound*, *sampled image update after bind*, *non-uniform indexing*, dan *variable descriptor count*)
  - `Swapchain` (ekstensi device `VK_KHR_swapchain`)
- **Fitur Kondisional Tambahan (diaktifkan otomatis bila didukung adapter):**
  - **`shaderDemoteToHelperInvocation`** (fitur inti Vulkan 1.3) — diaktifkan secara kondisional apabila adapter melaporkannya didukung (diperlukan oleh instruksi `discard;` pada shader Slang seperti `ui.slang`).
  - **`shaderDrawParameters`** (fitur inti Vulkan 1.1) — diaktifkan secara kondisional apabila adapter melaporkannya didukung.
  - **`fillModeNonSolid`** (fitur inti Vulkan 1.0) — diaktifkan secara kondisional apabila adapter melaporkannya didukung; statusnya disimpan pada state internal device dan diperiksa oleh `createGraphicsPipeline()` saat pemanggil meminta `PolygonMode::Line` (`ErrorCode::NotSupported` jika tidak tersedia).
- **Opt-in Vulkan 1.4 pada Device:**
  - Aktif hanya jika `DeviceDesc::enableApi14IfSupported == true`, `adapter.apiVersion.isAtLeast(1u, 4u)`, **dan** `instance.negotiatedApiVersion.isAtLeast(1u, 4u)`.
  - Bila aktif, `FeatureFlag::Api14` diset pada `enabledFeatures()` dan `activeApiVersion()` menjadi `1.4.<adapterPatch>`. Bila tidak (mis. `enableApi14IfSupported == false`), `FeatureFlag::Api14` tidak diset dan `activeApiVersion()` berada pada `1.3.x` (atau `1.3.0` jika adapter `1.4+`).
  - Phase 3A–4B **tidak** melakukan aktivasi spekulatif struct fitur Vulkan 1.4 (`Vulkan14Features`); rantai fitur device berhenti pada struct fitur Vulkan 1.3.

### 16.3 Kebijakan `ValidationMode` & Penghitung Atomik
- **`ValidationMode::Auto`** *(default)*: aktif jika `ARU_DEBUG == 1` (konfigurasi `Debug`), nonaktif jika `ARU_DEBUG == 0` (konfigurasi `Release`).
- **`ValidationMode::Enabled`**: selalu mencoba mengaktifkan `VK_LAYER_KHRONOS_validation` dan `VK_EXT_debug_utils`.
- **`ValidationMode::Disabled`**: tidak pernah mengaktifkan validation layer.
- **`requireValidation`:** bila `false`, ketiadaan layer/ekstensi atau kegagalan membuat debug messenger hanya memicu `logWarn("Graphics", ...)` dan `isValidationActive()` bernilai `false`. Bila `true`, kegagalan tersebut mengembalikan `Error`.
- **Debug Messenger & Penghitung Atomik:** Callback menangkap severity `WARNING` dan `ERROR` untuk tipe pesan `GENERAL`, `VALIDATION`, dan `PERFORMANCE`, lalu meneruskannya ke `aru::base::logMessage(..., "VulkanValidation", ...)`. `validationErrorCount()` dan `validationWarningCount()` membaca penghitung `std::atomic<uint64_t>` dengan `std::memory_order_relaxed` sehingga aman dipanggil lintas thread. Messenger juga dipasang selama fase pembuatan dan penghancuran instance.

### 16.4 Hierarki Parent-Owned & Urutan Destruksi Deterministik
Seluruh tipe hierarki inti Phase 3A–5C adalah *pinned data class* (`aru::base::PinnedDataClass<T>` terverifikasi `static_assert` di [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp)) dan non-polimorfik (`!std::is_polymorphic_v<T>`):

- `Instance` memiliki `LoaderOwner`, `std::vector<AdapterOwner>`, `std::vector<SurfaceOwner>`, dan `std::vector<DeviceOwner>`.
- `Device` memiliki `commandPools` (yang memiliki `commandBuffers`), `swapchains` (yang memiliki per-image `presentSemaphores`), `timelineSemaphores`, `binarySemaphores`, `deferredPipelineDestructions`, `pipelinePool`, `shaderPool`, `deferredImageDestructions`, `imagePool`, `samplerPool`, state slot bindless (`activeBindlessSlots`, `freeBindlessSlots`), `deferredBufferDestructions`, `bufferPool`, dan `queues`.
- **Urutan destruksi `~Device()` (sesuai `device_vulkan.cpp`):**
  1. `deviceWaitIdle` pada device native (mengabaikan nilai balik secara aman karena `noexcept`).
  2. `commandPools.pop_back()`, `swapchains.pop_back()`, `timelineSemaphores.pop_back()`, dan `binarySemaphores.pop_back()` secara berurutan hingga masing-masing kosong.
  3. Menghancurkan secara paksa `deferredPipelineDestructions`, `pipelinePool`, lalu `shaderPool` (pipeline & layout dihancurkan sebelum shader module).
  4. Menghancurkan secara paksa `deferredImageDestructions`, `imagePool` (view lalu `vmaDestroyImage`), `samplerPool`, lalu **descriptor pool & descriptor set layout bindless** (`bindlessPool` → `bindlessSetLayout`), serta mengosongkan `activeBindlessSlots` dan `freeBindlessSlots`.
  5. Menghancurkan secara paksa `deferredBufferDestructions` dan `bufferPool` (`vmaDestroyBuffer`), lalu memanggil `vmaDestroyAllocator` dan mengosongkan `state->allocatorHandle`.
  6. `queues.pop_back()` hingga kosong, menghancurkan device native (`destroyDevice`), mengosongkan `state->ownerDevicePtr`, lalu `delete state` dan `nativeState = nullptr`.
- **Catatan destruksi eksplisit:** `destroySwapchain()`, `destroyCommandPool()`, `destroyBinarySemaphore()`, `destroyTimelineSemaphore()`, `destroyBuffer()`, `destroyImage()`, `destroySampler()`, dan `destroyPipeline()` **tidak** memanggil `waitIdle()` internal — pemanggil wajib menunggu timeline atau memanggil `device.waitIdle()` terlebih dahulu sebelum menghancurkan resource yang masih *in-flight* (atau gunakan `deferDestroyBuffer()` / `deferDestroyImage()` / `deferDestroyPipeline()` + `collectDeferredDestructions()`).
- **Urutan destruksi `~Instance()`:**
  1. `devices.pop_back()` satu per satu hingga kosong (menjalankan `~Device()`).
  2. `surfaces.pop_back()` satu per satu hingga kosong (menghancurkan surface native).
  3. `adapters.pop_back()` satu per satu hingga kosong.
  4. Menghancurkan debug messenger (jika aktif).
  5. Menghancurkan instance native.
  6. Menghapus state native instance (`delete`).
  7. `loader.reset()` (menghapus state native loader lalu melepas `vulkan-1.dll` / `libvulkan.so.1`).
- **Urutan lintas layer (WAJIB):** `InstanceOwner` harus dihancurkan **sebelum** `Window` / `ContextOwner` (misalnya dengan meletakkan objek graphics di dalam blok scope `{ ... }` atau memanggil `instanceOwner.reset()` sebelum `contextOwner.reset()`).

### 16.5 Deduplikasi Queue Family & Berbagi `QueueOwner`
- Saat `createDevice()` dijalankan, engine menentukan empat kandidat family: `graphics`, `present` (hanya bila `presentSurface != nullptr`), `compute`, dan `transfer`.
- Daftar family dideduplikasi dengan `addUniqueFamily()` sehingga satu queue family hanya diminta satu kali (`queueCount = 1u`, prioritas `1.0f`) ke driver Vulkan.
- `registerFamilyQueue()` memastikan setiap family unik hanya memiliki satu `QueueOwner` di `Device::queues`. Jika `graphicsFamily == presentFamily` (atau family lain jatuh ke indeks yang sama), `graphicsQueue()` dan `presentQueue()` mengembalikan `handle::Queue` yang merujuk ke **`QueueOwner` yang sama**, dengan flag `QueueFlag::Present` ikut diset pada `Queue` tersebut.

---

## 17. Contoh Ringkas Penggunaan

### 17.1 Loop *Clear Screen* (2 Frames-in-Flight)

Contoh singkat ini memperlihatkan pola sinkronisasi Phase 3B (bebas exception, bebas `virtual`, bebas simbol backend). Implementasi lengkap interaktif & `--smoke` tersedia di [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp) dan pengujian otomatis di [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp):

```cpp
// Di dalam blok scope setelah context, window, instance, surface, device,
// graphicsQueue, presentQueue, swapchain, frameTimeline, acquireSemaphores[2],
// commandPools[2], dan commandBuffers[2] selesai dibuat:
constexpr uint32_t maxFramesInFlight = 2u;
std::array<uint64_t, maxFramesInFlight> slotValues{0u, 0u};
uint64_t nextValue = 1u;
uint32_t slot      = 0u;
bool     recreate  = false;

while (!window.shouldClose()) {
    context.pollEvents();
    const win::WindowExtent winExtent = window.extent();
    if (window.isMinimized() || winExtent.width == 0u || winExtent.height == 0u) {
        continue;
    }

    if (recreate || winExtent.width != swapchain.extent().width || winExtent.height != swapchain.extent().height) {
        const gfx::SwapchainDesc nextDesc{.desiredExtent = gfx::Extent2D{winExtent.width, winExtent.height}};
        if (const auto res = swapchain.recreate(nextDesc); !res.has_value()) {
            break;
        }
        recreate = false;
    }

    if (slotValues[slot] > 0u) {
        static_cast<void>(frameTimeline.wait(slotValues[slot]));
    }

    auto acquired = swapchain.acquireNextImage(acquireSemaphores[slot]);
    if (!acquired.has_value()) {
        break;
    }
    if (acquired.value().status == gfx::SwapchainStatus::OutOfDate) {
        recreate = true;
        continue;
    }

    const uint32_t imageIndex = acquired.value().imageIndex;
    auto renderDone = swapchain.renderFinishedSemaphore(imageIndex);
    if (!renderDone.has_value()) {
        break;
    }

    static_cast<void>(commandPools[slot].reset());
    static_cast<void>(commandBuffers[slot].begin());
    static_cast<void>(commandBuffers[slot].transitionSwapchainImage(swapchain, imageIndex, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment));
    static_cast<void>(commandBuffers[slot].beginSwapchainRendering(swapchain, imageIndex, gfx::ColorAttachmentDesc{.clearColor = gfx::ClearColor{0.1f, 0.2f, 0.35f, 1.0f}}));
    commandBuffers[slot].endRendering();
    static_cast<void>(commandBuffers[slot].transitionSwapchainImage(swapchain, imageIndex, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc));
    static_cast<void>(commandBuffers[slot].end());

    const gfx::handle::CommandBuffer   cmdList[] = {commandBuffers[slot]};
    const gfx::BinarySemaphoreOp       waitBin[] = {{acquireSemaphores[slot], gfx::PipelineStageFlag::ColorAttachmentOutput}};
    const gfx::BinarySemaphoreOp       sigBin[]  = {{renderDone.value(), gfx::PipelineStageFlag::AllCommands}};
    const gfx::TimelineSemaphoreOp     sigTime[] = {{frameTimeline, nextValue, gfx::PipelineStageFlag::AllCommands}};

    const gfx::QueueSubmitDesc submitDesc{
        .commandBuffers           = cmdList,
        .waitBinarySemaphores     = waitBin,
        .signalBinarySemaphores   = sigBin,
        .signalTimelineSemaphores = sigTime
    };
    if (const auto res = graphicsQueue.submit(submitDesc); !res.has_value()) {
        break;
    }

    const gfx::handle::BinarySemaphore presentWait[] = {renderDone.value()};
    const gfx::QueuePresentDesc presentDesc{
        .swapchain      = &swapchain,
        .imageIndex     = imageIndex,
        .waitSemaphores = presentWait
    };
    if (const auto res = presentQueue.present(presentDesc); !res.has_value()) {
        break;
    }
    else if (res.value() == gfx::SwapchainStatus::OutOfDate || res.value() == gfx::SwapchainStatus::Suboptimal) {
        recreate = true;
    }

    if (acquired.value().status == gfx::SwapchainStatus::Suboptimal) {
        recreate = true;
    }

    slotValues[slot] = nextValue++;
    slot             = (slot + 1u) % maxFramesInFlight;
}

static_cast<void>(device.waitIdle());
```

### 17.2 Buffer GPU, Staging Upload, & *Deferred Destruction* (Phase 4A)

Contoh ringkas ini memperlihatkan pembuatan buffer `GpuOnly` dengan alamat device, staging upload, validasi read-only error, dan *deferred destruction* via `TimelineSemaphore` (bebas exception, bebas `virtual`, bebas simbol backend):

```cpp
namespace base = aru::base;
namespace gfx  = aru::graphics;

const gfx::BufferDesc gpuDesc{
    .size        = 256u,
    .usage       = gfx::BufferUsageFlag::Vertex | (gfx::BufferUsageFlag::TransferDst | base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::DeviceAddress}),
    .memoryUsage = gfx::MemoryUsage::GpuOnly
};

auto gpuBufResult = device.createBuffer(gpuDesc);
if (!gpuBufResult.has_value()) {
    return;
}
const gfx::BufferHandle gpuBuffer = gpuBufResult.value();

std::array<uint32_t, 64> words{};
for (size_t i = 0u; i < words.size(); ++i) {
    words[i] = static_cast<uint32_t>(i * 3u + 7u);
}

if (const auto upload = device.uploadBufferData(gpuBuffer, 0u, std::as_bytes(std::span{words})); !upload.has_value()) {
    base::logError("Demo", "uploadBufferData failed: {}", upload.error().format());
}

if (const auto info = device.bufferInfo(gpuBuffer); info.has_value()) {
    base::logInfo("Demo", "Buffer size={} bytes, deviceAddress=0x{:X}", info.value().size, info.value().deviceAddress);
}

// Menjadwalkan penghancuran buffer setelah timeline mencapai retireValue.
const uint64_t retireValue = 1u;
if (const auto deferred = device.deferDestroyBuffer(gpuBuffer, frameTimeline, retireValue); deferred.has_value()) {
    // Handle langsung kedaluwarsa (isBufferAlive == false); native resource dibersihkan saat timeline selesai.
    static_cast<void>(frameTimeline.signal(retireValue));
    const size_t collected = device.collectDeferredDestructions();
    const gfx::MemoryStats stats = device.memoryStats();
    base::logInfo("Demo", "Collected={} buffer(s), activeAllocations={}", collected, stats.allocationCount);
}
```

Contoh lengkap *staging upload*, *copyBuffer*, *bufferBarrier*, *readback round-trip*, dan *deferred destruction* tersedia di [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp) dan [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp).

### 17.3 *First Triangle* (Phase 4B)

Contoh ringkas berikut memperlihatkan alur Phase 4B (bebas exception, bebas `virtual`, bebas simbol backend): membuat shader dari SPIR-V, membangun graphics pipeline, langsung menghancurkan shader module, lalu merekam `setViewport()`, `setScissor()`, `bindGraphicsPipeline()`, `pushConstants()`, dan `draw(3u)`.

```cpp
namespace base = aru::base;
namespace gfx  = aru::graphics;

struct PushData {
    uint64_t vertexBufferAddress{0u};
    float    time{0.0f};
    float    aspectRatio{1.0f};
};

// Setelah spirvWords (hasil kompilasi triangle.slang) dan vertexBufferAddress tersedia:
const auto shaderResult = device.createShader(gfx::ShaderDesc{.spirvWords = std::span{spirvWords}});
if (!shaderResult.has_value()) {
    return;
}
const gfx::ShaderHandle shader = shaderResult.value();

const std::array<gfx::Format, 1>            colorFormats{swapchain.format()};
const std::array<gfx::PushConstantRange, 1> pushRanges{
    gfx::PushConstantRange{
        .stages = gfx::ShaderStageFlag::Vertex,
        .offset = 0u,
        .size   = static_cast<uint32_t>(sizeof(PushData))
    }
};

const gfx::GraphicsPipelineDesc pipelineDesc{
    .vertexStage            = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Vertex, .entryPoint = "vsMain"},
    .fragmentStage          = gfx::ShaderStageDesc{.shader = shader, .stage = gfx::ShaderStageFlag::Fragment, .entryPoint = "fsMain"},
    .colorAttachmentFormats = std::span{colorFormats},
    .depthAttachmentFormat  = gfx::Format::Unknown,
    .pushConstantRanges     = std::span{pushRanges},
    .topology               = gfx::PrimitiveTopology::TriangleList,
    .polygonMode            = gfx::PolygonMode::Fill,
    .cullMode               = gfx::CullMode::None,
    .frontFace              = gfx::FrontFace::CounterClockwise,
    .blendMode              = gfx::BlendMode::Opaque
};

const auto pipelineResult = device.createGraphicsPipeline(pipelineDesc);
// Shader module dapat langsung dihancurkan setelah pipeline berhasil dikompilasi.
static_cast<void>(device.destroyShader(shader));
if (!pipelineResult.has_value()) {
    return;
}
const gfx::PipelineHandle pipeline = pipelineResult.value();

// Di dalam blok Dynamic Rendering (beginSwapchainRendering ... endRendering):
const gfx::Extent2D extent = swapchain.extent();
const float         aspect = (extent.height > 0u) ? (static_cast<float>(extent.width) / static_cast<float>(extent.height)) : 1.0f;

cmd.setViewport(gfx::Viewport{
    .x        = 0.0f,
    .y        = 0.0f,
    .width    = static_cast<float>(extent.width),
    .height   = static_cast<float>(extent.height),
    .minDepth = 0.0f,
    .maxDepth = 1.0f
});
cmd.setScissor(gfx::Rect2D{.x = 0, .y = 0, .width = extent.width, .height = extent.height});

if (cmd.bindGraphicsPipeline(pipeline).has_value()) {
    const PushData pushData{
        .vertexBufferAddress = vertexBufferAddress,
        .time                = elapsedSeconds,
        .aspectRatio         = aspect
    };
    if (cmd.pushConstants(pipeline, gfx::ShaderStageFlag::Vertex, 0u, std::as_bytes(std::span{&pushData, 1u})).has_value()) {
        cmd.draw(3u);
    }
}
cmd.endRendering();
```

### 17.4 Status Verifikasi Phase 4B–6B

- **CTest `aru_core_graphics_tests`:** **15/15 lulus** (termasuk `graphics.Shader and Pipeline lifecycle`, `graphics.First Triangle draw and indexed draw`, `graphics.Image, Sampler, and Bindless Offscreen Rendering`, dan `graphics.Depth attachment, image transitions, and pipeline state` pada [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp)).
- **Sandbox `--smoke`:** Menjalankan **7 frame segitiga teranimasi** (5 frame → `swapchain.recreate()` eksplisit + pembaruan format pipeline → 2 frame → `device.waitIdle()`), memverifikasi `pipelineCount() == 0`, `shaderCount() == 0`, `bufferCount() == 0`, `memoryStats().allocationCount == 0`, serta **0 Vulkan validation errors** dan **0 warnings** (lihat [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp)).
- **Editor `--smoke`:** Menjalankan **14 frame** 2-pass (`dimension=3D`, `font=TTF`, `hasIconTexture=true`, `spriteCountTarget=1024`, `totalDrawCalls=7`, `wireframeSupported=true`) lintas mode `Creator`/`Builder`/`Systems` + toggle `3D | 2D` + Undo/Redo `Grid3DPass`/`Sprite2DPass` + 1× `swapchain.recreate()`, exit `0`, **0 Vulkan validation errors/warnings**, **0 leaks** (lihat [Referensi API Editor](editor.md)).

---

## 18. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, *hybrid ownership*, Zero Exceptions / Zero Virtualism, & aturan kerja
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*` & `NativeSurfaceHandle`
- [Referensi API Renderer](renderer.md) — Dokumentasi lengkap `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`)
- [Referensi API Editor](editor.md) — Dokumentasi lengkap `aru.editor` & `apps/editor` (`aru_editor.exe`)
- [Panduan Build](../building.md) — Prasyarat Vulkan SDK (`Vulkan::Headers`), `slangc`, integrasi VMA `v3.5.0`, target `aru_core_graphics_tests`, & mode `--smoke`
- [Arsitektur Besar](../architecture.md) — Desain 5-layer & pemetaan Vulkan 1.3/1.4
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, isolasi `.cppm`, & anatomi file
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 3A–6B & rencana Phase 7
