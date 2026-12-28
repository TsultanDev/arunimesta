# Arsitektur `aru.ui` & `aru.editor` — Arunimesta Engine

Dokumen ini adalah cetak biru resmi untuk **Opsi A — Hybrid Custom Zero-Virtualism UI** (*Declarative Build per Frame + Retained Persistent State*, modul `aru.ui`) dan ***Modular Workspace Shell*** (`aru.editor` + `apps/editor`) di **Arunimesta Engine**. Seluruh rancangan mematuhi [Visi Produk](vision.md), [Arsitektur Besar](architecture.md), [Coding Style](coding-style.md), dan kontrak kerja [AGENTS.md](../AGENTS.md).

---

## 1. Keputusan Desain & Batas Modul

### Mengapa Custom Zero-Virtualism UI (Opsi A — Hybrid)?
- **Paradigma Terkunci — Opsi A Hybrid (*Declarative Build per Frame + Retained Persistent State*):** Arunimesta **tidak** memakai OOP *retained-mode* klasik berbasis hirarki widget `virtual void draw()`:
  - ***Retained persistent state*** disimpan di dalam `UiContext` (pohon docking, *scroll offset*, tab aktif, fokus, teks input, rasio splitter, *pan/zoom* serta posisi node pada *node graph*) memakai array datar kontigu / `aru::base::ResourcePool`.
  - ***Declarative 2-pass layout tree*** (`std::vector<LayoutNode>`: `measure → arrange → clipRect → UiDrawList`) dibangun ulang secara cepat pada setiap frame aktif — tanpa `virtual` dan tanpa alokasi heap per widget.
- **Selaras 100% dengan Fondasi Engine:** Bebas C++ exceptions, bebas `virtual`/vtable, bebas RTTI, bebas `std::function`, dan berbasis data kontigu (*data-oriented*) — selaras dengan `aru.core`.
- **Teruji *Headless* Sejak Hari Pertama & *Decoupling* Arsitektural:** Frasa **"tanpa API grafis di dalam `aru.ui`"** berarti ***architectural decoupling*** semata — `aru.ui` hanya menghasilkan **`UiDrawList` independen GPU** sehingga layout, hit-testing, fokus, navigasi keyboard, *node graph*, dan tema dapat diuji penuh lewat CTest tanpa membuka window maupun menginisialisasi Vulkan. **Rendering aktual tetap berjalan penuh di GPU via Vulkan** (`aru.core:graphics.*` + shader Slang **SDF/MSDF**) pada Phase 5C di luar modul `aru.ui`.
- **Siap Mendukung *Visual Behavior* & *Render Graph Inspector*:** Primitif *Node/Graph Canvas* dan *Viewport Slot* menjadi warga kelas satu sejak desain awal, bukan tempelan di atas library UI immediate-mode generik.
- **Pemisahan Total Tooling vs Runtime:** UI tooling dan Editor berada di **luar** facade publik `aru`, sehingga aplikasi game rilis membawa **0 byte** kode Editor maupun widget tooling.

> **Fokus Awal:** Pada tahap ini `aru.ui` difokuskan untuk **Tooling UI** (`apps/editor`). Arsitektur *draw list* dan token desain tetap dijaga bersih agar kelak dapat dievaluasi untuk kebutuhan *In-Game UI* tanpa merombak runtime inti.

### Batas Primary Module Tooling

| Primary Module | Folder Interface / Implementasi | Namespace C++ | Boleh Meng-import | Dilarang Meng-import | Masuk Facade `aru`? |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`aru.ui`** | `engine/modules/ui/` & `engine/sources/ui/` | `aru::ui` | `aru.core` (`base`, `math`, `windowing` *events/input*) | `aru.core:graphics.*`, `aru.renderer`, `aru.engine`, `aru.editor`, `apps/*` | **Tidak (0 byte di game)** |
| **`aru.editor`** | `engine/modules/editor/` & `engine/sources/editor/` | `aru::editor` | `aru.core`, `aru.ui`, `aru.renderer`, `aru.engine` | `apps/*`, detail privat backend OS/GPU | **Tidak (0 byte di game)** |
| **`apps/editor`** (`aru_editor.exe`) | `apps/editor/` | — (executable) | `aru.core`, `aru.ui`, `aru.renderer`, `aru.engine`, `aru.editor` | Detail privat backend OS/GPU | — (aplikasi tooling) |

> **Catatan Perluasan `windowing` (Phase 5C):** Saat ini `aru.core:windowing.Event` ([api/windowing.md](api/windowing.md)) menyediakan `KeyDown`, `KeyUp`, `MouseMoved`, `MouseButtonDown`/`Up`, dan `MouseScrolled`, sementara `aru.core:windowing.Context` baru menyediakan `pollEvents()` non-blocking. Pada Phase 5C akan ditambahkan dua perluasan kecil yang tetap diisolasi di `engine/sources/core/windowing/`:
> 1. Event karakter Unicode/teks (`EventType::TextInput`, serta opsional clipboard OS) untuk kebutuhan widget `InputField`.
> 2. Fungsi `waitEvents(timeoutMs)` pada `handle::Context` (`aru.core:windowing.Context`) agar Editor dapat tidur hemat daya saat *Event-Driven Idle* (lihat Bagian 3.5).

