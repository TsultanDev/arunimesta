# Referensi API Base — `aru.core:base.*`

Dokumen ini adalah referensi API resmi untuk seluruh partisi fondasi Layer 1 pada primary module **`aru.core`** (partisi `:base.*`) dan facade publik **`aru`**. Seluruh deklarasi, tipe, konstanta, dan signature di bawah mengacu langsung pada implementasi aktual Phase 1.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:base.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::base`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `int64_t`, `size_t`, dll.) tanpa alias pendek Rust-style.
> - Tidak ada C++ exceptions di kontrak API publik; kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Facade

| Modul | File Interface (`.cppm`) | Keterangan |
| :--- | :--- | :--- |
| `aru.core` | [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) | Primary module inti; me-re-export `:base.*` (`Types`, `Owner`, `Error`, `Flags`, `Log`, `Pool`), `:math.*` (`Types`, `Vec`, `Rect`, `Mat`, `Quat`), `:windowing.*` (`Event`, `Input`, `DynLib`, `Window`, `Context`), dan 13 partisi `:graphics.*` Phase 3A–4B (`Types`, `Loader`, `Surface`, `Adapter`, `Sync`, `Swapchain`, `Buffer`, `Shader`, `Pipeline`, `Command`, `Queue`, `Device`, `Instance`) |
| `aru` | [engine/modules/aru.cppm](../../engine/modules/aru.cppm) | Facade publik engine; me-re-export `aru.core` (tidak mengekspor modul tooling opsional terpisah `aru.ui` — lihat [ui.md](ui.md)) |

### Partisi `aru.core:base.*`

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:base.Types` | `aru::base` | [types.cppm](../../engine/modules/core/base/types.cppm) | — (*header/interface-only*) | `invalidIndex`, `invalidGeneration`, `Platform`, `currentPlatform()`, `platformName()` |
| `aru.core:base.Owner` | `aru::base` | [owner.cppm](../../engine/modules/core/base/owner.cppm) | — (*template/interface-only*) | `Owner<T>`, `PinnedDataClass<T>`, `adoptOwner()` |
| `aru.core:base.Error` | `aru::base` | [error.cppm](../../engine/modules/core/base/error.cppm) | [error.cpp](../../engine/sources/core/base/error.cpp) | `ErrorCode`, `errorCodeName()`, `Error`, `Result<T>`, `makeUnexpected()` |
| `aru.core:base.Flags` | `aru::base` | [flags.cppm](../../engine/modules/core/base/flags.cppm) | — (*template/interface-only*) | `Uint32Enum`, helper raw `*FlagBits`, `Flags<Enum>` |
| `aru.core:base.Log` | `aru::base` | [log.cppm](../../engine/modules/core/base/log.cppm) | [log.cpp](../../engine/sources/core/base/log.cpp) | `LogLevel`, `logLevelName()`, `setLogLevel()`, `getLogLevel()`, `logMessage()`, `log*()` |
| `aru.core:base.Pool` | `aru::base` | [pool.cppm](../../engine/modules/core/base/pool.cppm) | — (*template/interface-only*) | `GenerationalHandle<Tag>`, `ResourcePool<Data, Tag>` |

### Grafik Impor Internal

- `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, dan `:base.Log` hanya bergantung pada Standard Library C++23.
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
inline constexpr uint32_t invalidIndex      = std::numeric_limits<uint32_t>::max();
inline constexpr uint32_t invalidGeneration = 0u;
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

## 3. `aru.core:base.Owner`

Sumber: [engine/modules/core/base/owner.cppm](../../engine/modules/core/base/owner.cppm) · Namespace: `aru::base`

Partisi ini mendukung kategori kepemilikan **Hierarki Inti** (*data class* pinned + behavioral handle `handle::T`) pada [docs/architecture.md](../architecture.md).

### Deklarasi Publik

```cpp
template <typename T>
using Owner = std::unique_ptr<T>;

template <typename T>
concept PinnedDataClass = (!std::is_copy_constructible_v<T>)
    && (!std::is_copy_assignable_v<T>)
    && (!std::is_move_constructible_v<T>)
    && (!std::is_move_assignable_v<T>);

