# Coding Style — Arunimesta Engine

Panduan ini menyelaraskan seluruh kode C++26 (GCC) **Arunimesta Engine** dengan konfigurasi resmi di [.clang-format](../.clang-format), [.clang-tidy](../.clang-tidy), dan boilerplate di [templates/](../templates/).

---

## 1. Konvensi Penamaan

| Elemen | Pola | Contoh |
| :--- | :--- | :--- |
| Primary module inti | `aru.core` | `export module aru.core;` |
| Partisi modul inti | `aru.core:<subnamespace>.<TypeOrFunction>` | `aru.core:graphics.Instance`, `aru.core:windowing.Window`, `aru.core:base.Handle` |
| Primary module layer atas | `aru.<layer>` | `aru.renderer`, `aru.engine`, facade `aru` |
| Partisi layer atas | `aru.<layer>:<subnamespace>.<TypeOrFunction>` | `aru.renderer:render2d.SpriteBatch`, `aru.renderer:render3d.Renderer3D` |
| Namespace C++ | `aru::<subnamespace>` (**tanpa `core::`**) | `namespace aru::graphics`, `namespace aru::windowing`, `namespace aru::base` |
| Class / Struct / Enum / Union / Alias | `PascalCase` | `Instance`, `DeviceCreateDesc`, `QueueFlagBits`, `DeviceHandle` |
| Alias kepemilikan objek inti | `aru::base::Handle<T>` (`std::unique_ptr<T>`) | `using DeviceHandle = aru::base::Handle<Device>;` |
| Fungsi / Method | `camelCase` | `createDevice()`, `waitIdle()` |
| Variabel (lokal, parameter, member privat, field struct publik) | `snake_case` | `native_handle`, `queue_family`, `adapter_index`, `angka` |
| Enumerator | `PascalCase` (nilai hex untuk bitmask flags) | `None = 0x00000000`, `Graphics = 0x00000001`, `EnumMax = 0xFFFFFFFF` |
| Nama file interface (`.cppm`) | `snake_case` atau `lowercase` sesuai tipe | `engine/modules/core/graphics/instance.cppm` |
| Nama file implementasi (`.cpp`) | Mencerminkan file `.cppm` | `engine/sources/core/graphics/instance.cpp` |

> **Peringatan Penting:**
> - **Jangan** gunakan keyword C++ (mis. `template`) sebagai nama modul/partisi.
> - **Jangan** gunakan identifier yang diawali angka (mis. `:2d`, `:3d`, `namespace aru::2d`) — gunakan `render2d` dan `render3d`.
> - **Jangan** menambahkan `core::` di dalam namespace C++ (`aru::core::graphics` **salah**; gunakan `aru::graphics`).

### Inisialisasi Variabel (AAA Style)

Inisialisasi variabel lokal menggunakan bentuk **`auto x = T{};`** atau **`const auto x = T{...};`**:

```cpp
auto angka   = uint32_t{};
auto result  = device.createBuffer(buffer_desc);
const auto count = size_t{items.size()};
```

---

## 2. Anatomi File C++26 Module

### 2.1 Module Interface Unit (`.cppm`)

Urutan wajib di setiap file `.cppm`:
1. **Global Module Fragment (`module;` + `#include`)** — hanya jika butuh header standar/eksternal.
2. **Module Partition Declaration (`export module aru.core:<subnamespace>.<Name>;`)**.
3. **Partition Imports (`import :...;`)** — hanya impor yang benar-benar dibutuhkan antarmuka (arah Factory → Product, hindari siklus).
4. **Exported Namespace (`export namespace aru::<subnamespace> { ... }`)**:
   - Forward declaration Factory class jika diperlukan.
   - Satu **`class T`** tunggal yang bersifat *pinned* (copy & move `= delete("...")`, konstruktor `private`, destruktor `public noexcept`, `friend class Factory;`, **seluruh method publik langsung di `class T`**).
   - Alias kepemilikan `using THandle = aru::base::Handle<T>;` (`std::unique_ptr<T>`).

Acuan boilerplate lengkap:
- Class + `Handle<T>`: [templates/class/class](../templates/class/class)
- Enum + flag bits: [templates/enum/enum](../templates/enum/enum)
- Function: [templates/function/function](../templates/function/function)

### 2.2 Module Implementation Unit (`.cpp`)

Urutan wajib di setiap file `.cpp`:
1. `module;` diikuti `#include` header OS (`<windows.h>`) atau Vulkan (`<vulkan/vulkan.h>`) bila perlu (header dan simbol backend **hanya** boleh berada di unit `.cpp` atau header internal privat yang terisolasi, tidak pernah di `.cppm`).
2. `module aru.core;` (mendaftarkan file sebagai unit implementasi primary module).
3. `import :...;` untuk semua partisi yang dibutuhkan implementasi.
4. Definisi method/fungsi di dalam `namespace aru::<subnamespace> { ... }`.