### Diagram Dependensi & Alur Frame UI

```mermaid
flowchart TB
    subgraph Runtime["Runtime Engine (Facade: aru)"]
        CoreBase["aru.core:base.* & :math.*"]
        CoreWin["aru.core:windowing.*\n(Event, InputState)"]
        CoreGfx["aru.core:graphics.*\n(Buffer, Shader, Pipeline, Image)"]
        Renderer["aru.renderer:*\n(render2d, graph, render3d)"]
        EngineMod["aru.engine:*\n(Step Loop, Scene, Asset)"]
    end

    subgraph Tooling["Tooling Layer Opsional (0 byte di rilis game)"]
        UiMod["aru.ui (namespace aru::ui)\nCore State, Layout, Widgets,\nThemeTokens, UiDrawList"]
        EditorMod["aru.editor (namespace aru::editor)\nLayer Switcher, Command Bus,\nUndo/Redo, Tool Slots"]
        EditorApp["apps/editor (aru_editor.exe)\nHost Window + Vulkan UI Pass"]
    end

    UiMod --> CoreBase
    UiMod --> CoreWin
    EditorMod --> UiMod
    EditorMod --> Renderer
    EditorMod --> EngineMod
    EditorMod --> CoreGfx
    EditorApp --> EditorMod
    EditorApp --> UiMod
    EditorApp --> CoreGfx
```

```mermaid
sequenceDiagram
    participant Win as "aru.core:windowing\n(Event & InputState)"
    participant Ui as "aru.ui\n(UiContext & Layout)"
    participant List as "UiDrawList\n(GPU-Independent)"
    participant Pass as "UI Graphics Pass\n(SDF + MSDF)"
    participant Swap as "Swapchain Present"

    Win->>Ui: "Teruskan event & state frame"
    Ui->>Ui: "Update hover/active/focus & shortcut"
    Ui->>Ui: "Hitung layout kontigu (Rect & ClipRect)"
    Ui->>Ui: "Evaluasi widget, viewport slot, & node graph"
    Ui->>List: "Emisi primitif rect, border, bezier, glyph, clip, texture"
    List->>Pass: "Upload ke GPU buffer (BDA) & rekam draw"
    Pass->>Swap: "Komposisi UI di atas/sekitar viewport texture"
```

---

## 2. Empat Lapisan Internal `aru.ui`

Seluruh partisi `aru.ui` mengikuti pola **`aru.ui:<subnamespace>.<Type>`** (atau `aru.ui:<Type>` sesuai kedalaman) dengan paradigma **Opsi A — Hybrid** (*declarative build per frame* + *retained persistent state*), aturan **Zero Exceptions**, **Zero Virtualism**, **Hybrid Ownership** ([api/base.md](api/base.md)), dan tipe standar C++ (`<cstdint>`/`<cstddef>`).

### Lapisan 1 — Core State & Input Routing
- **Data Class Pinned & Handle:** `UiContext` dimiliki lewat `aru::base::Owner<UiContext>` (memenuhi `PinnedDataClass<UiContext>`), sementara seluruh operasi publik berada pada `handle::UiContext`.
- **Identitas Widget (`WidgetId`):** Hash 64-bit stabil berbasis scope/label untuk widget *declarative* serta *generational handle* (`aru::base::GenerationalHandle<Tag>`) untuk state persisten.
- ***Retained Persistent State* (Array Kontigu / `ResourcePool`):** Menyimpan pohon docking, *scroll offset*, tab aktif, fokus, isi teks input, rasio splitter, *pan/zoom* serta posisi node pada *node graph* di dalam array datar kontigu / `aru::base::ResourcePool` agar tetap bertahan lintas frame tanpa alokasi heap per widget.
- **State Interaksi Deterministik & Petunjuk Refresh:** Melacak `hoveredId`, `activeId`, `focusedId`, status *drag* (offset awal, ambang aktivasi), navigasi keyboard (`Tab` / `Shift+Tab`, panah, `Enter`, `Escape`), tabel *shortcut* kontekstual, antarmuka *clipboard* berbasis string UTF-8, serta `UiRefreshMode` dan `FrameRefreshHint` (`Idle`, `RedrawOnce`, `Continuous`) untuk mengendalikan siklus tidur/bangun loop Editor (lihat Bagian 3.5).
- **Sumber Input Tunggal:** Mengonsumsi nilai `aru::windowing::Event` dan `aru::windowing::InputState` yang sudah di-snapshot per frame — bebas *polling* OS langsung.

