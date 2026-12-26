# Referensi API Graphics — `aru.core:graphics.*` (Phase 3A)

Dokumen ini adalah referensi API resmi untuk seluruh partisi Layer 3 (*Vulkan 1.3/1.4 Bootstrap*) tahap **Phase 3A** pada primary module **`aru.core`** (partisi `:graphics.*`). Seluruh deklarasi, tipe, konstanta, enum, struct, nilai default, dan signature di bawah mengacu langsung pada implementasi aktual Phase 3A.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:graphics.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::graphics`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `uint64_t`, `int32_t`, `int64_t`, `float`, `size_t`) tanpa alias pendek Rust-style.
> - **Zero Exceptions & Zero Virtualism:** Tidak ada `throw`/`try`/`catch`, `virtual`, vtable, RTTI (`dynamic_cast`), maupun `std::function`. Kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).
> - **Isolasi Backend Penuh:** Seluruh file `.cppm` bebas dari header, tipe, maupun penamaan simbol OS/Vulkan (`<vulkan/vulkan.h>`, `<windows.h>`, prefiks tipe/fungsi backend, maupun handle OS). Handle native disimpan secara opaque sebagai `void*` (atau `uint64_t` untuk handle *surface* agar aman pada arsitektur 32/64-bit).

> **Cakupan Phase 3A vs Phase 3B:** Dokumen ini mencakup tujuh partisi bootstrap Phase 3A (`Types`, `Loader`, `Surface`, `Adapter`, `Queue`, `Device`, `Instance`). Partisi presentasi & rendering (`Swapchain`, `Command`, `Sync`) dijadwalkan pada **Phase 3B** (lihat [Roadmap](../roadmap.md)).

---

## 1. Ringkasan Modul & Pemetaan File

### Partisi `aru.core:graphics.*`

Seluruh tujuh partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), yang pada gilirannya diekspor ulang oleh facade publik [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:graphics.Types` | `aru::graphics` | [types.cppm](../../engine/modules/core/graphics/types.cppm) | — (*interface-only*) | `ApiVersion`, `AdapterType`, `adapterTypeName()`, `AdapterPreference`, `QueueFlag`, `FeatureFlag`, `Format`, `PresentMode`, `ImageUsageFlag`, `ClearColor`, `Extent2D`, `QueueFamilyInfo` |
| `aru.core:graphics.Loader` | `aru::graphics` | [loader.cppm](../../engine/modules/core/graphics/loader.cppm) | [loader_vulkan.cpp](../../engine/sources/core/graphics/vulkan/loader_vulkan.cpp) | `Loader`, `LoaderOwner`, `createLoader()`, `handle::Loader` |
| `aru.core:graphics.Surface` | `aru::graphics` | [surface.cppm](../../engine/modules/core/graphics/surface.cppm) | [surface_vulkan.cpp](../../engine/sources/core/graphics/vulkan/surface_vulkan.cpp) | `Surface`, `SurfaceOwner`, `handle::Surface`, serta `createSurface()`, `destroySurface()`, `surfaceCount()` pada `handle::Instance` |
| `aru.core:graphics.Adapter` | `aru::graphics` | [adapter.cppm](../../engine/modules/core/graphics/adapter.cppm) | [adapter_vulkan.cpp](../../engine/sources/core/graphics/vulkan/adapter_vulkan.cpp) | `AdapterInfo`, `Adapter`, `AdapterOwner`, `handle::Adapter`, serta `adapterCount()`, `adapter()`, `selectBestAdapter()` pada `handle::Instance` |
| `aru.core:graphics.Queue` | `aru::graphics` | [queue.cppm](../../engine/modules/core/graphics/queue.cppm) | [queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp) | `Queue`, `QueueOwner`, `handle::Queue` |
| `aru.core:graphics.Device` | `aru::graphics` | [device.cppm](../../engine/modules/core/graphics/device.cppm) | [device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp) | `DeviceDesc`, `Device`, `DeviceOwner`, `handle::Device`, serta `createDevice()`, `destroyDevice()`, `deviceCount()` pada `handle::Instance` |
| `aru.core:graphics.Instance` | `aru::graphics` | [instance.cppm](../../engine/modules/core/graphics/instance.cppm) | [instance_vulkan.cpp](../../engine/sources/core/graphics/vulkan/instance_vulkan.cpp) | `ValidationMode`, `InstanceDesc`, `Instance`, `InstanceOwner`, `createInstance()`, `handle::Instance` |