template <typename T>
[[nodiscard]] Owner<T> adoptOwner(T* raw) noexcept;
```

### Kontrak Penting & Keamanan

- **`Owner<T>` khusus untuk *data class*:** Gunakan alias `std::unique_ptr<T>` ini untuk objek hierarki inti yang berumur panjang dan sensitif terhadap alamat memori (`Context`, `Window`, `Instance`, `Surface`, `Adapter`, `Device`, `Queue`, `Swapchain`). Jangan gunakan `Owner<T>` untuk resource GPU dinamis (`Buffer`, `Image`, `Pipeline`, dll.) — gunakan `ResourcePool`.
- **`PinnedDataClass<T>`:** Concept ini memastikan sebuah *data class* benar-benar *pinned* (seluruh copy & move constructor/assignment bernilai `= delete`). Direkomendasikan untuk diverifikasi dengan `static_assert(PinnedDataClass<MyDataClass>);` sehingga referensi non-owning `T&` pada `handle::T` tidak pernah menjadi *dangling* akibat relokasi memori.
- **Mengapa `adoptOwner(T*)` diperlukan:** `std::make_unique<T>(...)` tidak dapat memanggil konstruktor `private` milik *data class* walaupun fungsi pembuat berada di dalam class Factory yang dideklarasikan `friend`. Karena itu, Factory mengonstruksi objek dengan `new T(...)` lalu langsung menyerahkan kepemilikan ke `Owner<T>` melalui `aru::base::adoptOwner(new T(...))` agar tidak melanggar aturan `Owner<T>` dan meminimalkan penggunaan pointer mentah.
- **Batasan pemakaian:** `adoptOwner(raw)` hanya melakukan `return Owner<T>(raw);` (tanpa validasi ganda). Jangan meneruskan pointer yang sudah dimiliki `Owner<T>`/smart pointer lain atau bukan hasil alokasi `new`.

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
    std::optional<int64_t> nativeCode{std::nullopt};

    [[nodiscard]] static Error make(ErrorCode code, std::string message, std::optional<int64_t> nativeCode = std::nullopt);
    [[nodiscard]] std::string  format() const;
};
```

### Alias & Helper

```cpp
[[nodiscard]] std::string_view errorCodeName(ErrorCode code) noexcept;

template <typename T>
using Result = std::expected<T, Error>;

[[nodiscard]] std::unexpected<Error> makeUnexpected(ErrorCode code, std::string message, std::optional<int64_t> nativeCode = std::nullopt);
```

### Kontrak Penting

- **`errorCodeName(code)`:** Mengembalikan nama string persis sesuai nama enumerator (mis. `"InvalidHandle"`, `"SwapchainOutOfDate"`). Nilai di luar daftar jatuh ke `"Unknown"`.
- **`Error::format()`:**
  - Tanpa `nativeCode`: `"[<ErrorCodeName>] <message>"` (contoh: `"[NotFound] Shader missing"`).
  - Dengan `nativeCode`: `"[<ErrorCodeName>] <message> (native=<nativeCode>)"` (contoh: `"[GraphicsFailure] vkCreateInstance failed (native=-7)"`).
- **`nativeCode`:** Bertipe `std::optional<int64_t>` agar cukup lebar untuk kode error OS (mis. Win32 `DWORD`/`HRESULT`, Linux `errno`) maupun `VkResult` tanpa pemotongan bit.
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

[[nodiscard]] constexpr bool hasAllFlags(uint32_t bits, uint32_t requiredBits) noexcept;
[[nodiscard]] constexpr bool hasAnyFlag(uint32_t bits, uint32_t maskBits) noexcept;
```

### Class Template `Flags<Enum>`

```cpp
template <Uint32Enum Enum>
class Flags {
    uint32_t mask{0u};