### Lapisan 2 — Data-Oriented Layout Engine
- **Flat Contiguous Node Array (2-Pass Build per Frame Aktif):** Seluruh simpul layout disimpan pada `std::vector<LayoutNode>` datar (indeks `uint32_t`, anak berupa indeks *first-child* / *next-sibling* atau rentang slot) dan dibangun ulang secara cepat per frame aktif melalui pipeline **`measure → arrange → clipRect → UiDrawList`**, **tanpa** pointer pohon heap per widget, tanpa alokasi heap per widget, dan tanpa kelas dasar `virtual`.
- **Matematika Terpadu:** Menggunakan value types dari `aru.core:math.*` (`Vec2`, `Rect`, `Padding`) yang akan dibangun pada Phase 5B.
- **Mode Tata Letak Built-In (Tagged Enum, Tanpa Polimorfisme):**
  - **Flex / Stack** (horizontal & vertikal, *grow/shrink*, *gap*, *alignment*).
  - **Grid** (kolom/baris tetap atau proporsional untuk *Property Inspector*).
  - **Split** (panel dapat diubah ukurannya dengan pembatas *draggable*).
  - **Docking Tree** (tab group, *dock left/right/top/bottom/center*, dan rasio split deterministik).
- **Output Deterministik:** Setiap node menghasilkan `computedRect` dan `clipRect` hasil pemotongan hierarkis (*scissor intersection*) yang langsung dapat diverifikasi angka-angkanya di unit test *headless*.

### Lapisan 3 — Widget, Viewport & Node-Graph Primitives
Seluruh widget diekspos sebagai fungsi/struct ringan tanpa inheritance `virtual` maupun `std::function` (hasil interaksi dikembalikan langsung sebagai *return value* / struct `WidgetResult` atau ID perintah):

| Kelompok | Primitif Inti | Peran di Arunimesta Editor |
| :--- | :--- | :--- |
| **Kontainer & Navigasi** | `Panel`, `TabBar`, `DockSpace`, `ScrollRegion`, `Splitter` | Struktur workspace modular dan tata letak lintas mode |
| **Kontrol Dasar** | `Button`, `Toggle`, `Slider` (int/float), `InputField` (teks/numerik), `Dropdown` | Kontrol cepat, parameter aset, dan *Command Palette* |
| **Struktur Data** | `TreeView`, `PropertyInspector` (baris label–editor berpasangan) | Hierarki Scene, Asset Browser, & inspeksi properti komponen |
| **Slot Viewport** | **Interactive 2D/3D Viewport Slot** | Menyematkan hasil render offscreen (`textureId`) dengan meneruskan event mouse/keyboard terlokalisasi (koordinat relatif, fokus, gizmo drag) ke kamera/tool |
| **Kanvas Grafis** | **Node / Graph Canvas** | Kanvas bersama (pan, zoom, grid, kotak seleksi, port, kabel bezier, validasi koneksi) untuk **Visual Behavior** (Creator) maupun **Render Graph Inspector** (Systems) |

### Lapisan 4 — Design Tokens, Theme Contract & `UiDrawList` Backend
- **`ThemeTokens` (Pemisahan Total Visual dari Logika):** Widget **dilarang** menanam nilai warna, ukuran font, spasi, maupun radius sudut secara *hard-coded*. Seluruh properti visual dibaca dari struct value `ThemeTokens` (spesifikasi rinci di Bagian 4.2).
- **`UiDrawList` (Kontrak Independen GPU):** Berisi array datar primitif yang dihasilkan satu frame UI:
  - `rect` / `roundedRect` (dengan `cornerRadius` per sudut opsional & warna *fill*).
  - `border` (ketebalan & warna garis tepi untuk *box*, *focus ring*, dan pemisah).
  - `bezierEdge` / `polyline` (kurva koneksi pada *Node/Graph Canvas* dan kurva timeline).
  - `textGlyph` (referensi kode glyph atlas MSDF, posisi, skala, warna).
  - `clipRect` (push/pop atau rentang command dengan area *scissor* terhitung).
  - `viewportTexture` (ID tekstur opaque + UV untuk menampilkan render target 2D/3D maupun pratinjau *micro-editor*).
- **Rencana & Status Backend Render (Phase 5C – UI Visual Polish Pass):** Ketiadaan API grafis di dalam `aru.ui` adalah **pemisahan arsitektural**, bukan rendering CPU. Rendering aktual berjalan penuh di GPU via Vulkan di `apps/editor` (`shaders/ui.slang`, layout **`GpuUiPrimitive` 96 byte**) yang mengunggah buffer primitif `UiDrawList` melalui `aru.core:graphics.Buffer` (*BDA*). Setelah **UI Visual Polish Pass**, backend UI mendukung:
  - Primitif SDF baru **`GradientRoundedRect`**, **`SoftShadow`**, dan **`Icon`** (katalog **31 ikon vektor SDF analitis** `UiIconId::None=0..Check=31` tanpa aset ikon eksternal).
  - Tipografi 3 skala **`UiFontStyle`** (`Body`, `Heading`, `MonoSmall`) yang dipetakan ke **`EditorFontSet`** (3 slot atlas bindless `stb_truetype` `512×512` 2×2 oversampled, fallback `font8x16.hpp`, tetap **0 byte** di luar `apps/editor`).
  - Widget polish baru: `labelStyled`, `icon`, `tooltip`, `badge`, `segmentedControl`, `dropdown`, `beginScrollRegion`/`endScrollRegion`, `beginOverlayPanel`/`endOverlayPanel`, dan `shouldCloseOverlay`. Lihat spesifikasi lengkap di [ui-polish-spec.md](ui-polish-spec.md) dan referensi [api/ui.md](api/ui.md).

