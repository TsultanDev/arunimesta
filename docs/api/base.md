# Referensi API Base — `aru.core:base.*`

Dokumen ini adalah referensi API resmi untuk seluruh partisi fondasi Layer 1 pada primary module **`aru.core`** (partisi `:base.*`) dan facade publik **`aru`**. Seluruh deklarasi, tipe, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual **C++26 GCC** pasca-refaktor `Handle<T>`.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:base.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::base`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `int64_t`, `size_t`, dll.) tanpa alias pendek Rust-style.
> - Penamaan: `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (variabel, konstanta modul, parameter, member privat, & field struct publik).
> - Tidak ada C++ exceptions (`-fno-exceptions`) maupun RTTI (`-fno-rtti`); kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Facade

| Modul | File Interface (`.cppm`) | Keterangan |
| :--- | :--- | :--- |
| `aru.core` | [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) | Primary module inti; me-re-export `:base.*` (`Types`, `Handle`, `Error`, `Flags`, `Log`, `Pool`), `:math.*` (`Types`, `Vec`, `Rect`, `Mat`, `Quat`), `:windowing.*` (`Event`, `Input`, `DynLib`, `Window`, `Context`), dan 14 partisi `:graphics.*` (`Types`, `Loader`, `Surface`, `Adapter`, `Sync`, `Swapchain`, `Buffer`, `Image`, `Shader`, `Pipeline`, `Command`, `Queue`, `Device`, `Instance`) |
| `aru` | [engine/modules/aru.cppm](../../engine/modules/aru.cppm) | Facade publik runtime engine; me-re-export **`aru.core`**, **`aru.renderer`**, dan **`aru.engine`** (tidak mengekspor modul tooling opsional `aru.ui` maupun `aru.editor`) |

### Partisi `aru.core:base.*`

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:base.Types` | `aru::base` | [types.cppm](../../engine/modules/core/base/types.cppm) | — (*interface-only*) | `invalid_index`, `invalid_generation`, `Platform`, `currentPlatform()`, `platformName()` |
| `aru.core:base.Handle` | `aru::base` | [handle.cppm](../../engine/modules/core/base/handle.cppm) | — (*template/interface-only*) | `Handle<T>`, `PinnedObject<T>`, `adoptHandle()` |
| `aru.core:base.Error` | `aru::base` | [error.cppm](../../engine/modules/core/base/error.cppm) | [error.cpp](../../engine/sources/core/base/error.cpp) | `ErrorCode`, `errorCodeName()`, `Error`, `Result<T>`, `makeUnexpected()` |
| `aru.core:base.Flags` | `aru::base` | [flags.cppm](../../engine/modules/core/base/flags.cppm) | — (*template/interface-only*) | `Uint32Enum`, helper raw `*FlagBits`, `Flags<Enum>` |
| `aru.core:base.Log` | `aru::base` | [log.cppm](../../engine/modules/core/base/log.cppm) | [log.cpp](../../engine/sources/core/base/log.cpp) | `LogLevel`, `logLevelName()`, `setLogLevel()`, `getLogLevel()`, `logMessage()`, `log*()` |
| `aru.core:base.Pool` | `aru::base` | [pool.cppm](../../engine/modules/core/base/pool.cppm) | — (*template/interface-only*) | `GenerationalHandle<Tag>`, `ResourcePool<Data, Tag>` |

> **Perubahan dari Versi Sebelumnya:** Partisi `aru.core:base.Owner` (`owner.cppm`), alias `Owner<T>`, fungsi `adoptOwner()`, concept `PinnedDataClass<T>`, serta konstanta `invalidIndex` / `invalidGeneration` **telah dihapus** dan digantikan oleh `aru.core:base.Handle` (`handle.cppm`), `Handle<T>`, `adoptHandle()`, `PinnedObject<T>`, `invalid_index`, dan `invalid_generation`.

### Grafik Impor Internal

- `:base.Types`, `:base.Handle`, `:base.Error`, `:base.Flags`, dan `:base.Log` hanya bergantung pada Standard Library C++26.
- `:base.Pool` meng-import `:base.Types` dan `:base.Error`.

### Cara Mengimpor

Aplikasi dan unit uji eksternal cukup menautkan target CMake `aru` dan mengimpor facade:

```cpp
import aru;
```

Target internal atau konsumen yang hanya membutuhkan modul inti dapat menautkan `aru_core` dan memakai:

```cpp
import aru.core;
```

---

## 2. `aru.core:base.Types`

Sumber: [engine/modules/core/base/types.cppm](../../engine/modules/core/base/types.cppm) · Namespace: `aru::base`

### Konstanta

```cpp
inline constexpr auto invalid_index      = std::numeric_limits<uint32_t>::max();
inline constexpr auto invalid_generation = uint32_t{0u};
```

### Enum `Platform`

```cpp
enum class Platform : uint32_t {
    Unknown = 0,
    Windows = 1,
    Linux   = 2
};
```

### Fungsi Utilitas

```cpp
[[nodiscard]] consteval Platform currentPlatform() noexcept;
[[nodiscard]] constexpr std::string_view platformName(Platform platform) noexcept;
```

| Simbol | Perilaku |
| :--- | :--- |
| `currentPlatform()` | Evaluasi *compile-time* (`consteval`): mengembalikan `Platform::Windows` jika `_WIN32` terdefinisi, `Platform::Linux` jika `__linux__` terdefinisi, selain itu `Platform::Unknown`. |
| `platformName(platform)` | Mengembalikan `"Windows"`, `"Linux"`, atau `"Unknown"` (termasuk nilai *fallback* `default`). |

---

## 3. `aru.core:base.Handle`

Sumber: [engine/modules/core/base/handle.cppm](../../engine/modules/core/base/handle.cppm) · Namespace: `aru::base`

Partisi ini mendukung kategori kepemilikan **Hierarki Inti** (satu `class T` tunggal *pinned* + kepemilikan RAII caller via `Handle<T>`).

### Deklarasi Publik

```cpp
template <typename T>
using Handle = std::unique_ptr<T>;