Header internal privat khusus backend Vulkan (hanya di-`#include` pada Global Module Fragment di `vulkan/*.cpp`, **tidak** diekspor ke modul mana pun):
- [engine/sources/core/graphics/vulkan/vulkan_internal.hpp](../../engine/sources/core/graphics/vulkan/vulkan_internal.hpp) — mendefinisikan `VK_NO_PROTOTYPES` (serta `WIN32_LEAN_AND_MEAN`, `NOMINMAX`, `<windows.h>`, dan `VK_USE_PLATFORM_WIN32_KHR` di Windows), meng-`#include <vulkan/vulkan.h>`, mendeklarasikan tabel dispatch internal (`GlobalDispatch`, `InstanceDispatch`, `DeviceDispatch`), state native opaque (`LoaderNativeState`, `InstanceNativeState`, `DeviceNativeState`), serta helper pemuat simbol (`loadGlobalProc`, `loadInstanceProc`, `loadDeviceProc`), konversi handle surface 64-bit, decoding versi API, dan pemetaan nama status error backend.

### Grafik Impor Internal

Seluruh grafik impor antar-interface `.cppm` bersifat asiklik (DAG murni):

```mermaid
flowchart LR
    BaseTypes[":base.Types"]
    BaseOwner[":base.Owner"]
    BaseError[":base.Error"]
    BaseFlags[":base.Flags"]
    WinDynLib[":windowing.DynLib"]
    WinWindow[":windowing.Window"]

    GfxTypes[":graphics.Types"]
    GfxLoader[":graphics.Loader"]
    GfxSurface[":graphics.Surface"]
    GfxAdapter[":graphics.Adapter"]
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

    GfxAdapter --> BaseTypes
    GfxAdapter --> BaseOwner
    GfxAdapter --> BaseFlags
    GfxAdapter --> GfxTypes
    GfxAdapter --> GfxSurface

    GfxQueue --> BaseOwner
    GfxQueue --> BaseError
    GfxQueue --> BaseFlags
    GfxQueue --> GfxTypes

    GfxDevice --> BaseTypes
    GfxDevice --> BaseOwner
    GfxDevice --> BaseError
    GfxDevice --> BaseFlags
    GfxDevice --> GfxTypes
    GfxDevice --> GfxAdapter
    GfxDevice --> GfxQueue

    GfxInstance --> BaseTypes
    GfxInstance --> BaseOwner
    GfxInstance --> BaseError
    GfxInstance --> BaseFlags
    GfxInstance --> WinWindow
    GfxInstance --> GfxTypes
    GfxInstance --> GfxLoader
    GfxInstance --> GfxSurface
    GfxInstance --> GfxAdapter
    GfxInstance --> GfxDevice
```

