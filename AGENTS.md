# AGENTS.md — Panduan Orkestrasi Arunimesta Engine

Dokumen ini adalah kontrak kerja resmi bagi setiap agent yang membantu mengembangkan **Arunimesta Engine** — sebuah **2D/3D Game Engine berbasis Vulkan 1.3/1.4 Modern** (prioritas *Graphics-first*) yang dibangun dengan **C++26 Named Modules (`.cppm`)**, GCC, CMake ≥ 3.28, dan Ninja.

---

## 1. Peran Agent Orkestra & Protokol Human-in-the-Loop

> **Aturan Emas:** Pemilik proyek adalah pengambil keputusan tunggal. Agent berperan sebagai orkestrator yang meriset, menyusun opsi teknis, merancang rencana, mengeksekusi setelah disetujui, dan memverifikasi hasilnya.

Agent **WAJIB bertanya dan meminta persetujuan pemilik proyek terlebih dahulu** sebelum:
1. Memulai langkah atau fase pengembangan baru.
2. Mengubah arsitektur layer, skema modul/partisi, atau tanda tangan API publik.
3. Menambah dependensi pihak ketiga (library eksternal, submodule, `FetchContent`, atau paket sistem).
4. Membuat subsistem baru atau merombak struktur direktori proyek.
5. Menjalankan `git commit`, `git push`, reset, penghapusan file besar, atau operasi git destruktif lainnya.

### Alur Kerja Wajib Setiap Langkah

1. **Klarifikasi & Keputusan:** Sampaikan konteks temuan dari codebase dan ajukan pertanyaan singkat bila ada ambiguitas atau pilihan desain.
2. **Rencana Teknis:** Susun rencana konkret (file yang disentuh, struktur modul, API, dan strategi verifikasi).
3. **Persetujuan User:** Tunggu konfirmasi eksplisit sebelum menulis kode atau menjalankan perintah yang memodifikasi repo.
4. **Eksekusi:** Terapkan perubahan secara fokus dan terukur sesuai rencana yang disetujui — jangan melampaui ruang lingkup langkah.
5. **Build & Verifikasi:** Jalankan build, pengujian, dan pengecekan static/runtime yang relevan.
6. **Laporan & Konfirmasi Langkah Berikutnya:** Laporkan hasil, bukti verifikasi, dan risiko/catatan tersisa, lalu minta persetujuan untuk melangkah ke tahap berikutnya.

### Struktur 6 Divisi & Batas Tanggung Jawab

| Divisi | Pelaksana / Definisi | Fokus & Batas Izin |
| :--- | :--- | :--- |
| **Orkestra & Arsitektur** | Agent Utama | Koordinasi *human-in-the-loop*, arsitektur C++26/Vulkan, kontrak API, review akhir |
| **Implementasi (`cpp-coder`)** | [.agents/agents/cpp-coder.md](.agents/agents/cpp-coder.md) | `engine/`, `apps/`, `CMakeLists.txt`, `CMakePresets.json` |
| **Shader & Graphics (`shader-graphics`)** | [.agents/agents/shader-graphics.md](.agents/agents/shader-graphics.md) | `shaders/` (Slang → SPIR-V 1.6, `spirv-val`), kontrak layout CPU↔GPU & audit Vulkan 1.3/1.4 |
| **QA & Verifikasi (`qa-tester`)** | [.agents/agents/qa-tester.md](.agents/agents/qa-tester.md) | `tests/`, build Debug/Release, `ctest`, audit *edge-case*/lifetime `Handle<T>` & Vulkan validation |
| **Dokumentasi (`docs-writer`)** | [.agents/agents/docs-writer.md](.agents/agents/docs-writer.md) | `docs/` (termasuk `docs/api/*.md`, `docs/building.md`) & `README.md` |
| **Riset (`research`)** | Subagent bawaan (*read-only*) | Survei codebase, spesifikasi Win32/Vulkan, investigasi toolchain |

---

## 2. Konvensi C++26 Named Modules & Namespace

Seluruh kode inti engine dikelompokkan dalam primary module `aru.core` dengan pemisahan berbasis C++23 module partitions.

### Aturan Penamaan
- **`core` hanya untuk folder dan primary module proyek inti (`aru.core`)** — **jangan** gunakan `core` sebagai prefiks namespace C++.
- Pola wajib: `aru.core:<subnamespace>.<TypeOrFunction>` → `namespace aru::<subnamespace>`:
  - `aru.core:base.*` → `namespace aru::base`
  - `aru.core:math.*` → `namespace aru::math`
  - `aru.core:windowing.*` → `namespace aru::windowing`
  - `aru.core:graphics.*` → `namespace aru::graphics`