### Ilustrasi Sketsa Antarmuka `aru.ui`

Sketsa berikut hanya memperlihatkan arah desain API (bebas exceptions, bebas `virtual`/`std::function`, bebas simbol backend/OS, memakai tipe numerik standar C++):

```cpp
// Ilustrasi desain — bukan file implementasi final (ditulis pada Phase 5B).
module;
#include <cstdint>
#include <span>

export module aru.ui:Context;

import aru.core; // hanya base, math, dan windowing event/input pada implementasi final

export namespace aru::ui {
    namespace handle {
        class UiContext;
    }

    struct WidgetId {
        uint64_t value{0u};

        [[nodiscard]] constexpr bool operator==(const WidgetId&) const noexcept = default;
    };

    enum class DrawPrimitiveKind : uint32_t {
        Rect            = 0,
        RoundedRect     = 1,
        Border          = 2,
        BezierEdge      = 3,
        TextGlyph       = 4,
        ViewportTexture = 5
    };

    enum class UiRefreshMode : uint32_t {
        Auto       = 0,
        PowerSaver = 1,
        Uncapped   = 2
    };

    enum class FrameRefreshHint : uint32_t {
        Idle       = 0,
        RedrawOnce = 1,
        Continuous = 2
    };

    struct DrawRect {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};
    };

    struct DrawColor {
        float r{0.0f};
        float g{0.0f};
        float b{0.0f};
        float a{1.0f};
    };

    struct UiDrawCommand {
        DrawPrimitiveKind kind{DrawPrimitiveKind::Rect};
        DrawRect          bounds{};
        DrawRect          clipRect{};
        DrawColor         color{};
        float             cornerRadius{0.0f};
        float             thickness{1.0f};
        uint64_t          resourceHandleId{0u}; // ID opaque glyph atlas atau viewport texture
    };

    class UiContext {
        WidgetId         hoveredId{};
        WidgetId         activeId{};
        WidgetId         focusedId{};
        UiRefreshMode    activeRefreshMode{UiRefreshMode::Auto};
        FrameRefreshHint lastRefreshHint{FrameRefreshHint::RedrawOnce};

        UiContext() noexcept = default;

        friend class handle::UiContext;
        friend aru::base::Result<aru::base::Owner<UiContext>> createUiContext();

        public:
        ~UiContext() noexcept;

        UiContext(const UiContext&)            = delete;
        UiContext& operator=(const UiContext&) = delete;

        UiContext(UiContext&&) noexcept            = delete;
        UiContext& operator=(UiContext&&) noexcept = delete;
    };

    using UiContextOwner = aru::base::Owner<UiContext>;

    [[nodiscard]] aru::base::Result<UiContextOwner> createUiContext();

    namespace handle {
        class UiContext {
            aru::ui::UiContext& baseContext;

            public:
            explicit UiContext(aru::ui::UiContext& target) noexcept;

            UiContext(const UiContext&) noexcept = default;
            UiContext(UiContext&&) noexcept      = default;

            void beginFrame(float deltaSeconds) noexcept;
            void endFrame() noexcept;

            [[nodiscard]] UiRefreshMode                  refreshMode() const noexcept;
            void                                         setRefreshMode(UiRefreshMode mode) noexcept;
            [[nodiscard]] FrameRefreshHint               refreshHint() const noexcept;
            [[nodiscard]] std::span<const UiDrawCommand> drawCommands() const noexcept;
        };
    }
}
```

---

## 3. Arsitektur `aru.editor` (*Modular Workspace Shell*)

`aru.editor` bertindak sebagai cangkang workspace modular di atas `aru.ui` dan runtime engine. Empat komponen intinya:

### 3.1 *Progressive Layer Switcher* (`Creator` | `Builder` | `Systems`)
- Satu sakelar utama di *top bar* mengubah **set panel, kerapatan informasi, dan preset docking** tanpa menutup proyek maupun memuat ulang scene:
  - **`Creator`**: menyembunyikan jargon GPU/C++; menonjolkan Viewport, *Visual Behavior*, Asset Browser, dan *micro-editor* ramah pemula.
  - **`Builder`**: membuka hierarki komponen, *Property Inspector* teknis, panel modul C++23/skrip, *custom shader* Slang, dan log build.
  - **`Systems`**: membuka *Render Graph Inspector*, detail *pipeline pass*, *barrier*/sinkronisasi, *memory budget* (mengacu `MemoryStats`), serta tombol *live rebuild* pass.

### 3.2 *Command Bus* & *Transactional Undo/Redo*
Seluruh mutasi state di Editor wajib melewati **satu pipeline perintah deterministik**:

```text
[GUI Action / Shortcut / Command Palette / CLI Headless Test]
                          |
                          v
                 CommandQueue (Value)
                          |
                          v
          Validasi & Eksekusi Transaksional
            (apply -> simpan delta balik)
                          |
                          v
          Undo/Redo Ring Stack + Log Audit
```

- **Tanpa `virtual` / `std::function`:** Perintah direpresentasikan dengan *tagged command enum* + payload datar (atau tabel dispatch function pointer statis), sehingga serialisasi, pencatatan log, dan replay pengujian *headless* sangat murah dan deterministik.
- **Satu Pintu Otomasi:** Karena tombol GUI, *Command Palette* (`Ctrl+P` / `Ctrl+Shift+P`), dan skrip uji CTest menembakkan perintah yang identik, fitur Editor mudah diuji tanpa simulasi klik mouse rapuh.

### 3.3 *Target Build Profile Switcher*
- Selector di *top bar* memilih target proyek:
  - **`Desktop Vulkan (Dedicated)`** — seluruh kapabilitas Vulkan 1.3/1.4 aktif (BDA, *dynamic push constants*, *timeline pass* penuh).
  - **`Portable (Vulkan + WebGPU-ready)`** — memvalidasi penggunaan fitur terhadap irisan portabel dan memberi lencana/peringatan eksplisit **`Vulkan-only`** pada node, material, atau pass grafis yang tidak didukung profil WebGPU (lihat [vision.md](vision.md)).

### 3.4 *Modular Tool Slots*
Editor mengelola slot panel terisolasi agar fitur dapat ditambahkan atau dilepas bertahap per fase:
1. **Scene & Viewport Slot** — kanvas 2D/3D utama, kontrol transform/kamera, overlay metrik ringan.
2. **Inspector Slot** — `PropertyInspector` kontekstual mengikuti objek, aset, node, atau pass grafis yang dipilih.
3. **Visual Behavior Slot** — instance `Node/Graph Canvas` untuk alur logika tanpa sintaks bagi pemula.
4. **In-Engine Asset Micro-Editors Slot** — tab kontekstual pasang-lepas (sprite/2D, 3D blockout/UV, material/shader Slang, timeline animasi).
5. **Graphics Pipeline / Graph Inspector Slot** — instance `Node/Graph Canvas` + panel detail pass, resource lifetime, dan *memory budget* untuk developer profesional.

### 3.5 Kebijakan Refresh Rate (Hz / FPS) UI & Editor

Agar Editor tetap responsif pada monitor *high-refresh* sekaligus hemat daya saat pengguna diam membaca kode atau mengatur aset, `apps/editor` memadukan `UiRefreshMode` dan `FrameRefreshHint` (Bagian 2) dengan `PresentMode` swapchain ([api/graphics.md](api/graphics.md)) serta `waitEvents(timeoutMs)` pada `aru.core:windowing.Context`:

| Mode (`UiRefreshMode`) | Target / Perilaku Frame | Mekanisme Platform & Swapchain | Kasus Pakai Utama |
| :--- | :--- | :--- | :--- |
| **`Auto`** *(Default)* | ***Event-Driven Idle*** (~0 FPS saat diam) + ***Native Monitor VSync*** (60 / 120 / 144 / 240 Hz mengikuti monitor) saat ada interaksi aktif (*drag*, *pan/zoom*, animasi UI) atau Viewport berada di *Play / Live Preview Mode* | Tidur menunggu event OS via `waitEvents(timeoutMs)` saat `refreshHint() == Idle`; menggambar 1 frame saat `RedrawOnce`; *present* sinkron monitor via `PresentMode::Fifo` saat `Continuous` | Penggunaan harian *Creator*, *Builder*, dan *Systems* |
| **`Power Saver`** | ***Fixed Cap*** (mis. 60 Hz) untuk membatasi beban GPU/baterai | Tidur saat `Idle` dan pembatas interval frame tetap saat *Play Mode* aktif di laptop berlayar *high-refresh* | Bekerja mobile / baterai di laptop layar 120–240 Hz |
| **`Uncapped`** | Tanpa batas VSync monitor (FPS setinggi kemampuan GPU) | `PresentMode::Mailbox` atau `PresentMode::Immediate` (otomatis *fallback* ke `PresentMode::Fifo` bila tidak didukung driver) | Profiling & *benchmarking* GPU di *Systems Mode* |

- **Semantik `FrameRefreshHint`:** Pada akhir setiap `endFrame()`, `handle::UiContext::refreshHint()` melaporkan salah satu dari tiga status:
  - `Idle` — tidak ada perubahan state maupun animasi aktif; host boleh memanggil `waitEvents(timeoutMs)` dan melewatkan build layout serta submit GPU hingga event berikutnya tiba.
  - `RedrawOnce` — ada perubahan state diskrit (mis. klik tombol, *resize*, *command undo/redo*) yang memerlukan tepat satu render ulang sebelum kembali ke `Idle`.
  - `Continuous` — interaksi berkelanjutan (*drag* slider/splitter, *pan/zoom* kanvas), transisi animasi UI, atau Viewport *Play / Live Preview Mode* sedang berjalan sehingga host merender tiap siklus refresh aktif.