Unit implementasi `.cpp` memakai `module aru.core;` dan meng-import partisi yang dibutuhkan:
- `loader_vulkan.cpp` → `:base.Owner`, `:base.Error`, `:windowing.DynLib`, `:graphics.Types`, `:graphics.Loader`
- `surface_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:windowing.Window`, `:graphics.Surface`, `:graphics.Instance`
- `adapter_vulkan.cpp` → `:base.Types`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Instance`
- `queue_vulkan.cpp` → `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Queue`
- `device_vulkan.cpp` → `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Surface`, `:graphics.Adapter`, `:graphics.Queue`, `:graphics.Device`, `:graphics.Instance`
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

### Enum & Value Types (Siap untuk Phase 3B)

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

`Format`, `PresentMode`, `ImageUsageFlag`/`ImageUsageFlagBits`, `ClearColor`, dan `Extent2D` sudah disiapkan di `:graphics.Types` untuk dipakai oleh `Swapchain` dan `Command` pada Phase 3B.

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

## 6. `aru.core:graphics.Queue`

Sumber: [engine/modules/core/graphics/queue.cppm](../../engine/modules/core/graphics/queue.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/queue_vulkan.cpp](../../engine/sources/core/graphics/vulkan/queue_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`

### Deklarasi Publik

```cpp
namespace handle {
    class Queue;
    class Device;
}

class Device;

class Queue {
    void*                       nativeHandle{};
    void*                       ownerDeviceState{};
    uint32_t                    familyIndex{0u};
    uint32_t                    queueIndex{0u};
    aru::base::Flags<QueueFlag> flags{};

    Queue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags) noexcept;

    friend struct QueueInternal;
    friend class handle::Queue;
    friend class handle::Device;
    friend class Device;

    public:
    ~Queue() noexcept;

    Queue(const Queue&)            = delete;
    Queue& operator=(const Queue&) = delete;

    Queue(Queue&&) noexcept            = delete;
    Queue& operator=(Queue&&) noexcept = delete;
};

using QueueOwner = aru::base::Owner<Queue>;

namespace handle {
    class Queue {
        aru::graphics::Queue& baseQueue;

        public:
        explicit Queue(aru::graphics::Queue& target) noexcept;

        Queue(const Queue&) noexcept = default;
        Queue(Queue&&) noexcept      = default;

        [[nodiscard]] uint32_t                    familyIndex() const noexcept;
        [[nodiscard]] uint32_t                    queueIndex() const noexcept;
        [[nodiscard]] aru::base::Flags<QueueFlag> flags() const noexcept;
        [[nodiscard]] bool                        isValid() const noexcept;
        [[nodiscard]] aru::base::Result<void>     waitIdle() const;
    };
}
```

### Kontrak & Error Code

- `isValid()` mengembalikan `true` bila `nativeHandle != nullptr` dan `ownerDeviceState != nullptr`.
- `waitIdle()`:
  - `InvalidState` jika `!isValid()` atau entry dispatch `waitIdle` pada device bernilai null.
  - `GraphicsFailure` (dengan `nativeCode`) jika sinkronisasi queue backend gagal.
- `~Queue()` hanya mengosongkan pointer internal karena queue native dimiliki secara implisit oleh logical device induknya dan dihancurkan bersama device tersebut.

---

## 7. `aru.core:graphics.Device`