    public:
    constexpr Flags() noexcept = default;
    constexpr Flags(Enum flag) noexcept;
    constexpr explicit Flags(uint32_t rawBits) noexcept;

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

- **Zero-overhead:** `Flags<Enum>` hanya menyimpan satu anggota `uint32_t mask{0u}`, sehingga `sizeof(Flags<Enum>) == sizeof(uint32_t)` (dijamin dengan `static_assert` di unit test).
- **Operator bitwise dengan LHS `Enum` (bebas isu ADL lintas namespace):**
  - `Flags<Enum>` menyediakan konstruktor implisit `Flags(Enum flag)` sehingga ekspresi dengan RHS `Enum` (mis. `flags | MyFlag::Read`) otomatis terkonversi.
  - Untuk ekspresi dengan LHS `Enum` (mis. `MyFlag::Read | Flags<MyFlag>{MyFlag::Write}`), operator `|`, `&`, dan `^` didefinisikan sebagai *hidden friend* di dalam `Flags<Enum>`. Pendekatan ini membuat operator hanya ditemukan via ADL ketika salah satu operan bertipe `Flags<Enum>`, tanpa mengotori namespace global maupun bentrok dengan enum di namespace lain (termasuk lintas modul).
  - Operasi `Enum | Enum` **sengaja tidak didefinisikan** sebagai operator bebas. Untuk menggabungkan dua enumerator mentah, gunakan `toFlagBits(a) | toFlagBits(b)` atau bungkus salah satunya menjadi `Flags<Enum>{a} | b` / `a | Flags<Enum>{b}`.
- **Perilaku nilai bit `0` (`None`):**
  - `hasFlag(bits, flag)` menghitung `(bits & toFlagBits(flag)) == toFlagBits(flag)`. Jika `flag` bernilai `0u`, hasilnya selalu `true`.
  - `hasAllFlags(bits, requiredBits)` menghitung `(bits & requiredBits) == requiredBits` (`requiredBits == 0u` → `true`).
  - `hasAnyFlag(bits, maskBits)` menghitung `(bits & maskBits) != 0u` (`maskBits == 0u` → `false`).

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
void                           setLogLevel(LogLevel minLevel) noexcept;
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

- **Thread-safety ringan (`std::atomic<LogLevel>`):** Threshold minimum disimpan pada `gMinLogLevel` bertipe `std::atomic<LogLevel>` dan diakses memakai `std::memory_order_relaxed` pada `setLogLevel()` dan `getLogLevel()`.
- **Nilai default Debug vs Release:**
  - Ketika `ARU_DEBUG` terdefinisi dan bernilai benar (`ARU_DEBUG=1`, konfigurasi `Debug`): default **`LogLevel::Trace`**.
  - Selain itu (`ARU_DEBUG=0`, misalnya `Release`): default **`LogLevel::Info`**.
- **Early-return sebelum formatting:** Template `log()` memeriksa:
  `minLevel == LogLevel::Off || level == LogLevel::Off || static_cast<uint32_t>(level) < static_cast<uint32_t>(minLevel)`
  sebelum memanggil `std::format(fmt, std::forward<Args>(args)...)`. Log yang disaring tidak membayar biaya formatting string. `logMessage()` juga melakukan pengecekan ambang yang sama bila dipanggil langsung.
- **Pemetaan stream & format output:**
  - `LogLevel::Trace`, `LogLevel::Debug`, `LogLevel::Info` → **`stdout`**.
  - `LogLevel::Warn`, `LogLevel::Error` → **`stderr`**.
  - Format cetak menggunakan `std::println(stream, "[{}] [{}] {}", logLevelName(level), category, message)`.
- **Label `logLevelName(level)`:** `"TRACE"`, `"DEBUG"`, `"INFO"`, `"WARN"`, `"ERROR"`, `"OFF"`, atau `"UNKNOWN"` untuk nilai di luar enum.
- **Catatan MinGW:** Karena implementasi memakai `<print>` (`std::println`), target MinGW otomatis menautkan `stdc++exp` melalui `arunimesta_compiler_options` (lihat [building.md](../building.md)).

---

## 7. `aru.core:base.Pool`

Sumber: [engine/modules/core/base/pool.cppm](../../engine/modules/core/base/pool.cppm) · Namespace: `aru::base` · Impor internal: `:base.Types`, `:base.Error`

Partisi ini mendukung kategori kepemilikan **Resource GPU Dinamis** (`Buffer`, `Image`, `ImageView`, `Sampler`, `Shader`, `Pipeline`, `DescriptorSet`) pada [docs/architecture.md](../architecture.md).

### Struct `GenerationalHandle<Tag>`

```cpp
template <typename Tag>
struct GenerationalHandle {
    uint32_t index{invalidIndex};
    uint32_t generation{invalidGeneration};

    [[nodiscard]] constexpr bool isValid() const noexcept;
    [[nodiscard]] constexpr bool operator==(const GenerationalHandle&) const noexcept = default;
};
```

`isValid()` mengembalikan `true` hanya bila `index != invalidIndex && generation != invalidGeneration`. Parameter template `Tag` memisahkan tipe handle secara statis (mis. `GenerationalHandle<BufferTag>` tidak dapat tertukar dengan `GenerationalHandle<ImageTag>`).

### Class Template `ResourcePool<Data, Tag>`

```cpp
template <typename Data, typename Tag>
class ResourcePool {
    public:
    ResourcePool() = default;
    ~ResourcePool() noexcept;

    ResourcePool(const ResourcePool&)            = delete;
    ResourcePool& operator=(const ResourcePool&) = delete;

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

- **Proteksi ABA pada `destroy()` dan pasca-`clear()`:**
  - Setiap slot baru mulai dengan `generation = 1u`.
  - Ketika `destroy(handle)` dipanggil pada handle yang masih hidup: data di-*reset*, `slot.generation` dinaikkan melalui `nextGeneration()` (melompati `invalidGeneration` / `0u` langsung ke `1u` saat wrap 32-bit), index dimasukkan ke `freeIndices`, dan `activeCount` dikurangi. Memanggil `destroy()` kedua kali pada handle lama atau memakai handle lama setelah slot dipakai ulang akan gagal dengan aman (`isAlive() == false`, `get() == nullptr`, `getChecked()` mengembalikan `ErrorCode::InvalidHandle`, `destroy() == false`).
  - Ketika `clear()` dipanggil: setiap slot yang masih aktif juga dinaikkan generasinya sehingga seluruh handle sebelum `clear()` tetap kedaluwarsa meski slot-slot tersebut dipakai ulang sesudahnya.
- **Urutan destruksi terbalik pada `clear()` (dan `~ResourcePool()`):**
  - `clear()` menghancurkan slot aktif dari indeks tertinggi ke indeks `0` (`for (size_t i = slots.size(); i > 0u; --i)`).
  - Setelah seluruh data dihancurkan, `freeIndices` diisi ulang dari `slots.size() - 1` turun ke `0`, sehingga `emplace()` berikutnya mengambil ulang indeks `0` lebih dulu.
  - `~ResourcePool()` memanggil `clear()` secara otomatis.
- **`freeIndices` di-reserve di muka pada `emplace()`:**
  - Saat slot baru ditambahkan, `emplace()` memastikan `freeIndices.capacity() >= slots.size()` dengan memanggil `freeIndices.reserve(slots.size())`. Hal ini menjamin operasi `destroy()` dan `clear()` tidak pernah mengalokasi memori baru ataupun melempar exception (`noexcept`).
- **Move semantics & non-copyable:**
  - Copy constructor dan copy assignment dihapus (`= delete`).
  - Move constructor memindahkan `slots` dan `freeIndices`, serta mengosongkan `other.activeCount` lewat `std::exchange(other.activeCount, 0u)`.
  - Move assignment memeriksa *self-assignment* (`this != &other`), memanggil `clear()` pada target terlebih dahulu, lalu memindahkan seluruh state dan mengosongkan `other.activeCount`.
- **Iterasi `forEachAlive(fn)`:** Memanggil `fn(handle, data)` secara berurutan dari indeks `0` hingga `slots.size() - 1` hanya untuk slot yang memiliki nilai (`slot.data.has_value()`).
- **Syarat tipe `Data`:** Saat tumbuh, `emplace()` membangun `Slot` lokal lalu memasukkannya dengan `slots.push_back(std::move(slot))`. Karena itu, `Data` harus *move-constructible* (sehingga *data class* `PinnedDataClass` memang tidak boleh diletakkan di `ResourcePool`, melainkan dimiliki lewat `Owner<T>`).
- **Error `getChecked()`:** Mengembalikan `ErrorCode::InvalidHandle` dengan pesan `"Handle is invalid or expired"` bila handle tidak valid atau sudah kedaluwarsa.

---

## 8. Contoh Penggunaan C++23

Contoh berikut mengikuti [docs/coding-style.md](../coding-style.md) (indentasi 4 spasi, `AccessModifierOffset: 0`, attached braces, `PointerAlignment: Left`, tanpa alias Rust-style).

```cpp
#include <cstdint>
#include <string>
#include <utility>

import aru;

namespace demo {
    namespace handle {
        class Session;
    }