- ***Fixed-Timestep Decoupling*:** Laju `tick(dt)` simulasi game tetap berjalan pada ***fixed timestep*** yang sepenuhnya independen dari FPS UI maupun *refresh rate* monitor (60/120/144/240 Hz atau *idle*), sehingga hasil fisika dan gameplay tetap deterministik di semua mode.

### 3.6 Modularitas `aru.editor:Panels` & `EditorLayoutConfig` *(Selesai — UI Visual Polish Pass)*
Untuk menjaga kode workspace tetap ringkas dan *TopBar* bersih:
- Implementasi `aru.editor` telah dipecah menjadi:
  - **`aru.editor:Panels`** ([panels.cppm](../engine/modules/editor/panels.cppm) & [panels.cpp](../engine/sources/editor/panels.cpp)) — 9 fungsi builder panel modular (`buildMainMenuBar`, `buildTopBar`, `buildEditorSettingsSection`, `buildSettingsPopover`, `buildLeftPanel`, `buildViewportPanel`, `buildInspectorPanel`, `buildBottomDockPanel`, `buildStatusBar`).
  - [workspace_commands.cpp](../engine/sources/editor/workspace_commands.cpp) — handler `CommandHistory`, `initEditorWorkspace()`, mutasi ECS/*Visual Behavior*/sprite/material, dan persistensi `.arucsn`.
  - [workspace.cpp](../engine/sources/editor/workspace.cpp) — orkestrator ringkas `buildEditorWorkspace()` (`65` baris).
- **`ControlPlacement` & `EditorLayoutConfig`** (`aru.editor:Types`) mengendalikan penempatan kontrol secara data-driven: secara default **`Refresh Rate` (`Auto / 60Hz / Uncapped`)** dan **`Theme` (`Dark / Wireframe`)** berada di **popover `Settings`** (ikon gear di kanan `TopBar`), sementara profil **`Portable / Vulkan`** tetap di `TopBar`. Popover menyediakan toggle langsung (*Show Refresh in TopBar* & *Show Theme in TopBar*) untuk memindahkannya tanpa restart. Detail lengkap di [api/editor.md](api/editor.md) dan [ui-polish-spec.md](ui-polish-spec.md).

---

## 4. Alur Desain UI/UX Standar (`Wireframe → Mockup → Implementasi`)

Agar struktur alur kerja matang sebelum mengunci estetika visual, setiap layar Editor melewati tiga tahap berurutan: **Wireframe → Mockup → Implementasi**.

### 4.1 Tahap 1 — Wireframe (Struktur & Alur Kerja)

#### A. Creator Mode (Ramah Pemula — *Zero-Syntax Entry*)

```text
+-----------------------------------------------------------------------------+
| [ARU]  File  Edit  Assets     [Creator* | Builder | Systems]   [Portable v] |
|                               [ > Play ] [ || Pause ] [ Search Cmd ]        |
+------------------+-------------------------------------+--------------------+
| OBJECTS / SCENE  |  VIEWPORT (2D / 3D)                 | PROPERTIES         |
| + Add Object     |                                     | Selected: Player   |
| - Level 1        |   [Move] [Rotate] [Scale] [Grid]    |                    |
|   * Player       |                                     | Position  (x, y)   |
|   * Coin         |             ( o )                   | Sprite    [Edit..] |
|   * Camera       |        =====-----=====              | Color     [##### ] |
|                  |                                     | Speed     [--*---] |
+------------------+-------------------------------------+--------------------+
| [ Assets ] [ Visual Behavior* ] [ Sprite Micro-Editor ] [ Timeline ]        |
|   [ When: Key Right ] ---> [ Move X: +Speed ] ---> [ Play Anim: Walk ]      |
+-----------------------------------------------------------------------------+
| Status: Ready  |  Profile: Portable (Web-Ready)  |  0 Warnings              |
+-----------------------------------------------------------------------------+
```

#### B. Builder Mode (Gameplay, Komponen Kustom, & Shader)

```text
+-----------------------------------------------------------------------------+
| [ARU]  File  Edit  Build      [Creator | Builder* | Systems]   [Vulkan v]   |
|                               [ > Play ] [ Build Mod ] [ Ctrl+P Palette ]   |
+------------------+-------------------------------------+--------------------+
| HIERARCHY        |  VIEWPORT       | SHADER / SCRIPT   | INSPECTOR          |
| - World          |                 |                   | Entity: Torch      |
|   * Player       |     /_\         | fn vsMain(...)    | - Transform        |
|   * Torch        |    /___\        | fn fsMain(...)    | - Light (Warm)     |
|   * Ground       |                 | [Compile Slang]   | - CustomComponent  |
|                  |                 |                   |   ParamA  [ 1.25 ] |
+------------------+-----------------+-------------------+--------------------+
| [ Assets ] [ Modules & Scripts ] [ Console / Logs* ] [ Shader Errors ]      |
| [INFO] [Shader] Compiled torch.slang -> SPIR-V (0 errors)                   |
| [INFO] [Scene]  Command 'SetComponentParam' applied (Undo stack: 14)        |
+-----------------------------------------------------------------------------+
| Status: 60 FPS  |  Profile: Desktop Vulkan  |  [!] 1 Vulkan-only shader     |
+-----------------------------------------------------------------------------+
```