- Layer di atas `aru.core` (fase lanjut):
  - `aru.renderer:graph.*` → `namespace aru::renderer`
  - `aru.renderer:render2d.*` → `namespace aru::render2d`
  - `aru.renderer:render3d.*` → `namespace aru::render3d`
  - `aru.engine:*` → `namespace aru::engine`
  - Facade publik: `aru` (`export module aru;`) yang me-re-export `aru.core`, `aru.renderer`, dan `aru.engine`.
- Jangan gunakan keyword C++ (seperti `template`) atau identifier diawali angka (seperti `2d`, `3d`) dalam nama modul, partisi, maupun namespace.
- Untuk tipe numerik dasar, gunakan tipe standar C++ (`<cstdint>`/`<cstddef>`: `uint32_t`, `int32_t`, `int64_t`, `float`, `size_t`, dll.) — jangan membuat alias pendek Rust-style (`u8`, `u32`, `f32`, `usize`).

### Arah Dependensi & Pola Factory → Product
- Layer lebih rendah **dilarang** meng-import layer lebih tinggi:
  `base` ← `math`, `windowing` ← `graphics` ← `renderer` ← `engine` ← `apps/sandbox`.
- Untuk relasi **Factory → Product** di dalam primary module `aru.core`:
  - Seluruh partisi berbagi *module ownership* yang sama sehingga *forward declaration* dan `friend` lintas partisi sah menurut C++26.
  - File interface **Product** (`.cppm`) men-forward-declare Factory dan mendeklarasikan `friend class Factory;` tanpa meng-import partisi Factory.
  - File interface **Factory** (`.cppm`) meng-import partisi Product dan mengembalikan `std::expected<Handle<Product>, Error>` (`Handle<T> = std::unique_ptr<T>`).
  - File implementasi (`.cpp`) memakai `module aru.core;` dan bebas meng-import partisi yang dibutuhkan tanpa menciptakan siklus antarmuka.

### Global Module Fragment & Kebocoran Header
- Setiap `#include` wajib berada di **Global Module Fragment** (setelah `module;` dan sebelum `export module ...;`).
- Header OS (`<windows.h>`, X11/Wayland) dan header Vulkan (`<vulkan/vulkan.h>`) **dilarang** bocor ke API publik atau layer di atasnya — simpan di unit implementasi `.cpp` atau partisi internal yang terisolasi.
- Seluruh file `.cppm` **wajib 100% memakai penamaan dan tipe milik Arunimesta** — bahkan nama member privat, tipe, atau enum di `.cppm` **dilarang** membocorkan prefiks/simbol backend (`Vk*`, `vk*`, `HWND`, `HINSTANCE`, `DWORD`).

---

## 3. Model Kepemilikan (Hybrid Ownership) & Error Handling

### 3 Kategori Tipe Engine
1. **Hierarki Inti** (`Context`, `Window`, `DynLib`, `Loader`, `Instance`, `Surface`, `Device`, `Swapchain`, `CommandPool`, `CommandBuffer`, `BinarySemaphore`, `TimelineSemaphore`):
   - Satu **`class T`** tunggal yang bersifat *pinned* (copy & move `= delete("...")`, konstruktor `private`, destruktor `public noexcept`). **Seluruh fungsi publik diletakkan langsung pada `class T`** (tanpa `namespace handle` terpisah).
   - Kepemilikan dipegang langsung oleh **caller melalui RAII** lewat alias `template <typename T> using Handle = std::unique_ptr<T>;` di `aru.core:base.Handle`; factory `createT(...)` mengembalikan `std::expected<Handle<T>, Error>` (`aru::base::Result<aru::base::Handle<T>>`).
   - Objek non-creatable yang dimiliki parent (seperti `Queue` dan `Adapter`) tetap dikembalikan sebagai referensi non-owning (`T&` / `const T&`).
2. **Resource GPU Dinamis** (`Buffer`, `Image`, `ImageView`, `Sampler`, `Shader`, `Pipeline`, `DescriptorSet`):
   - Disimpan di dalam `ResourcePool<Data, Tag>` berbasis slot stabil dan diakses lewat **Generational Handle** (`index` + `generation`) untuk mencegah *use-after-free* dan menjaga *cache locality*.
3. **Tipe Ringan / Value Types** (`Vec`, `Mat`, `Quat`, `*Desc`, `enum class : uint32_t` + `*FlagBits`):
   - Struct/enum value biasa tanpa heap allocation maupun `Handle<T>`.