    class Session {
        std::string name{};
        uint32_t    frameCount{0u};

        explicit Session(std::string sessionName) noexcept
            : name{std::move(sessionName)} {
        }

        friend class handle::Session;

        public:
        ~Session() noexcept = default;

        Session(const Session&)            = delete;
        Session& operator=(const Session&) = delete;

        Session(Session&&) noexcept            = delete;
        Session& operator=(Session&&) noexcept = delete;

        [[nodiscard]] static aru::base::Owner<Session> create(std::string sessionName) {
            return aru::base::adoptOwner(new Session(std::move(sessionName)));
        }
    };

    namespace handle {
        class Session {
            demo::Session& baseSession;

            public:
            explicit Session(demo::Session& target) noexcept
                : baseSession{target} {
            }

            void advanceFrame() noexcept { ++baseSession.frameCount; }

            [[nodiscard]] const std::string& name() const noexcept { return baseSession.name; }
            [[nodiscard]] uint32_t           frameCount() const noexcept { return baseSession.frameCount; }
        };
    }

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

    static_assert(PinnedDataClass<demo::Session>);
    static_assert(sizeof(Flags<demo::DemoFlag>) == sizeof(uint32_t));

    Owner<demo::Session>  sessionOwner = demo::Session::create("Example");
    demo::handle::Session session{*sessionOwner};
    session.advanceFrame();