template <typename T>
concept PinnedObject = (!std::is_copy_constructible_v<T>)
    && (!std::is_copy_assignable_v<T>)
    && (!std::is_move_constructible_v<T>)
    && (!std::is_move_assignable_v<T>);

template <typename T>
[[nodiscard]] Handle<T> adoptHandle(T* raw) noexcept {
    return Handle<T>(raw);
}
```

### Kontrak Penting & Keamanan

- **`Handle<T>` untuk *pinned object* Hierarki Inti:** Alias `std::unique_ptr<T>` ini menjadi pemegang kepemilikan RAII caller untuk objek berumur panjang dan sensitif alamat memori (`Context`, `Window`, `DynLib`, `Loader`, `Instance`, `Surface`, `Device`, `Swapchain`, `CommandPool`, `CommandBuffer`, `BinarySemaphore`, `TimelineSemaphore`, `SpriteBatch`, `Renderer3D`). Jangan gunakan `Handle<T>` untuk resource GPU dinamis (`Buffer`, `Image`, `Sampler`, `Shader`, `Pipeline`) — gunakan `ResourcePool` + `GenerationalHandle`.
- **`PinnedObject<T>`:** Concept ini memastikan sebuah `class T` benar-benar *pinned* (seluruh copy & move constructor/assignment bernilai `= delete("...")`). Verifikasi dengan `static_assert(PinnedObject<T>);`.
- **Mengapa `adoptHandle(T*)` diperlukan:** `std::make_unique<T>(...)` tidak dapat memanggil konstruktor `private` milik `class T` walaupun fungsi pembuat berada di dalam class Factory yang dideklarasikan `friend`. Factory mengonstruksi objek dengan `new T(...)` lalu langsung menyerahkan kepemilikan ke `Handle<T>` melalui `aru::base::adoptHandle(new T(...))`.
- **Batasan pemakaian:** `adoptHandle(raw)` hanya melakukan `return Handle<T>(raw);` tanpa validasi ganda. Jangan meneruskan pointer yang sudah dimiliki smart pointer lain atau bukan hasil alokasi `new`.

---

## 4. `aru.core:base.Error`

Sumber: [engine/modules/core/base/error.cppm](../../engine/modules/core/base/error.cppm) · Implementasi: [engine/sources/core/base/error.cpp](../../engine/sources/core/base/error.cpp) · Namespace: `aru::base`

### Enum `ErrorCode`

```cpp
enum class ErrorCode : uint32_t {
    None               = 0,
    Unknown            = 1,
    InvalidArgument    = 2,
    OutOfRange         = 3,
    NotFound           = 4,
    AlreadyExists      = 5,
    OutOfMemory        = 6,
    InvalidHandle      = 7,
    InvalidState       = 8,
    NotSupported       = 9,
    PlatformFailure    = 10,
    LibraryLoadFailed  = 11,
    GraphicsFailure    = 12,
    SwapchainOutOfDate = 13,
    IoFailure          = 14
};
```

### Struct `Error`

```cpp
struct Error {
    ErrorCode              code{ErrorCode::Unknown};
    std::string            message{};
    std::optional<int64_t> native_code{std::nullopt};