#### C. Systems / Graphics Mode (Membuka Kap Mesin — *Render Graph & Memory*)

```text
+-----------------------------------------------------------------------------+
| [ARU]  File  Debug  Profile   [Creator | Builder | Systems*]   [Vulkan* v]  |
|                               [ Capture ] [ Reload Passes ] [ Mem Budget ]  |
+------------------+-------------------------------------+--------------------+
| PASS / RESOURCES |  RENDER GRAPH CANVAS                | PASS INSPECTOR     |
| Passes:          |                                     | Pass: MainForward  |
| > Clear / Setup  |  [DepthPre] --> [MainForward]       | API: Vulkan-only   |
| > MainForward*   |                     |               | Target: B8G8R8A8   |
| > UiComposite    |                     v               | Load: Clear        |
| Buffers:         |   [UiDrawList] -> [UiComposite]     | Store: Store       |
| - VertexBDA (4K) |                     |               | Sync2 Barriers: 2  |
| - UiBuf   (64K)  |                     v               | [Edit Slang Pass]  |
|                  |              [Swapchain]            | [Toggle Wireframe] |
+------------------+-------------------------------------+--------------------+
| [ Timeline / GPU Budgets* ] [ Barrier Trace ] [ Validation Log (0 err) ]    |
| Active Alloc: 3   |  VRAM: 4.2 MB / 256 MB budget  |  Deferred Queue: 0     |
+-----------------------------------------------------------------------------+
| Status: 0 Validation Errors  |  API: Vulkan 1.4  |  Frames-in-Flight: 2     |
+-----------------------------------------------------------------------------+
```

#### Dua Skenario *User Flow* Kunci

1. **Skenario (a) — *In-Engine Asset Tweak* Cepat (Creator Mode):**
   1. Pengguna mengklik objek `Player` di `OBJECTS / SCENE` atau langsung di `VIEWPORT`.
   2. Pada `PROPERTIES`, pengguna menekan tombol `[Edit..]` di baris `Sprite`.
   3. Tab **`Sprite Micro-Editor`** langsung terbuka di *bottom dock* (menggunakan slot *micro-editor* pasang-lepas) tanpa meluncurkan aplikasi eksternal.
   4. Pengguna menggeser titik pivot / mengedit piksel lalu menekan `Ctrl+S` — perubahan melewati *Command Bus* (bisa di-*Undo* dengan `Ctrl+Z`) dan **Viewport utama langsung memperbarui tampilan secara instan**.
   5. Ekspor/impor file eksternal (mis. PNG) tetap tersedia kapan saja bila pengguna ingin berpindah ke tool gambar lain.

2. **Skenario (b) — Dev Profesional Mengedit Pass Grafis (Systems Mode):**
   1. Dari proyek yang sama, engineer mengklik **`Systems`** pada *Layer Switcher* di *top bar*.
   2. `RENDER GRAPH CANVAS` menampilkan graf pass aktif (`DepthPre → MainForward → UiComposite → Swapchain`) lengkap dengan lencana **`Vulkan-only`** jika profil disetel ke *Portable*.
   3. Engineer memilih pass `MainForward`, lalu menyesuaikan `PolygonMode` / `BlendMode` / target format atau membuka file Slang di `PASS INSPECTOR`.
   4. Perubahan dicatat melalui *Command Bus*, memicu validasi *barrier* & kompilasi ulang pipeline secara aman (memanfaatkan *deferred destruction* di `aru.core:graphics.Device`), dan hasil langsung tampil tanpa menutup Editor.
   5. Jika konfigurasi baru siap dipakai ulang oleh tim konten, engineer dapat membungkusnya sebagai preset yang langsung muncul di `Creator` Mode.

### 4.2 Tahap 2 — Mockup (Visual System & Kontrak `ThemeTokens`)

Tahap *mockup* (baik dikerjakan internal maupun bersama UI/UX designer di tool desain eksternal) menghasilkan **nilai token visual** yang langsung mengisi struct `ThemeTokens` di `aru.ui` — sehingga **seluruh tampilan Editor dapat di-skin ulang 100% tanpa menyentuh kode layout maupun logika widget**.