Sumber: [engine/modules/core/graphics/device.cppm](../../engine/modules/core/graphics/device.cppm) · Implementasi: [engine/sources/core/graphics/vulkan/device_vulkan.cpp](../../engine/sources/core/graphics/vulkan/device_vulkan.cpp) · Namespace: `aru::graphics` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:graphics.Types`, `:graphics.Adapter`, `:graphics.Queue`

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
    class Device;
    class Instance;
}

class Instance;

class Device {
    uint32_t                      id{0u};
    void*                         nativeState{};
    AdapterInfo                   adapterInfo{};
    ApiVersion                    activeApiVersion{};
    aru::base::Flags<FeatureFlag> enabledFeatures{};
    std::vector<QueueOwner>       queues{};
    uint32_t                      graphicsQueueIndex{aru::base::invalidIndex};
    uint32_t                      presentQueueIndex{aru::base::invalidIndex};
    uint32_t                      computeQueueIndex{aru::base::invalidIndex};
    uint32_t                      transferQueueIndex{aru::base::invalidIndex};

    Device(uint32_t deviceId, void* state, AdapterInfo info, ApiVersion apiVersion, aru::base::Flags<FeatureFlag> features) noexcept;

    [[nodiscard]] static QueueOwner createQueue(void* rawHandle, void* deviceState, uint32_t queueFamilyIndex, uint32_t indexInFamily, aru::base::Flags<QueueFlag> queueFlags);

    friend struct DeviceInternal;
    friend class handle::Device;
    friend class handle::Instance;
    friend class Instance;

    public:
    ~Device() noexcept;

    Device(const Device&)            = delete;
    Device& operator=(const Device&) = delete;

    Device(Device&&) noexcept            = delete;
    Device& operator=(Device&&) noexcept = delete;
};

using DeviceOwner = aru::base::Owner<Device>;

namespace handle {
    class Device {
        aru::graphics::Device& baseDevice;

        public:
        explicit Device(aru::graphics::Device& target) noexcept;

        Device(const Device&) noexcept = default;
        Device(Device&&) noexcept      = default;

        [[nodiscard]] uint32_t                      id() const noexcept;
        [[nodiscard]] const AdapterInfo&            adapterInfo() const noexcept;
        [[nodiscard]] ApiVersion                    activeApiVersion() const noexcept;
        [[nodiscard]] aru::base::Flags<FeatureFlag> enabledFeatures() const noexcept;
        [[nodiscard]] aru::base::Result<Queue>      graphicsQueue() const;
        [[nodiscard]] aru::base::Result<Queue>      presentQueue() const;
        [[nodiscard]] aru::base::Result<Queue>      computeQueue() const;
        [[nodiscard]] aru::base::Result<Queue>      transferQueue() const;
        [[nodiscard]] aru::base::Result<void>       waitIdle() const;
    };
}
```

### Pembuatan & Penghancuran (pada `handle::Instance`)

| Method pada `handle::Instance` | Kode Error / Hasil | Keterangan |
| :--- | :--- | :--- |
| `createDevice(const DeviceDesc& desc, const Surface* presentSurface = nullptr)` | `InvalidState` | Instance atau fungsi dispatch device pada instance belum siap, atau handle physical device null |
| `createDevice(...)` | `OutOfRange` | `desc.adapterIndex` tidak cocok dengan adapter mana pun |
| `createDevice(...)` | `NotSupported` | Adapter gagal `meetsMinimumRequirements()`, tidak mendukung present ke `presentSurface`, atau kekurangan fitur wajib Vulkan 1.2/1.3 |
| `createDevice(...)` | `InvalidArgument` | `presentSurface != nullptr` tetapi tidak valid atau bukan milik `Instance` ini |
| `createDevice(...)` | `GraphicsFailure` | Pembuatan device native gagal (dengan `nativeCode`) atau fungsi dispatch device wajib tidak ter-resolve |
| `destroyDevice(uint32_t deviceId) noexcept` | `bool` | Menghapus `DeviceOwner` berdasarkan ID (`true` jika ditemukan, `false` jika tidak) |
| `deviceCount() const noexcept` | `size_t` | Jumlah `Device` aktif yang dimiliki `Instance` |

- `graphicsQueue()`, `presentQueue()`, `computeQueue()`, dan `transferQueue()` mengembalikan `ErrorCode::NotFound` jika slot tidak tersedia (khususnya `presentQueue()` mengembalikan `NotFound` bila `createDevice()` dipanggil dengan `presentSurface == nullptr`).
- `waitIdle()` mengembalikan `InvalidState` bila device/dispatch belum siap atau `GraphicsFailure` (dengan `nativeCode`) jika panggilan backend gagal.

---

## 8. `aru.core:graphics.Instance`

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

## 9. Kontrak Arsitektural Penting