    [[nodiscard]] static Error make(ErrorCode code, std::string message, std::optional<int64_t> native_code = std::nullopt);
    [[nodiscard]] std::string  format() const;
};
```

### Alias & Helper

```cpp
[[nodiscard]] std::string_view errorCodeName(ErrorCode code) noexcept;

template <typename T>
using Result = std::expected<T, Error>;

[[nodiscard]] std::unexpected<Error> makeUnexpected(ErrorCode code, std::string message, std::optional<int64_t> native_code = std::nullopt);
```

### Kontrak Penting

- **`errorCodeName(code)`:** Mengembalikan nama string persis sesuai nama enumerator (mis. `"InvalidHandle"`, `"SwapchainOutOfDate"`). Nilai di luar daftar jatuh ke `"Unknown"`.
- **`Error::format()`:**
  - Tanpa `native_code`: `"[<ErrorCodeName>] <message>"` (contoh: `"[NotFound] Shader missing"`).
  - Dengan `native_code`: `"[<ErrorCodeName>] <message> (native=<native_code>)"`.
- **`native_code`:** Bertipe `std::optional<int64_t>` agar cukup lebar untuk kode error OS maupun status error backend grafis tanpa pemotongan bit.
- **`Result<T>` & `makeUnexpected(...)`:** `makeUnexpected(...)` membangun `std::unexpected<Error>` lewat `Error::make(...)` dengan `std::move(message)` sehingga praktis langsung dikembalikan dari fungsi bertipe `Result<T>` (`[[nodiscard]]`).

---

## 5. `aru.core:base.Flags`

Sumber: [engine/modules/core/base/flags.cppm](../../engine/modules/core/base/flags.cppm) · Namespace: `aru::base`

### Concept & Helper Raw `*FlagBits`

```cpp
template <typename Enum>
concept Uint32Enum = std::is_enum_v<Enum> && std::same_as<std::underlying_type_t<Enum>, uint32_t>;

template <Uint32Enum Enum>
[[nodiscard]] constexpr uint32_t toFlagBits(Enum value) noexcept;

template <Uint32Enum Enum>
[[nodiscard]] constexpr bool hasFlag(uint32_t bits, Enum flag) noexcept;

[[nodiscard]] constexpr bool hasAllFlags(uint32_t bits, uint32_t required_bits) noexcept;
[[nodiscard]] constexpr bool hasAnyFlag(uint32_t bits, uint32_t mask_bits) noexcept;
```

### Class Template `Flags<Enum>`

```cpp
template <Uint32Enum Enum>
class Flags {
    uint32_t mask{0u};

    public:
    constexpr Flags() noexcept = default;
    constexpr Flags(Enum flag) noexcept;
    constexpr explicit Flags(uint32_t raw_bits) noexcept;

    [[nodiscard]] constexpr uint32_t bits() const noexcept;
    [[nodiscard]] constexpr bool     empty() const noexcept;

    [[nodiscard]] constexpr explicit operator bool() const noexcept;

    [[nodiscard]] constexpr bool has(Enum flag) const noexcept;
    [[nodiscard]] constexpr bool hasAll(Flags required) const noexcept;
    [[nodiscard]] constexpr bool hasAny(Flags query) const noexcept;

    constexpr Flags& set(Enum flag) noexcept;
    constexpr Flags& clear(Enum flag) noexcept;