| Kategori Token | Nama Peran / Skala | Definisi Kontrak `ThemeTokens` |
| :--- | :--- | :--- |
| **Color Roles** | `bgCanvas`, `bgPanel`, `bgElevated`, `bgInput` | Permukaan berlapis (viewport/kanvas, panel dok, popover/modal, kotak input) |
| | `textPrimary`, `textSecondary`, `textMuted`, `textOnAccent` | Hirarki keterbacaan teks & label pada tombol aksen |
| | `accentPrimary`, `accentHover`, `accentMuted` | Aksen interaktif utama, penanda mode aktif & seleksi |
| | `borderSubtle`, `borderStrong`, `borderFocus` | Pemisah panel, bingkai aktif, dan *focus ring* keyboard |
| | `statusOk`, `statusWarn`, `statusError`, `badgeVulkanOnly` | Umpan balik validasi, peringatan profil *Portable*, dan lencana fitur *Vulkan-only* |
| **Spacing Scale** (basis **4 px**) | `space1`..`space8` | `4`, `8`, `12`, `16`, `24`, `32` px (padding panel, *gap* widget, margin dok) |
| **Corner Radius** | `radiusNone`, `radiusSm`, `radiusMd`, `radiusLg`, `radiusPill` | `0`, `2`, `4`, `8`, penuh (memudahkan ganti gaya tajam teknis ↔ membulat ramah) |
| **Typography Scale** | `fontUiSm`, `fontUiBody`, `fontUiHeading`, `fontMono` | Ukuran, *line-height*, bobot, dan *family slot* terpisah untuk teks UI vs angka/shader/log monospace (atlas MSDF) |
| **Border & Elevation** | `strokeThin`, `strokeMedium`, `strokeFocus`, `shadowLevel0..2` | Ketebalan garis SDF, kontras antar lapisan dok, popover, dan node terseleksi |
| **State Tokens** | `stateHoverAlpha`, `statePressedAlpha`, `stateSelectedAlpha`, `stateDisabledAlpha` | Transparansi/modulasi seragam untuk hover, *active*, *selected*, dan *disabled* pada semua widget |

### 4.3 Tahap 3 — Pemetaan Implementasi Bertahap

| Tahap Implementasi | Fase Roadmap | Ruang Lingkup | Kriteria Selesai |
| :--- | :--- | :--- | :--- |
| **Headless Math & UI Core** | **Phase 5B** | `aru.core:math.*` (`Vec2/3/4`, `Mat3/4`, `Quat`, `Rect`), 4 lapisan `aru.ui` (`UiContext`, layout datar, widget inti, `ThemeTokens` *wireframe neutral*, `UiDrawList`), dan *Command Bus* + Undo/Redo | 100% teruji CTest *headless* tanpa window/GPU; nol simbol backend, nol exception, nol `virtual` |
| **UI Renderer & Wireframe Shell** | **Phase 5C** | `aru.core:graphics.Image` minimal (atlas font/viewport texture), Vulkan SDF + MSDF `UiDrawList` renderer, perluasan minimal pada `windowing` (`EventType::TextInput` dan `waitEvents(timeoutMs)`), serta `apps/editor` (`aru_editor.exe`) dengan *Layer Switcher*, docking, & viewport menampilkan *First Triangle* | `aru_editor.exe` interaktif & mode `--smoke` lulus, 0 Vulkan validation errors, *zero-leak*, dan **0 byte** editor di target `aru` |
| **Visual Mockup Skinning** | *Opsional paralel/pasca 5C* | Penggantian set nilai `ThemeTokens` (*wireframe neutral* → tema final dari *mockup* UI/UX) tanpa mengubah logika widget | Tema berganti mulus lewat satu definisi token |
| **Authoring & Inspector Penuh** | **Phase 6 & 7** | *Render Graph Inspector* (Systems Mode) di Phase 6; *Visual Behavior* & *In-Engine Micro-Editors* di Phase 7 | Seluruh 3 mode `Creator` / `Builder` / `Systems` fungsional *end-to-end* |

---

## 5. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Protokol orkestrasi, konvensi modul, & checklist Definition of Done
- [Visi Produk](vision.md) — 4 pilar keunikan Arunimesta & strategi 1 codebase multi-target
- [Arsitektur Besar](architecture.md) — Diagram layer runtime + tooling opsional & *hybrid ownership*
- [Roadmap Pengembangan](roadmap.md) — Jadwal Phase 5A–7 & milestone verifikasi
- [Spesifikasi UI Visual Polish Pass](ui-polish-spec.md) — Status *Implemented & Verified*, `EditorFontSet`, 31 ikon SDF, primitif 96 byte, & `EditorLayoutConfig`
- [Referensi API UI](api/ui.md) — Dokumentasi lengkap modul `aru.ui`
- [Referensi API Editor](api/editor.md) — Dokumentasi lengkap `aru.editor` & `aru.editor:Panels`
- [Referensi API Base](api/base.md) — `Owner<T>`, `PinnedDataClass`, `Result<T>`, `ResourcePool`, `GenerationalHandle`
- [Referensi API Windowing](api/windowing.md) — `Event`, `InputState`, `Window`, `Context`
- [Referensi API Graphics](api/graphics.md) — `Buffer`, `Shader`, `Pipeline`, `CommandBuffer`, `Swapchain`, `MemoryStats`