### 9.1 Isolasi Vulkan C Header & Pemuatan Dinamis (Cara A)
- Seluruh `#include <vulkan/vulkan.h>` hanya berada di header internal privat [vulkan_internal.hpp](../../engine/sources/core/graphics/vulkan/vulkan_internal.hpp), yang **hanya** di-include di Global Module Fragment unit implementasi `engine/sources/core/graphics/vulkan/*.cpp`.
- `#define VK_NO_PROTOTYPES` selalu diaktifkan sehingga tidak ada deklarasi prototipe fungsi global statis yang menuntut `vulkan-1.lib`.
- Pada [engine/CMakeLists.txt](../../engine/CMakeLists.txt), target `aru_core` menautkan **`PRIVATE Vulkan::Headers`** (header-only) dari `find_package(Vulkan REQUIRED)`. Tidak ada pustaka link `vulkan-1.lib` yang ditautkan.
- Seluruh fungsi Vulkan global, instance, dan device dimuat secara dinamis saat runtime melalui `aru::windowing::DynLib` (`vulkan-1.dll` di Windows atau `libvulkan.so.1` di Linux) dan disimpan di tabel dispatch privat (`GlobalDispatch`, `InstanceDispatch`, `DeviceDispatch`).
- Seluruh file `.cppm` bebas 100% dari simbol, header, dan tipe backend; `Instance`, `Device`, `Adapter`, `Queue`, dan `Loader` memakai `void*` opaque, sedangkan `Surface` memakai `uint64_t`.

### 9.2 Baseline Vulkan 1.3 & Opt-in Vulkan 1.4
- **Negosiasi Versi Instance:** Jika runtime mendukung `1.4+`, `createInstance()` meminta API `1.4.0` dan `handle::Instance::apiVersion()` melaporkan `1.4.0`; bila hanya `1.3.x`, meminta dan melaporkan `1.3.0`. Runtime di bawah `1.3.0` ditolak (`NotSupported`).
- **Fitur Baseline Wajib (diverifikasi pada `AdapterInfo::meetsMinimumRequirements()` dan diaktifkan pada `createDevice()`):**
  - `DynamicRendering`
  - `Synchronization2`
  - `TimelineSemaphore`
  - `BufferDeviceAddress`
  - `DescriptorIndexing` (beserta aktivasi kondisional untuk sub-fitur yang dilaporkan didukung perangkat: *runtime descriptor array*, *partially bound*, *sampled image update after bind*, *non-uniform indexing*, dan *variable descriptor count*)
  - `Swapchain` (ekstensi device `VK_KHR_swapchain`)
- **Opt-in Vulkan 1.4 pada Device:**
  - Aktif hanya jika `DeviceDesc::enableApi14IfSupported == true`, `adapter.apiVersion.isAtLeast(1u, 4u)`, **dan** `instance.negotiatedApiVersion.isAtLeast(1u, 4u)`.
  - Bila aktif, `FeatureFlag::Api14` diset pada `enabledFeatures()` dan `activeApiVersion()` menjadi `1.4.<adapterPatch>`. Bila tidak (mis. `enableApi14IfSupported == false`), `FeatureFlag::Api14` tidak diset dan `activeApiVersion()` berada pada `1.3.x` (atau `1.3.0` jika adapter `1.4+`).
  - Phase 3A **tidak** melakukan aktivasi spekulatif struct fitur Vulkan 1.4 (`Vulkan14Features`); rantai fitur device berhenti pada struct fitur Vulkan 1.3.