    [[nodiscard]] constexpr Flags operator|(Flags rhs) const noexcept;
    [[nodiscard]] constexpr Flags operator&(Flags rhs) const noexcept;
    [[nodiscard]] constexpr Flags operator^(Flags rhs) const noexcept;
    [[nodiscard]] constexpr Flags operator~() const noexcept;

    constexpr Flags& operator|=(Flags rhs) noexcept;
    constexpr Flags& operator&=(Flags rhs) noexcept;
    constexpr Flags& operator^=(Flags rhs) noexcept;

    [[nodiscard]] constexpr bool operator==(const Flags&) const noexcept = default;

    friend constexpr Flags operator|(Enum lhs, Flags rhs) noexcept;
    friend constexpr Flags operator&(Enum lhs, Flags rhs) noexcept;
    friend constexpr Flags operator^(Enum lhs, Flags rhs) noexcept;
};
```

### Kontrak Penting & Keamanan

- **Zero-overhead:** `Flags<Enum>` hanya menyimpan satu anggota `uint32_t mask{0u}`, sehingga `sizeof(Flags<Enum>) == sizeof(uint32_t)`.
- **Operator bitwise dengan LHS `Enum` (bebas isu ADL lintas namespace):**
  - `Flags<Enum>` menyediakan konstruktor implisit `Flags(Enum flag)` sehingga ekspresi dengan RHS `Enum` (mis. `flags | MyFlag::Read`) otomatis terkonversi.
  - Operator `|`, `&`, dan `^` dengan LHS `Enum` didefinisikan sebagai *hidden friend* di dalam `Flags<Enum>`.
  - Operasi `Enum | Enum` **sengaja tidak didefinisikan** sebagai operator bebas. Gunakan `toFlagBits(a) | toFlagBits(b)` atau bungkus salah satunya menjadi `Flags<Enum>{a} | b` / `a | Flags<Enum>{b}`.
- **Perilaku nilai bit `0` (`None`):** `hasFlag(bits, flag)` mengembalikan `true` jika `flag == 0u`; `hasAllFlags(bits, 0u)` mengembalikan `true`; `hasAnyFlag(bits, 0u)` mengembalikan `false`.

---

## 6. `aru.core:base.Log`

Sumber: [engine/modules/core/base/log.cppm](../../engine/modules/core/base/log.cppm) · Implementasi: [engine/sources/core/base/log.cpp](../../engine/sources/core/base/log.cpp) · Namespace: `aru::base`

### Enum `LogLevel`

```cpp
enum class LogLevel : uint32_t {
    Trace = 0,
    Debug = 1,
    Info  = 2,
    Warn  = 3,
    Error = 4,
    Off   = 5
};
```

### Fungsi Kontrol & Output

```cpp
[[nodiscard]] std::string_view logLevelName(LogLevel level) noexcept;
void                           setLogLevel(LogLevel min_level) noexcept;
[[nodiscard]] LogLevel         getLogLevel() noexcept;
void                           logMessage(LogLevel level, std::string_view category, std::string_view message);

template <typename... Args>
void log(LogLevel level, std::string_view category, std::format_string<Args...> fmt, Args&&... args);

template <typename... Args>
void logTrace(std::string_view category, std::format_string<Args...> fmt, Args&&... args);

template <typename... Args>
void logDebug(std::string_view category, std::format_string<Args...> fmt, Args&&... args);

template <typename... Args>
void logInfo(std::string_view category, std::format_string<Args...> fmt, Args&&... args);

template <typename... Args>
void logWarn(std::string_view category, std::format_string<Args...> fmt, Args&&... args);