    const Flags<demo::DemoFlag> flags = demo::DemoFlag::Graphics | Flags<demo::DemoFlag>{demo::DemoFlag::Transfer};
    logInfo("Demo", "Platform={}, Session='{}', frame={}, flags=0x{:08X}", platformName(currentPlatform()), session.name(), session.frameCount(), flags.bits());

    ResourcePool<demo::BufferData, demo::BufferTag> pool{};
    const GenerationalHandle<demo::BufferTag>       buf = pool.emplace(demo::BufferData{.label = "VertexBuffer"});

    if (const auto lookup = pool.getChecked(buf); lookup.has_value()) {
        logInfo("Demo", "Buffer alive: {}", lookup.value().get().label);
    }

    const bool removed = pool.destroy(buf);
    if (removed && !pool.isAlive(buf)) {
        logDebug("Demo", "Handle ({}, {}) expired cleanly", buf.index, buf.generation);
    }

    const Result<uint32_t> failure = makeUnexpected(ErrorCode::NotSupported, "Feature not ready yet");
    if (!failure.has_value()) {
        logWarn("Demo", "{}", failure.error().format());
    }

    pool.clear();
    return 0;
}
```

Contoh lengkap yang terkompilasi dan diuji pada repo dapat dilihat di [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp) dan [tests/core_base_tests.cpp](../../tests/core_base_tests.cpp).

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Referensi API Math](math.md) — Dokumentasi lengkap `aru.core:math.*` (Phase 5B)
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*`
- [Referensi API Graphics](graphics.md) — Dokumentasi lengkap `aru.core:graphics.*` (Phase 3A–4B)
- [Referensi API UI](ui.md) — Dokumentasi lengkap modul opsional terpisah `aru.ui` (*headless core*, di luar facade `aru`)
- [Panduan Build](../building.md) — Prasyarat, preset CMake, target, & troubleshooting
- [Arsitektur Besar](../architecture.md) — Desain 5-layer & pola Factory → Product
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, & anatomi `.cppm` / `.cpp`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