### 9.3 Kebijakan `ValidationMode` & Penghitung Atomik
- **`ValidationMode::Auto`** *(default)*: aktif jika `ARU_DEBUG == 1` (konfigurasi `Debug`), nonaktif jika `ARU_DEBUG == 0` (konfigurasi `Release`).
- **`ValidationMode::Enabled`**: selalu mencoba mengaktifkan `VK_LAYER_KHRONOS_validation` dan `VK_EXT_debug_utils`.
- **`ValidationMode::Disabled`**: tidak pernah mengaktifkan validation layer.
- **`requireValidation`:** bila `false`, ketiadaan layer/ekstensi atau kegagalan membuat debug messenger hanya memicu `logWarn("Graphics", ...)` dan `isValidationActive()` bernilai `false`. Bila `true`, kegagalan tersebut mengembalikan `Error`.
- **Debug Messenger & Penghitung Atomik:** Callback menangkap severity `WARNING` dan `ERROR` untuk tipe pesan `GENERAL`, `VALIDATION`, dan `PERFORMANCE`, lalu meneruskannya ke `aru::base::logMessage(..., "VulkanValidation", ...)`. `validationErrorCount()` dan `validationWarningCount()` membaca penghitung `std::atomic<uint64_t>` dengan `std::memory_order_relaxed` sehingga aman dipanggil lintas thread. Messenger juga dipasang selama fase pembuatan dan penghancuran instance.

### 9.4 Hierarki Parent-Owned & Urutan Destruksi Deterministik
Seluruh tipe Phase 3A adalah *pinned data class* (`aru::base::PinnedDataClass<T>` terverifikasi `static_assert` di [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp)) dan non-polimorfik (`!std::is_polymorphic_v<T>`):

- `Instance` memiliki `LoaderOwner`, `std::vector<AdapterOwner>`, `std::vector<SurfaceOwner>`, dan `std::vector<DeviceOwner>`.
- `Device` memiliki `std::vector<QueueOwner>`.
- **Urutan destruksi `~Device()`:**
  1. `waitIdle()` pada device native (mengabaikan nilai balik secara aman karena `noexcept`).
  2. `queues.pop_back()` satu per satu hingga kosong.
  3. Menghancurkan device native.
  4. Menghapus state native device (`delete`).
- **Urutan destruksi `~Instance()`:**
  1. `devices.pop_back()` satu per satu hingga kosong (menjalankan `~Device()`).
  2. `surfaces.pop_back()` satu per satu hingga kosong (menghancurkan surface native).
  3. `adapters.pop_back()` satu per satu hingga kosong.
  4. Menghancurkan debug messenger (jika aktif).
  5. Menghancurkan instance native.
  6. Menghapus state native instance (`delete`).
  7. `loader.reset()` (menghapus state native loader lalu melepas `vulkan-1.dll` / `libvulkan.so.1`).
- **Urutan lintas layer (WAJIB):** `InstanceOwner` harus dihancurkan **sebelum** `Window` / `ContextOwner` (misalnya dengan meletakkan objek graphics di dalam blok scope `{ ... }` atau memanggil `instanceOwner.reset()` sebelum `contextOwner.reset()`).

### 9.5 Deduplikasi Queue Family & Berbagi `QueueOwner`
- Saat `createDevice()` dijalankan, engine menentukan empat kandidat family: `graphics`, `present` (hanya bila `presentSurface != nullptr`), `compute`, dan `transfer`.
- Daftar family dideduplikasi dengan `addUniqueFamily()` sehingga satu queue family hanya diminta satu kali (`queueCount = 1u`, prioritas `1.0f`) ke driver Vulkan.
- `registerFamilyQueue()` memastikan setiap family unik hanya memiliki satu `QueueOwner` di `Device::queues`. Jika `graphicsFamily == presentFamily` (atau family lain jatuh ke indeks yang sama), `graphicsQueue()` dan `presentQueue()` mengembalikan `handle::Queue` yang merujuk ke **`QueueOwner` yang sama**, dengan flag `QueueFlag::Present` ikut diset pada `Queue` tersebut.

---

## 10. Contoh Penggunaan C++23

Contoh berikut mengikuti [docs/coding-style.md](../coding-style.md) dan pola alias pada [apps/sandbox/main.cpp](../../apps/sandbox/main.cpp):

