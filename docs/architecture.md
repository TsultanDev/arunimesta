# Arsitektur Besar — Arunimesta Engine

**Arunimesta** adalah game engine **2D/3D ringan/*stylized* modular berbasis Vulkan 1.3/1.4 Modern** yang dibangun dari nol menggunakan **C++26 Named Modules (`.cppm`)**, GCC, CMake ≥ 3.28, dan Ninja. Fondasi RHI Vulkan dibangun *graphics-first* terlebih dahulu, lalu diperluas dengan lapisan tooling modular (`aru.ui` & `aru.editor`) yang terpisah tegas dari runtime game.

---

## 1. Visi & Prinsip Desain

1. **Hybrid Modular & *Progressive Disclosure* ("Low Floor, No Ceiling"):** Engine dibangun sebagai library C++26 terlebih dahulu dengan GUI Editor (`apps/editor`) opsional di atasnya. Fitur diekspos bertingkat melalui mode **Creator** (ramah pemula / *zero-syntax*), **Builder** (komponen kustom, modul C++26, shader), dan **Systems** (akses penuh ke *Render Graph*, *pipeline*, dan *memory budget*). Lihat [vision.md](vision.md).
2. **C++26 Named Modules Sejak Hari Pertama:** Mengeliminasi ketergantungan header klasik antar-modul internal, memperketat batas antarmuka publik, dan menjaga arah dependensi tetap asiklik.
3. **Platform-Agnostic Public API & *Step-based Main Loop*:** Seluruh API publik engine tidak membocorkan tipe OS atau Vulkan. Backend Win32 Unicode (`...W`) diimplementasikan terlebih dahulu, dengan batas modul siap Linux (Wayland/X11) serta kontrak siklus *step-based* (`init`, `tick(dt)`, `render`, `shutdown`) dan I/O siap sinkron/asinkron agar kompatibel dengan loop native maupun *requestAnimationFrame* Browser/WASM.
4. ***Target-First Graphics* (Anti Rata-Bawah):** Memanfaatkan penuh Vulkan 1.3/1.4 Modern (*Dynamic Rendering*, *Synchronization2*, *Timeline Semaphores*, *BDA*, *Descriptor Indexing*) pada profil Desktop tanpa dikebiri, sambil menyediakan jalur profil Web (WASM + WebGPU) terpisah lewat CMake *compile/link-time* dan shader **Slang (`slangc`)** multi-target.
5. **Hybrid Ownership, Zero Exceptions & Zero Virtualism:** Kepemilikan memori bersifat eksplisit dan deterministik (single pinned `class T` + `Handle<T>` (`std::unique_ptr<T>`) caller-owned RAII untuk hierarki inti, `ResourcePool` + `GenerationalHandle` untuk resource GPU dinamis, value types untuk math/desc/flags). Penanganan error memakai `std::expected<T, Error>` tanpa C++ exceptions, serta seluruh desain menghindari `virtual`, vtable, RTTI, dan `std::function`.
6. **Pemisahan Tegas Tooling dari Runtime:** Primary module opsional `aru.ui` (`namespace aru::ui`) dan `aru.editor` (`namespace aru::editor`) berada di luar facade `aru`, sehingga build rilis game membawa **0 byte** kode Editor maupun widget tooling. Lihat [ui-editor-architecture.md](ui-editor-architecture.md).
7. **Minimal & Terkendali:** Vulkan dimuat secara dinamis (`vulkan-1.dll`), sementara library pihak ketiga hanya ditambahkan jika memberikan nilai nyata dan telah disetujui pemilik proyek.

---

## 2. Arsitektur 5-Layer Runtime, Tooling Opsional & Aturan Dependensi

Seluruh sistem runtime disusun dalam 5 layer tegas. Layer lebih rendah **dilarang** meng-import layer lebih tinggi. Di samping runtime, terdapat **Tooling Layer Opsional** (`aru.ui`, `aru.editor`, `apps/editor`) yang **tidak masuk** ke facade `aru` (**0 byte** editor pada build rilis game).

```mermaid
flowchart TB
    Sandbox["apps/sandbox (Executable — import aru;)"]
    EditorApp["apps/editor (aru_editor.exe — Tooling Only)"]

    subgraph Tooling["Tooling Layer Opsional (DI LUAR facade aru — 0 byte di build game)"]
        EdMod["aru.editor (namespace aru::editor)\nLayer Switcher, Command Bus, Undo/Redo, Tool Slots"]
        UiMod["aru.ui (namespace aru::ui)\nCore State, Layout, Widgets, ThemeTokens, UiDrawList"]
    end

    subgraph Engine["Arunimesta Runtime (Facade: export module aru;)"]
        L5["Layer 5: Engine & Scene\nPrimary: aru.engine | aru::engine\n(Step Loop, Scene/ECS, Camera, Asset, Visual Behavior)"]
        L4["Layer 4: High-Level Renderer (2D & 3D Stylized)\nPrimary: aru.renderer | aru::renderer, render2d, render3d\n(Frame Graph, Sprite Batch, Stylized 3D)"]
        L3["Layer 3: Graphics / RHI — Vulkan 1.3/1.4\nPrimary: aru.core (:graphics.*) | aru::graphics\n(Loader, Instance, Surface, Adapter, Device, Queue, Swapchain, Sync, Buffer, Shader, Pipeline)"]
        L2["Layer 2: Platform / Windowing\nPrimary: aru.core (:windowing.*) | aru::windowing\n(Context, Window, Event, Input, DynLib — Win32 dulu, siap Linux)"]
        L1["Layer 1: Foundation & Math\nPrimary: aru.core (:base.*, :math.*) | aru::base, aru::math\n(Types, Owner, Error, Log, Flags, ResourcePool, GenHandle, Vec/Mat/Quat)"]
    end

    Sandbox --> L5
    Sandbox --> L4
    Sandbox --> L3
    Sandbox --> L2
    EditorApp --> EdMod
    EditorApp --> UiMod
    EditorApp --> L3
    EdMod --> UiMod
    EdMod --> L5
    EdMod --> L4
    EdMod --> L3
    UiMod --> L2
    UiMod --> L1
    L5 --> L4
    L5 --> L2
    L5 --> L1
    L4 --> L3
    L4 --> L1
    L3 --> L2
    L3 --> L1
    L2 --> L1
```

### Matriks Izin Impor Antar-Layer

| Layer / Subsistem | Boleh Meng-import | Dilarang Meng-import |
| :--- | :--- | :--- |
| `aru.core:base.*` | Standard Library C++26 | Semua partisi lain |
| `aru.core:math.*` | `aru.core:base.*` | `windowing`, `graphics`, `renderer`, `engine`, `ui`, `editor` |
| `aru.core:windowing.*` | `aru.core:base.*` | `graphics`, `renderer`, `engine`, `ui`, `editor` |
| `aru.core:graphics.*` | `aru.core:base.*`, `aru.core:math.*`, `aru.core:windowing.*` | `renderer`, `engine`, `ui`, `editor` |
| `aru.renderer:*` | `aru.core` (`base`, `math`, `graphics`) | `windowing` (kecuali lewat kontrak ukuran/surface), `engine`, `ui`, `editor` |
| `aru.engine:*` | `aru.core`, `aru.renderer` | `ui`, `editor`, `apps/*` |
| `aru.ui:*` *(opsional)* | `aru.core` (`base`, `math`, `windowing` *events/input*) | `aru.core:graphics.*`, `renderer`, `engine`, `editor`, `apps/*` |
| `aru.editor:*` *(opsional)* | `aru.core`, `aru.ui`, `aru.renderer`, `aru.engine` | `apps/*`, detail internal privat backend OS/GPU |
| `apps/sandbox` | `aru` (atau primary module runtime spesifik) | `aru.ui`, `aru.editor`, detail internal privat engine |
| `apps/editor` (`aru_editor.exe`) | `aru.core`, `aru.ui`, `aru.renderer`, `aru.engine`, `aru.editor` | Detail internal privat backend OS/GPU |

---

## 3. Sistem C++26 Named Modules & Konvensi Namespace

### Pemetaan Primary Module, Partisi, dan Namespace

Kata **`core`** hanya dipakai untuk **folder** (`engine/modules/core/`, `engine/sources/core/`) dan **primary module** (`aru.core`). Di dalam kode C++, **`core` tidak pernah menjadi prefiks namespace**.

| Primary Module | Contoh Partisi (`.cppm`) | Namespace C++ | Keterangan |
| :--- | :--- | :--- | :--- |
| `aru.core` | `aru.core:base.Handle` | `aru::base` | Tipe dasar, `Handle<T>`, `Error`, `Log`, `Flags`, `ResourcePool`, `GenerationalHandle` |
| `aru.core` | `aru.core:math.Mat4` | `aru::math` | Vektor, matriks, quaternion, transformasi, proyeksi Vulkan |
| `aru.core` | `aru.core:windowing.Window` | `aru::windowing` | Abstraksi platform, window, event loop, input, `DynLib` |
| `aru.core` | `aru.core:graphics.Instance` | `aru::graphics` | Dynamic loader & RHI Vulkan 1.3/1.4 |
| `aru.core` | `aru.core:audio.Engine` | `aru::audio` | Audio runtime polyphonic, streaming (MP3/WAV/FLAC) & spasial 2D/3D (`miniaudio` terisolasi) |
| `aru.renderer` | `aru.renderer:graph.FrameGraph` | `aru::renderer` | Frame graph & orkestrasi render pass |
| `aru.renderer` | `aru.renderer:render2d.SpriteBatch` | `aru::render2d` | Renderer 2D (menghindari identifier angka `2d`) |
| `aru.renderer` | `aru.renderer:render3d.MeshPass` | `aru::render3d` | Renderer 3D (menghindari identifier angka `3d`) |
| `aru.engine` | `aru.engine:App`, `:Behavior`, `:Scene`, `:Collision`, `:Serializer`, `:Asset` | `aru::engine` | *Step-based loop* (`StepApp`/`FixedStepClock`), `BehaviorGraph`, **ECS 2.0** (`Scene`), **2D/3D `Collision`**, serializer `ARUCSN 1`, `AssetRegistry` — **Phase 7D live** |
| `aru.ui` *(opsional)* | `aru.ui:Context` | `aru::ui` | Tooling UI *headless* (state, layout, widget, `ThemeTokens`, `UiDrawList`) — **di luar facade `aru`** |
| `aru.editor` *(opsional)* | `aru.editor:Types`, `:SpriteMicroEditor`, `:ViewportInteraction`, `:Workspace` | `aru::editor` | *Modular Workspace Shell* (`Creator`/`Builder`/`Systems`, *Sprite Micro-Editor*, ray-picking & gizmo 3D/2D, *Command Bus*, Undo/Redo ECS & material) — **di luar facade `aru`** |
| `aru` | `export module aru;` | — | Facade runtime live yang hanya me-re-export `aru.core`, `aru.renderer`, `aru.engine` (**0 byte** `aru.ui`/`aru.editor`) |

### Alur Factory → Product Tanpa Siklus Impor

Dalam C++26, seluruh partisi dari primary module `aru.core` berbagi *module ownership* yang sama. Karena itu, *forward declaration* dan `friend` antar-partisi **sah**, sehingga arah impor antarmuka selalu satu arah dari **Factory ke Product**:

```mermaid
flowchart LR
    subgraph InterfaceUnits["Module Interface Units (.cppm)"]
        Product["aru.core:graphics.Device\n- forward decl: class Instance;\n- class Device (pinned, private ctor)\n- friend class Instance;\n- using DeviceHandle = Handle<Device>;"]
        Factory["aru.core:graphics.Instance\n- import :graphics.Device;\n- createDevice()\n  -> std::expected of DeviceHandle, Error"]
    end

    subgraph ImplUnits["Module Implementation Units (.cpp)"]
        Impl["module aru.core;\nimport :graphics.Instance;\nimport :graphics.Device;\n(implementasi penuh bebas siklus)"]
    end

    Factory -->|"import :graphics.Device"| Product
    Impl -.->|"implementasi"| Factory
    Impl -.->|"implementasi"| Product
```

Manfaat desain ini:
- Grafik impor file `.cppm` menjadi DAG murni (tidak pernah ada *circular import*).
- State internal `Device` tetap terenkapsulasi penuh dari pengguna luar — hanya `Instance` (Factory) yang dapat mengkonstruksinya.
- File `.cpp` implementasi memakai `module aru.core;` (bukan *partition implementation unit* khusus bila perlu meng-import banyak partisi sekaligus) untuk menjaga kompilasi tetap sederhana.

---

## 4. Hybrid Ownership Model

Arunimesta memisahkan **tiga kategori tipe** agar kepemilikan memori, stabilitas alamat, dan performa GPU seimbang.

### 4.1 Hierarki Inti — Pinned `class T` + Caller-Owned `Handle<T>` (`std::unique_ptr<T>`)

Digunakan untuk objek hierarki inti berjumlah sedikit namun berumur panjang dan memiliki alamat memori sensitif:
- `aru::windowing`: `Context`, `Window`, `DynLib`
- `aru::graphics`: `Loader`, `Instance`, `Surface`, `Device`, `Swapchain`, `CommandPool`, `CommandBuffer`, `BinarySemaphore`, `TimelineSemaphore`
- `aru::render2d` / `aru::render3d`: `SpriteBatch`, `Renderer3D`

Aturan:
- **Satu `class T` Tunggal (Pinned):**
  - Menyimpan data/state dan menyediakan **seluruh method publik** secara langsung (tanpa `namespace handle` terpisah).
  - Konstruktor `private` (hanya bisa dipanggil Factory via `friend`).
  - Destruktor `public noexcept`.
  - Bersifat *pinned* — copy dan move dihapus dengan alasan C++26 (`= delete("...")`).
- **Caller-Owned `Handle<T>` (`std::unique_ptr<T>`):**
  - Alias di `aru.core:base.Handle`: `template <typename T> using Handle = std::unique_ptr<T>;`.
  - Factory `createT(...)` mengembalikan `aru::base::Result<aru::base::Handle<T>>` (`std::expected<Handle<T>, Error>`).
  - Pemanggil memegang ownership penuh melalui RAII, sehingga destruksi otomatis berjalan dalam urutan deklarasi terbalik.
- **Objek Non-Creatable Milik Parent (`Queue`, `Adapter`):**
  - Tidak dibuat dengan `create*`; tetap dikembalikan sebagai referensi non-owning (`T&` / `const T&`).

#### Contoh Pola C++26 (`Instance` & `Device`)

```cpp
// engine/modules/core/graphics/device.cppm
module;
#include <cstdint>
#include <memory>

export module aru.core:graphics.Device;

import :base.Handle;

export namespace aru::graphics {
    class Instance;

    class Device {
        void*    native_handle{};  // handle backend disimpan opaque agar header eksternal tidak bocor
        uint32_t queue_family{};

        Device(void* raw_device, uint32_t family_index) noexcept;

        friend class Instance;

        public:
        ~Device() noexcept;

        Device(const Device&)            = delete("Pinned engine object; manage via Handle<T>");
        Device& operator=(const Device&) = delete("Pinned engine object; manage via Handle<T>");

        Device(Device&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Device& operator=(Device&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        void waitIdle() const noexcept;
    };

    using DeviceHandle = aru::base::Handle<Device>;
}
```

```cpp
// engine/modules/core/graphics/instance.cppm
module;
#include <cstdint>
#include <expected>

export module aru.core:graphics.Instance;

import :base.Error;
import :base.Handle;
import :graphics.Device;

export namespace aru::graphics {
    struct DeviceCreateDesc {
        uint32_t adapter_index{};
    };

    class Instance {
        void* native_handle{};

        explicit Instance(void* raw_instance) noexcept;

        public:
        ~Instance() noexcept;

        Instance(const Instance&)            = delete("Pinned engine object; manage via Handle<T>");
        Instance& operator=(const Instance&) = delete("Pinned engine object; manage via Handle<T>");

        Instance(Instance&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
        Instance& operator=(Instance&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

        [[nodiscard]] aru::base::Result<DeviceHandle> createDevice(const DeviceCreateDesc& desc);
    };

    using InstanceHandle = aru::base::Handle<Instance>;
}
```

> **Catatan Urutan Hidup (Lifetime):** Karena kepemilikan `Handle<T>` dipegang oleh pemanggil (caller-owned RAII), pastikan anak (mis. `DeviceHandle`, `SwapchainHandle`, `SurfaceHandle`) dideklarasikan **setelah** induk (`InstanceHandle`, `WindowHandle`, `ContextHandle`) agar hancur lebih dulu secara deterministik.

### 4.2 Resource GPU Dinamis — `ResourcePool<Data>` + `GenerationalHandle`

Digunakan untuk resource GPU yang jumlahnya banyak dan dibuat/dihancurkan secara dinamis:
- `Buffer`, `Image`, `ImageView`, `Sampler`, `Shader`, `Pipeline`, `DescriptorSet`

Struktur konseptual:
- `GenerationalHandle<Tag>`: pasangan `{ uint32_t index; uint32_t generation; }`.
- `ResourcePool<Data, Tag>`: menyimpan slot data dalam penyimpanan kontigu + array `generation` + free-list.
- Saat resource dihancurkan: resource Vulkan dilepas (atau dijadwalkan *deferred destruction* sesuai timeline semaphore), `generation` slot dinaikkan, lalu slot dikembalikan ke free-list.
- Setiap akses dengan handle lama otomatis terdeteksi tidak valid (`slot.generation != handle.generation`), mencegah *use-after-free* dan *ABA bug*.

### 4.3 Tipe Ringan / Value Types

Digunakan untuk data kecil bebas heap allocation:
- Tipe matematika (`Vec2/3/4`, `Mat3/4`, `Quat`), struct deskripsi (`*Desc`), event payload, `enum class : uint32_t` + `*FlagBits`.
- Tidak memakai `Handle<T>` maupun `ResourcePool`.

### 4.4 Urutan Destruksi Deterministik

Parent bertanggung jawab menghancurkan seluruh anak dalam **urutan terbalik** sebelum melepaskan handle native miliknya sendiri:
1. `Device` menunggu idle (`waitIdle`) dan menghancurkan resource pool, `Swapchain`, `CommandPool`, `Pipeline`, `Buffer`, `Image`, lalu `vkDestroyDevice`.
2. `Instance` menghancurkan seluruh `DeviceOwner`, `Surface`, debug messenger, lalu `vkDestroyInstance`.
3. `Window` dan `Context` hanya dihancurkan **setelah** `Surface` dan `Instance` selesai dihancurkan.

### 4.5 Zero Exceptions & Zero Virtualism

Untuk menjaga prediktabilitas performa, ukuran biner, dan alur kontrol yang eksplisit di seluruh layer engine:

- **Zero Exceptions:** Penggunaan `throw`, `try`, dan `catch` dilarang. Aturan ini ditegakkan langsung oleh compiler melalui flag `-fno-exceptions` (GCC). Seluruh kegagalan yang dapat dipulihkan wajib dikembalikan melalui `aru::base::Result<T>` (`std::expected<T, Error>`) dan `aru::base::makeUnexpected(...)`.
- **Zero Virtualism & Tanpa RTTI:** Penggunaan `virtual`, vtable, inheritance polimorfik, `dynamic_cast`, maupun type-erasure ber-overhead seperti `std::function` dilarang. RTTI dinonaktifkan lewat `-fno-rtti` (GCC).
- **Compile/Link-Time Polymorphism:** Abstraksi lintas platform menggunakan **satu interface `.cppm` konkret** yang seragam di semua OS, dipasangkan dengan unit implementasi `.cpp` spesifik platform yang dipilih langsung oleh CMake pada waktu build (mis. `if(WIN32)` memilih `engine/sources/core/windowing/win32/*.cpp`).

---

## 5. Arsitektur Platform Abstraction (`aru.core:windowing.*`)

- **Interface OS-Agnostic (`.cppm`):** Mendefinisikan `Context`, `Window`, `WindowDesc`, `Event` (resize, close, minimize, focus, key, mouse), `InputState`, dan `DynLib` tanpa menyebut `HWND`, `HINSTANCE`, `HMODULE`, atau tipe Linux.
- **Implementasi Per-OS (`.cpp`) via Compile/Link-Time Polymorphism:**
  - `engine/sources/core/windowing/win32/` — Backend Windows native menggunakan **Unicode (`...W`) APIs**, konversi UTF-8 ↔ `std::wstring`, dan penanganan DPI / resize / minimize yang rapi.
  - `engine/sources/core/windowing/linux/` *(Phase 12 — Multi-Target Portability)* — Backend Linux (Wayland/X11) di balik interface `.cppm` yang sama.
- **Jembatan ke Vulkan Surface:** `Window` menyediakan deskriptor *native surface* bertipe opaque/tagged (`NativeSurfaceHandle`) yang hanya dikonsumsi oleh `aru.core:graphics.Surface` di unit implementasi `.cpp` platform terkait.
- **CMake Platform Selection:** Hanya file `.cpp` backend OS aktif yang dikompilasi ke target `aru.core` (tanpa class abstrak `virtual` maupun factory dinamis).

Referensi API lengkap tersedia di [docs/api/windowing.md](api/windowing.md).

---

## 6. Arsitektur Graphics / RHI — Vulkan 1.3/1.4 Modern (`aru.core:graphics.*`)

### Fitur Inti yang Ditargetkan
- **Dynamic Function Loader:** Memuat `vulkan-1.dll` (Windows) / `libvulkan.so.1` (Linux) lewat `aru::windowing::DynLib`, lalu me-resolve fungsi global, instance, dan device tanpa menautkan `vulkan-1.lib`.
- **Dynamic Rendering (Vulkan 1.3):** Tanpa `VkRenderPass` dan `VkFramebuffer` legacy; pass rendering dideklarasikan langsung saat recording command buffer.
- **Synchronization2 (Vulkan 1.3):** Menggunakan pipeline barrier2 dan `vkQueueSubmit2` agar transisi layout dan dependency memory lebih jelas serta minim bug.
- **Timeline Semaphores:** Pelacakan kemajuan GPU lintas frame untuk *frames-in-flight*, *deferred destruction* resource GPU, serta *safe pipeline hot-swap* via `deferDestroyPipeline` (pipeline baru dikompilasi penuh terlebih dahulu; pipeline lama dipensiunkan setelah nilai timeline tercapai dan tetap utuh bila kompilasi gagal).
- **Buffer Device Address & Descriptor Indexing / Bindless (bertahap Phase 4–5):** Mengurangi overhead binding descriptor saat jumlah sprite/mesh meningkat.
- **Validation Layers (Debug Build):** Aktif otomatis pada konfigurasi Debug jika tersedia di Vulkan SDK; target kualitas wajib **0 validation errors**.

### Alur Render Target Jangka Menengah
- **Phase 3:** `Instance` → `Surface` → `Adapter` → `Device` → `Queue` → `Swapchain` → `CommandPool/Buffer` → `Sync` (*Clear Screen*).
- **Phase 4:** Dynamic Rendering + `Shader` + `Buffer` + `Pipeline` (*First Triangle* & *Textured Quad*).
- **Phase 5:** `Image`/`Sampler` + Bindless Descriptor + `aru.renderer:render2d.*` (Sprite Batching & Camera2D).
- **Phase 6:** Depth Buffer + `aru.renderer:graph.*` (Frame Graph) + `aru.renderer:render3d.*` (Mesh, PBR Lighting dasar, Camera3D).

---

## 7. Struktur Direktori Target (Untuk Dieksekusi Mulai Langkah 2)

```text
arunimesta/
├── AGENTS.md                       # Protokol orkestrasi & aturan kerja
├── CMakeLists.txt                  # Root build (Langkah 2)
├── CMakePresets.json               # Preset GCC / Clang / MSVC
├── .clang-format                   # Formatting selaras templates/
├── .clang-tidy                     # Aturan static analysis
├── .clangd                         # Konfigurasi LSP clangd
├── templates/                      # Boilerplate resmi C++26 module
│   ├── class/class
│   ├── enum/enum
│   └── function/function
├── docs/
│   ├── architecture.md             # Dokumen ini
│   ├── vision.md                   # Visi produk, 4 pilar, & strategi multi-target
│   ├── ui-editor-architecture.md   # Cetak biru aru.ui, aru.editor, wireframe, & ThemeTokens
│   ├── roadmap.md                  # Roadmap Engine Runtime (Phase 0–12)
│   ├── coding-style.md             # Konvensi kode & anatomi file
│   ├── building.md                 # Panduan build, preset CMake, & test
│   └── api/
│       ├── base.md                 # Referensi API aru.core:base.*
│       ├── math.md                 # Referensi API aru.core:math.*
│       ├── windowing.md            # Referensi API aru.core:windowing.*
│       ├── graphics.md             # Referensi API aru.core:graphics.* (Phase 3A–6B)
│       ├── renderer.md             # Referensi API aru.renderer (RenderGraph, render2d, render3d)
│       ├── engine.md               # Referensi API aru.engine (App, Behavior, Scene ECS 2.0, Collision, Serializer, Asset)
│       ├── ui.md                   # Referensi API aru.ui (opsional, headless)
│       └── editor.md               # Referensi API aru.editor (Types, SpriteMicroEditor, ViewportInteraction, Workspace)
├── engine/                         # Library runtime (`aru.core`, `aru.renderer`, `aru.engine`, `aru`) + tooling opsional (`aru.ui`, `aru.editor`)
│   ├── CMakeLists.txt
│   ├── headers/                    # Header internal privat non-publik (isolasi OS/GPU/third-party)
│   │   ├── core/
│   │   │   ├── windowing/win32/    # win32_internal.hpp
│   │   │   └── graphics/vulkan/    # vulkan_internal.hpp, vma_internal.hpp
│   │   └── renderer/               # stb_image_bridge.hpp
│   ├── modules/                    # Module interface units (.cppm)
│   │   ├── aru.cppm                # export module aru; (facade runtime publik: aru.core, aru.renderer, aru.engine — 0 byte tooling)
│   │   ├── core/
│   │   │   ├── lib.cppm            # export module aru.core;
│   │   │   ├── base/               # aru.core:base.*
│   │   │   ├── math/               # aru.core:math.*
│   │   │   ├── windowing/          # aru.core:windowing.*
│   │   │   └── graphics/           # aru.core:graphics.*
│   │   ├── renderer/               # aru.renderer:*
│   │   ├── engine/                 # aru.engine:* (App, Behavior, Scene, Serializer, Asset)
│   │   ├── ui/                     # (opsional) aru.ui:* — di luar facade aru
│   │   └── editor/                 # (opsional) aru.editor:* (Types, SpriteMicroEditor, ViewportInteraction, Workspace) — di luar facade aru
│   └── sources/                    # Implementation units (.cpp)
│       ├── core/
│       │   ├── base/
│       │   ├── windowing/
│       │   │   └── win32/          # Backend Win32 Unicode (...W)
│       │   └── graphics/
│       │       └── vulkan/         # Backend Vulkan 1.3/1.4 & VMA
│       ├── renderer/               # Implementasi aru.renderer & stb_image_impl.cpp
│       ├── engine/                 # Implementasi aru.engine (app, behavior, scene, serializer, asset)
│       ├── ui/                     # (opsional) Implementasi aru.ui
│       └── editor/                 # (opsional) Implementasi aru.editor (sprite_micro_editor, viewport_interaction, workspace)
├── apps/
│   ├── sandbox/                    # Executable demo & smoke test runtime (0 byte tooling)
│   │   ├── CMakeLists.txt
│   │   └── sources/                # main.cpp
│   └── editor/                     # aru_editor.exe — host GUI Editor
│       ├── CMakeLists.txt
│       ├── headers/                # font_ttf.hpp, font8x16.hpp, png_exporter.hpp, process_launcher.hpp, shader_compiler.hpp
│       └── sources/                # main.cpp, stb_truetype_impl.cpp, stb_image_write_impl.cpp
├── tests/                          # Automated unit tests
├── shaders/                        # Source shader Slang (.slang -> SPIR-V / multi-target)
└── assets/                         # Aset & logo proyek
```

---

## 8. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Aturan orkestrasi *human-in-the-loop* & Definition of Done
- [vision.md](vision.md) — Visi produk, 4 pilar keunikan, & prinsip 1 codebase multi-target
- [ui-editor-architecture.md](ui-editor-architecture.md) — Cetak biru `aru.ui` & `aru.editor`, wireframe 3 mode, & kontrak `ThemeTokens`
- [roadmap.md](roadmap.md) — Urutan pengembangan Phase 0–7 & milestone verifikasi
- [coding-style.md](coding-style.md) — Konvensi penamaan, formatting, dan anatomi `.cppm` / `.cpp`
- [building.md](building.md) — Prasyarat toolchain, flag compiler, preset, & pengujian
- [api/base.md](api/base.md) — Referensi API `aru.core:base.*`
- [api/math.md](api/math.md) — Referensi API `aru.core:math.*`
- [api/windowing.md](api/windowing.md) — Referensi API `aru.core:windowing.*`
- [api/graphics.md](api/graphics.md) — Referensi API `aru.core:graphics.*` (Phase 3A–6B)
- [api/renderer.md](api/renderer.md) — Referensi API `aru.renderer` (`RenderGraph`, `render2d.*`, `render3d.*`)
- [api/engine.md](api/engine.md) — Referensi API `aru.engine` (`App`, `Scene`, `Serializer`, `Asset` — Phase 7A)
- [api/ui.md](api/ui.md) — Referensi API `aru.ui` (opsional, *headless*)
- [api/editor.md](api/editor.md) — Referensi API `aru.editor` (`Types`, `SpriteMicroEditor`, `ViewportInteraction`, `Workspace`)