template <typename... Args>
void logError(std::string_view category, std::format_string<Args...> fmt, Args&&... args);
```

### Kontrak Penting

- **Thread-safety ringan (`std::atomic<LogLevel>`):** Threshold minimum disimpan pada `g_min_log_level` bertipe `std::atomic<LogLevel>` dengan `std::memory_order_relaxed`.
- **Nilai default Debug vs Release:** `ARU_DEBUG=1` → **`LogLevel::Trace`**; `ARU_DEBUG=0` → **`LogLevel::Info`**.
- **Early-return sebelum formatting:** Template `log()` memeriksa ambang sebelum memanggil `std::format(...)`.
- **Pemetaan stream & format output:** `Trace`/`Debug`/`Info` → **`stdout`**; `Warn`/`Error` → **`stderr`**; format `"[{}] [{}] {}"` via `std::println` (`<print>`, ditautkan ke `stdc++exp` pada MinGW — lihat [building.md](../building.md)).
- **Label `logLevelName(level)`:** `"TRACE"`, `"DEBUG"`, `"INFO"`, `"WARN"`, `"ERROR"`, `"OFF"`, atau `"UNKNOWN"`.

---

## 7. `aru.core:base.Pool`

Sumber: [engine/modules/core/base/pool.cppm](../../engine/modules/core/base/pool.cppm) · Namespace: `aru::base` · Impor internal: `:base.Types`, `:base.Error`

Partisi ini mendukung kategori kepemilikan **Resource GPU Dinamis** (`Buffer`, `Image`, `Sampler`, `Shader`, `Pipeline`, serta `AssetRegistry`).

### Struct `GenerationalHandle<Tag>`

```cpp
template <typename Tag>
struct GenerationalHandle {
    uint32_t index{invalid_index};
    uint32_t generation{invalid_generation};

    [[nodiscard]] constexpr bool isValid() const noexcept {
        return index != invalid_index && generation != invalid_generation;
    }

    [[nodiscard]] constexpr bool operator==(const GenerationalHandle&) const noexcept = default;
};
```

### Class Template `ResourcePool<Data, Tag>`

```cpp
template <typename Data, typename Tag>
class ResourcePool {
    public:
    ResourcePool() = default;
    ~ResourcePool() noexcept;

    ResourcePool(const ResourcePool&)            = delete("ResourcePool is non-copyable; move instead");
    ResourcePool& operator=(const ResourcePool&) = delete("ResourcePool is non-copyable; move instead");

    ResourcePool(ResourcePool&& other) noexcept;
    ResourcePool& operator=(ResourcePool&& other) noexcept;

    template <typename... Args>
    [[nodiscard]] GenerationalHandle<Tag> emplace(Args&&... args);

    [[nodiscard]] bool isAlive(GenerationalHandle<Tag> handle) const noexcept;

    [[nodiscard]] Data*       get(GenerationalHandle<Tag> handle) noexcept;
    [[nodiscard]] const Data* get(GenerationalHandle<Tag> handle) const noexcept;

    [[nodiscard]] Result<std::reference_wrapper<Data>>       getChecked(GenerationalHandle<Tag> handle);
    [[nodiscard]] Result<std::reference_wrapper<const Data>> getChecked(GenerationalHandle<Tag> handle) const;

    [[nodiscard]] bool destroy(GenerationalHandle<Tag> handle) noexcept;
    void               clear() noexcept;

    template <typename Fn>
    void forEachAlive(Fn&& fn);

    template <typename Fn>
    void forEachAlive(Fn&& fn) const;

    [[nodiscard]] size_t size() const noexcept;
    [[nodiscard]] size_t capacity() const noexcept;
    [[nodiscard]] bool   empty() const noexcept;
};
```

### Kontrak Penting & Keamanan

- **Proteksi ABA pada `destroy()` dan pasca-`clear()`:** Setiap slot baru mulai dengan `generation = 1u`. Penghancuran slot maupun `clear()` menaikkan `generation` (melompati `invalid_generation` / `0u` ke `1u` saat wrap 32-bit).
- **Urutan destruksi terbalik pada `clear()` dan `~ResourcePool()`:** Menghancurkan slot aktif dari indeks tertinggi ke `0`, lalu mengisi ulang `free_indices` dari `slots.size() - 1` turun ke `0`.
- **`free_indices` di-reserve di muka pada `emplace()`:** Menjamin `destroy()` dan `clear()` tidak pernah mengalokasi memori baru (`noexcept`).
- **Move-only:** Copy constructor & copy assignment memakai *C++26 deleted function reason* (`= delete("ResourcePool is non-copyable; move instead")`).
- **Syarat tipe `Data`:** `Data` harus *move-constructible* (karena itu objek `PinnedObject<T>` dikelola lewat `Handle<T>`, bukan `ResourcePool`).
- **Error `getChecked()`:** Mengembalikan `ErrorCode::InvalidHandle` dengan pesan `"Handle is invalid or expired"` bila handle tidak valid atau kedaluwarsa.

---

## 8. Contoh Penggunaan C++26

Contoh berikut mengikuti [docs/coding-style.md](../coding-style.md) (AAA init, `snake_case` variabel/field, `camelCase` fungsi/method, `PascalCase` tipe, dan `= delete("...")`).

```cpp
#include <cstdint>
#include <string>
#include <utility>