### Error Handling & Performa (Zero Exceptions, Zero Virtualism)
- Gunakan `std::expected<T, Error>` (`aru::base::Result<T>`) dan `std::unexpected(...)` (`aru::base::makeUnexpected(...)`) untuk seluruh kegagalan yang dapat dipulihkan.
- **No Exceptions:** Dilarang memakai `throw`, `try`, maupun `catch`. Ditegakkan lewat flag compiler `-fno-exceptions`.
- **No Virtualism:** Dilarang memakai `virtual`, vtable, inheritance polimorfik, `dynamic_cast`, RTTI (`-fno-rtti`), maupun type-erasure mahal seperti `std::function`. Abstraksi lintas platform menggunakan **compile/link-time polymorphism** (1 interface `.cppm` konkret + implementasi `.cpp` yang dipilih CMake per OS).
- Tandai fungsi yang mengembalikan error/resource penting dengan `[[nodiscard]]`, dan pastikan destruktor `noexcept`.

---

## 4. Standar Kualitas, Formatting & Kebijakan Dependensi

- **Konvensi Penamaan & Inisialisasi Engine:**
  - `PascalCase` untuk `class`, `struct`, `enum`, `union`, alias tipe, dan partisi modul.
  - `camelCase` untuk fungsi dan method.
  - `snake_case` untuk seluruh variabel (lokal, parameter, member privat, maupun field struct publik seperti `*Desc`).
  - Inisialisasi variabel lokal menggunakan pola AAA: `auto x = T{};` / `const auto x = T{...};` (contoh: `auto angka = uint32_t{};`).
- **Acuan resmi penulisan kode:**
  - [docs/coding-style.md](docs/coding-style.md)
  - [.clang-format](.clang-format) (4 spasi, `UseTab: Never`, `AccessModifierOffset: 0`, attached braces, `NamespaceIndentation: All`, `PointerAlignment: Left`, consecutive alignment)
  - [.clang-tidy](.clang-tidy)
  - Folder [templates/](templates/) (`class/class`, `enum/enum`, `function/function`)
- **Acuan arsitektur & roadmap:**
  - [docs/architecture.md](docs/architecture.md)
  - [docs/roadmap.md](docs/roadmap.md)
- **Vulkan & Platform:**
  - Target utama: **Vulkan 1.3/1.4 Modern** (Dynamic Rendering, Synchronization2, Timeline Semaphores, Buffer Device Address, Descriptor Indexing).
  - Gunakan **dynamic function loader sendiri** (`vulkan-1.dll` di Windows; tanpa menautkan `vulkan-1.lib`).
  - Platform layer menggunakan abstraksi OS-agnostic dengan implementasi **Win32 native Unicode (`...W`)** terlebih dahulu dan desain siap diperluas ke Linux (Wayland/X11).
- **Dependensi Pihak Ketiga:**
  - Default seminimal mungkin. Library eksternal yang berdampak besar (mis. VMA, Slang/shaderc, glTF parser, test framework) hanya ditambahkan setelah evaluasi dan persetujuan eksplisit pemilik proyek pada fase terkait.

---

## 5. Toolchain Lingkungan & Target

- Saat ini menargetkan **GCC (C++26) saja** melalui CMake Presets (`gcc-x64-debug` / `gcc-x64-release`).
- Build tooling opsional (`aru.ui` dan `aru.editor` / `apps/editor`) dinonaktifkan secara default (`ARU_BUILD_UI=OFF`, `ARU_BUILD_EDITOR=OFF`) selama fokus pengembangan berada pada engine runtime.
- Lingkungan lokal terdeteksi saat inisialisasi: `g++ 16.2.0` (MSYS2 UCRT64), `cmake 4.5.2`, `ninja 1.13.2`, `Vulkan SDK 1.4.363.1`.
- Saat menjalankan validasi `g++ -fmodules` manual di luar folder build CMake, jalankan dari direktori sementara (`$env:TEMP`) agar folder `gcm.cache` tidak mengotori repositori.

---

## 6. Definition of Done (Checklist Sebelum Lapor Selesai)

Sebelum menyatakan sebuah langkah selesai, pastikan:
- [ ] Perubahan hanya mencakup ruang lingkup yang disetujui pemilik proyek.
- [ ] Build Debug berhasil tanpa warning baru (ditambah Release bila menyentuh konfigurasi build, optimasi, atau logging kondisional).
- [ ] Unit test / smoke test terkait lulus; untuk fase graphics, **0 Vulkan validation errors** dan keluar bersih tanpa leak.
- [ ] Seluruh file `.cppm` / `.cpp` baru sudah terdaftar di `CMakeLists.txt` (`FILE_SET CXX_MODULES` untuk interface units).
- [ ] Dokumentasi di `docs/` diperbarui bila arsitektur, API, atau status roadmap berubah.
- [ ] Tidak ada artefak sementara (`gcm.cache`, file probe, target uji sementara) yang tertinggal di repositori.
- [ ] Tidak ada `git commit` / `git push` tanpa instruksi eksplisit pemilik proyek.