```cpp
#include <cstdint>

import aru;

int main() {
    namespace base = aru::base;
    namespace win  = aru::windowing;
    namespace gfx  = aru::graphics;

    auto contextResult = win::createContext();
    if (!contextResult.has_value()) {
        base::logError("Demo", "Failed to create context: {}", contextResult.error().format());
        return 1;
    }

    win::handle::Context context{*contextResult.value()};

    const win::WindowDesc windowDesc{
        .title  = "Arunimesta Phase 3A Demo",
        .extent = win::WindowExtent{.width = 640u, .height = 360u},
        .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
    };

    auto windowResult = context.createWindow(windowDesc);
    if (!windowResult.has_value()) {
        base::logError("Demo", "Failed to create window: {}", windowResult.error().format());
        return 1;
    }

    win::handle::Window window = windowResult.value();

    // Inner scope memastikan seluruh objek graphics dihancurkan sebelum Window dan Context.
    {
        const gfx::InstanceDesc instanceDesc{
            .applicationName = "Arunimesta Phase 3A Demo",
            .validation      = gfx::ValidationMode::Auto
        };
        auto instanceResult = gfx::createInstance(instanceDesc);
        if (!instanceResult.has_value()) {
            base::logError("Demo", "Failed to create instance: {}", instanceResult.error().format());
            return 1;
        }

        gfx::handle::Instance instance{*instanceResult.value()};

        auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
        if (!surfaceResult.has_value()) {
            base::logError("Demo", "Failed to create surface: {}", surfaceResult.error().format());
            return 1;
        }

        gfx::handle::Surface surface = surfaceResult.value();

        auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
        if (!adapterResult.has_value()) {
            base::logError("Demo", "Failed to select adapter: {}", adapterResult.error().format());
            return 1;
        }

        const gfx::AdapterInfo& info = adapterResult.value().info();
        base::logInfo("Demo", "Selected '{}' ({}, api={})", info.name, gfx::adapterTypeName(info.type), info.apiVersion.format());

        const gfx::DeviceDesc deviceDesc{
            .adapterIndex           = info.adapterIndex,
            .enableApi14IfSupported = true
        };
        auto deviceResult = instance.createDevice(deviceDesc, &surface);
        if (!deviceResult.has_value()) {
            base::logError("Demo", "Failed to create device: {}", deviceResult.error().format());
            return 1;
        }

        gfx::handle::Device device = deviceResult.value();

        auto gfxQueue = device.graphicsQueue();
        if (gfxQueue.has_value()) {
            if (const auto waitResult = gfxQueue.value().waitIdle(); !waitResult.has_value()) {
                base::logError("Demo", "Graphics queue waitIdle failed: {}", waitResult.error().format());
                return 1;
            }
        }

        if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
            base::logError("Demo", "Device waitIdle failed: {}", waitResult.error().format());
            return 1;
        }

        if (instance.validationErrorCount() > 0u) {
            base::logError("Demo", "Validation errors detected: {}", instance.validationErrorCount());
            return 1;
        }
    }

    const bool destroyed = context.destroyWindow(window.id());
    base::logInfo("Demo", "Exited cleanly (windowDestroyed={})", destroyed);
    return 0;
}
```

Contoh lengkap yang dikompilasi dan diuji pada repositori tersedia di [apps/sandbox/main.cpp](../../apps/sandbox/main.cpp) dan [tests/core_graphics_tests.cpp](../../tests/core_graphics_tests.cpp).

---

## 11. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, *hybrid ownership*, Zero Exceptions / Zero Virtualism, & aturan kerja
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*` & `NativeSurfaceHandle`
- [Panduan Build](../building.md) — Prasyarat Vulkan SDK (`Vulkan::Headers`), target `aru_core_graphics_tests`, & mode `aru_sandbox.exe --smoke`
- [Arsitektur Besar](../architecture.md) — Desain 5-layer & pemetaan Vulkan 1.3/1.4
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, isolasi `.cppm`, & anatomi file
- [Roadmap Phase 0–7](../roadmap.md) — Status Phase 3A & rencana Phase 3B