import aru;

namespace demo {
    class Session {
        std::string session_name{};
        uint32_t    frame_count{0u};

        explicit Session(std::string name) noexcept
            : session_name{std::move(name)} {}

        public:
        ~Session() noexcept = default;

        Session(const Session&)            = delete("Pinned engine object; manage via Handle<T>");
        Session& operator=(const Session&) = delete("Pinned engine object; manage via Handle<T>");

        Session(Session&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Session& operator=(Session&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] static aru::base::Handle<Session> create(std::string name) {
            return aru::base::adoptHandle(new Session(std::move(name)));
        }

        void                             advanceFrame() noexcept { ++frame_count; }
        [[nodiscard]] const std::string& name() const noexcept { return session_name; }
        [[nodiscard]] uint32_t           frameCount() const noexcept { return frame_count; }
    };

    enum class DemoFlag : uint32_t {
        None     = 0x00000000,
        Graphics = 0x00000001,
        Compute  = 0x00000002,
        Transfer = 0x00000004
    };

    struct BufferTag {};

    struct BufferData {
        std::string label{};
    };
}

int main() {
    using namespace aru::base;

    static_assert(PinnedObject<demo::Session>);
    static_assert(sizeof(Flags<demo::DemoFlag>) == sizeof(uint32_t));

    auto session = demo::Session::create("Example");
    session->advanceFrame();

    const auto flags = demo::DemoFlag::Graphics | Flags<demo::DemoFlag>{demo::DemoFlag::Transfer};
    logInfo("Demo", "Platform={}, Session='{}', frame={}, flags=0x{:08X}", platformName(currentPlatform()), session->name(), session->frameCount(), flags.bits());

    auto       pool = ResourcePool<demo::BufferData, demo::BufferTag>{};
    const auto buf  = pool.emplace(demo::BufferData{.label = "VertexBuffer"});

    if (const auto lookup = pool.getChecked(buf); lookup.has_value()) {
        logInfo("Demo", "Buffer alive: {}", lookup.value().get().label);
    }

    const auto removed = pool.destroy(buf);
    if (removed && !pool.isAlive(buf)) {
        logDebug("Demo", "Handle ({}, {}) expired cleanly", buf.index, buf.generation);
    }

    const auto failure = Result<uint32_t>{makeUnexpected(ErrorCode::NotSupported, "Feature not ready yet")};
    if (!failure.has_value()) {
        logWarn("Demo", "{}", failure.error().format());
    }

    pool.clear();
    return 0;
}
```

---

## 9. Status Verifikasi

Unit test [tests/core_base_tests.cpp](../../tests/core_base_tests.cpp) (`aru_core_base_tests`) memiliki **8 test**:

1. `base.Types constants and platform helpers`
2. `base.Handle pinned address stability and deterministic destruction`
3. `base.Error formatting and Result helpers`
4. `base.Flags raw helpers and wrapper operators`
5. `base.Log level control and emission`
6. `base.Pool invalid handles, emplace, lookup, and ABA reuse`
7. `base.Pool clear destroys in reverse order and preserves ABA protection`
8. `base.Pool move semantics transfer ownership cleanly`

---

## 10. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul C++26, hybrid ownership, & aturan kerja
- [Referensi API Math](math.md) — Dokumentasi lengkap `aru.core:math.*`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](graphics.md) — Dokumentasi lengkap `aru.core:graphics.*`
- [Referensi API Renderer](renderer.md) — Dokumentasi lengkap `aru.renderer`
- [Referensi API Engine](engine.md) — Dokumentasi lengkap `aru.engine`
- [Panduan Build](../building.md) — Prasyarat, preset CMake GCC-only, target, & troubleshooting
- [Arsitektur Besar](../architecture.md) — Desain layer & pola Factory → Product
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, & anatomi `.cppm` / `.cpp`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