```cpp
// engine/sources/core/graphics/vulkan/device_vulkan.cpp (contoh unit implementasi terisolasi)
module;
#include <cstdint>
#include <vulkan/vulkan.h>

module aru.core;

import :graphics.Device;

namespace aru::graphics {
    Device::Device(void* raw_device, uint32_t family_index) noexcept
        : native_handle{raw_device}, queue_family{family_index} {
    }

    Device::~Device() noexcept {
        // Pelepasan handle backend dilakukan secara deterministik
    }

    void Device::waitIdle() const noexcept {
        // Pemanggilan fungsi backend hanya berada di file .cpp ini melalui function table device
    }
}
```

---

## 3. Aturan Formatting (`.clang-format`)

Gaya penulisan diselaraskan dengan [templates/](../templates/) dan dikunci di [.clang-format](../.clang-format):
- **Indentasi:** 4 spasi (`IndentWidth: 4`, `TabWidth: 4`, `UseTab: Never`).
- **Braces:** Attached braces (`BreakBeforeBraces: Custom`, `AfterClass/Enum/Function/Namespace/Struct/Union/ControlStatement: false`), sementara `BeforeElse: true` dan `BeforeCatch: true`.
- **Access Modifiers:** Sejajar dengan isi class (`AccessModifierOffset: 0`).
- **Namespace:** Isi namespace diindentasi (`NamespaceIndentation: All`).
- **Pointer & Reference:** Rata kiri (`PointerAlignment: Left`, contoh: `float& value_b`, `void* ptr`).
- **Alignment Kolom:** Aktifkan alignment berurutan pada deklarasi dan assignment (`AlignConsecutiveDeclarations: Consecutive`, `AlignConsecutiveAssignments: Consecutive`).
- **Panjang Baris:** Tidak dibatasi paksa (`ColumnLimit: 0`), tetap jaga keterbacaan.

---

## 4. Enum & Bitmask Flags

Setiap enum yang merepresentasikan nilai flag/bitmask memakai `enum class` dengan underlying type eksplisit `uint32_t` dan alias `*FlagBits` (lihat [templates/enum/enum](../templates/enum/enum)):

```cpp
module;
#include <cstdint>

export module aru.core:graphics.QueueFlags;

export namespace aru::graphics {
    enum class QueueFlag : uint32_t {
        None     = 0x00000000,
        Graphics = 0x00000001,
        Compute  = 0x00000002,
        Transfer = 0x00000004,
        Present  = 0x00000008,
        FlagMax  = 0xFFFFFFFF
    };

    using QueueFlagBits = uint32_t;
}
```

Operator bitwise (`|`, `&`, `^`, `~`) disediakan secara terpusat melalui helper di `aru.core:base.Flags` agar tidak berulang di setiap file enum.

---

## 5. Error Handling, Zero Virtualism, Safety & Platform Rules

1. **Zero Exceptions:** Dilarang menggunakan `throw`, `try`, maupun `catch` di seluruh codebase (baik `.cppm` maupun `.cpp`). Ditegakkan melalui `-fno-exceptions` (GCC). Gunakan `aru::base::Result<T>` (`std::expected<T, aru::base::Error>`) dan `aru::base::makeUnexpected(...)` untuk setiap operasi yang dapat gagal (mis. load DLL, create window, create instance/device/swapchain).
2. **Zero Virtualism / RTTI / `std::function`:** Dilarang menggunakan `virtual`, vtable, inheritance polimorfik, `dynamic_cast`, RTTI (`-fno-rtti`), maupun type-erasure mahal seperti `std::function`. Abstraksi lintas platform wajib memakai **compile/link-time polymorphism** (1 interface `.cppm` konkret + implementasi `.cpp` per OS yang dipilih CMake).
3. **Larangan Nama Tipe/Member Backend di `.cppm`:** Seluruh file `.cppm` wajib 100% memakai penamaan dan tipe milik Arunimesta. Bahkan nama member privat, tipe, atau enum di dalam `.cppm` **dilarang** membocorkan prefiks atau simbol backend (`Vk*`, `vk*`, `HWND`, `HINSTANCE`, `DWORD`, `HMODULE`). Simpan handle native sebagai `void*` dengan nama netral seperti `native_handle` atau `native_instance`.
4. **`[[nodiscard]]`:** Wajib pada fungsi factory, lookup pool, dan setiap fungsi yang mengembalikan `std::expected` / `aru::base::Result`.
5. **`noexcept`:** Wajib pada destruktor, konstruktor ringan non-owning, dan operasi pembersihan resource.
6. **Win32 Unicode (`...W`):** Di unit implementasi `engine/sources/core/windowing/win32/`, selalu panggil varian Unicode (`CreateWindowExW`, `RegisterClassExW`, `LoadLibraryW`, dll.) dan konversikan string UTF-8 dari/ke `std::wstring`.
7. **Isolasi Header Native:** Header OS (`<windows.h>`) dan Vulkan (`<vulkan/vulkan.h>`) dilarang muncul di file `.cppm` publik maupun header yang diekspor agar waktu kompilasi tetap ringan dan API tetap platform-agnostic.
8. **Static Analysis:** Patuhi aturan pada [.clang-tidy](../.clang-tidy) (hindari narrowing conversion, member uninitialized, copy tak perlu, raw `new`/`delete` di luar factory, dan parameter tak terpakai).
