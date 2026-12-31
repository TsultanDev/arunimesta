# Spesifikasi UI Visual Polish Pass — Arunimesta Engine

**Status:** Implemented & Verified (**UI Visual Polish Pass**)  
**Cakupan:** **Opsi A + Opsi A + Modular Layout Refactor** (penyempurnaan visual & tipografi `aru.ui`/`aru_editor.exe`, katalog ikon SDF analitis, primitif GPU 96 byte, serta pemecahan modular `aru.editor` + `EditorLayoutConfig`). *Project Hub* ditunda ke tahap berikutnya (lihat Bagian 6).

> **Hasil Verifikasi Aktual:** Build **Debug & Release** hijau (**0 error, 0 warning**), **`spirv-val` 6/6** shader lulus (`vulkan1.3`), **`ctest` 8/8 suites (76/76 unit tests PASS)**, **6/6 smoke run** keluar bersih (**0 Vulkan validation errors, 0 leaks**), serta isolasi tooling **0 byte** di `aru` & `aru_sandbox.exe`.

Dokumen ini melengkapi [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md), [Blueprint Alur Aplikasi](app-flow.md), dan [Coding Style](coding-style.md) dengan spesifikasi teknis konkret untuk implementasi bertahap (tanpa `virtual`, tanpa exceptions, tanpa RTTI/`std::function`, dan nol kebocoran simbol backend di file `.cppm`).

---

## 1. Penyelarasan Referensi Visual (`assets/UI.jpeg` & `assets/icon.png`)

Referensi visual utama adalah mockup [assets/UI.jpeg](../assets/UI.jpeg) (workspace gelap *deep slate-blue* dengan *top bar* ringkas, panel samping tegas, *segmented control*, node *Visual Behavior* bergradien lembut, dan bayangan halus) serta identitas merek [assets/icon.png](../assets/icon.png) (aksen biru-cyan dan oranye-amber Vulkan).

### Palet Dasar `darkDefaultTheme()` & Kontras `wireframeNeutralTheme()`

Nilai warna inti di [engine/modules/ui/theme.cppm](../engine/modules/ui/theme.cppm) sudah diselaraskan dengan referensi visual:

| Peran Token | `darkDefaultTheme()` | Referensi Hex / RGBA | `wireframeNeutralTheme()` |
| :--- | :--- | :--- | :--- |
| `bgCanvas` | `Color::fromRgba8(22, 26, 32, 255)` | `#161A20` (*deep slate-blue*) | `(24, 24, 24, 255)` (netral gelap) |
| `bgPanel` | `Color::fromRgba8(30, 35, 43, 255)` | `#1E232B` | `(36, 36, 36, 255)` |
| `bgElevated` | `Color::fromRgba8(39, 46, 56, 255)` | `#272E38` | `(48, 48, 48, 255)` |
| `bgInput` | `Color::fromRgba8(23, 27, 34, 255)` | `#171B22` | `(28, 28, 28, 255)` |
| `accentPrimary` | `Color::fromRgba8(10, 157, 212, 255)` | `#0A9DD4` (Cyan) | `(208, 208, 208, 255)` |
| `accentHover` / `borderFocus` | `Color::fromRgba8(38, 180, 232, 255)` | `#26B4E8` (Cyan terang) | `(232, 232, 232, 255)` / `(240, 240, 240, 255)` |
| `accentSecondary` / `badgeVulkanOnly` | `Color::fromRgba8(240, 138, 29, 255)` | `#F08A1D` (Vulkan Amber) | `(168, 168, 168, 255)` / `(112, 112, 112, 255)` |
| `accentWarm` | `Color::fromRgba8(224, 86, 43, 255)` | `#E0562B` (Coral) | `(140, 140, 140, 255)` |
| `radiusSm` / `radiusMd` / `radiusLg` | `4.0f` / `6.0f` / `8.0f` | Sudut membulat lembut | `0.0f` / `2.0f` / `2.0f` (tajam) |
| `shadowLevel1` / `shadowLevel2` | `4.0f` / `8.0f` | Elevasi menu, popover, node | `0.0f` / `0.0f` (datar) |

### Token Baru `ThemeTokens` & Helper Tipografi

Tambahan pada `ThemeTokens` di [engine/modules/ui/theme.cppm](../engine/modules/ui/theme.cppm) (nilai RGB spesifik disetel mengikuti kontras masing-masing tema tanpa mencampur logika widget):

| Token / Helper Baru | Peran di `darkDefaultTheme()` | Peran di `wireframeNeutralTheme()` |
| :--- | :--- | :--- |
| `bgTopBar` | Permukaan *top bar* & *menu bar* *slate-blue* gelap yang memisahkan header dari viewport | Abu-abu datar netral agar batas blok tetap terbaca |
| `bgPanelHeader` | Pita header `collapsingHeader` & judul panel dengan pemisahan halus dari isi panel | Abu-abu datar lebih terang tipis dengan border jelas |
| `bgSegmented` | Track *background* untuk `segmentedControl` (`Creator \| Builder \| Systems`, `Auto \| 60Hz \| Uncapped`) | Monokrom kontras tinggi tanpa aksen warna |
| `shadowColor` | Bayangan lembut `rgba(0, 0, 0, 0.45)` (`Color::fromRgba8(0, 0, 0, 115)`) untuk `SoftShadow` | Dinonaktifkan (`alpha = 0.0f`) selaras `shadowLevel1/2 = 0.0f` |
| `nodeTriggerTop` / `nodeTriggerBottom` | Gradien header node pemicu (keluarga Vulkan Amber `#F08A1D` seperti *When: Play*) | Skala abu-abu netral (tanpa saturasi) |
| `nodeTransformTop` / `nodeTransformBottom` | Gradien header node transformasi/aksi (keluarga Cyan `#0A9DD4` / `#26B4E8` seperti *Rotate*) | Skala abu-abu netral berbeda kontras |
| `nodeMaterialTop` / `nodeMaterialBottom` | Gradien header node material/warna (keluarga Coral `#E0562B` seperti *Tint RGB*) | Skala abu-abu netral berbeda kontras |
| `fontMetrics(UiFontStyle)` | Helper `const TextMetrics&` untuk memetakan `Body`, `Heading`, atau `MonoSmall` ke metrik font aktif | Identik; memakai ukuran/advance monokrom atau TTF yang di-load |

> **Kontrak Kontras Tema:** Kedua tema tetap harus mudah dibedakan secara visual. `darkDefaultTheme()` menonjolkan kedalaman *slate-blue*, aksen semantik Cyan/Amber/Coral, radius `4–8 px`, dan bayangan `rgba(0, 0, 0, 0.45)`; sementara `wireframeNeutralTheme()` tetap monokrom abu-abu, sudut tajam `0–2 px`, dan tanpa bayangan.

---

## 2. Tipografi 3 Skala (`UiFontStyle`)

Tipografi dibagi menjadi tepat 3 peran semantik melalui `enum class UiFontStyle : uint32_t` di `aru.ui`:

| Nilai `UiFontStyle` | Slot Atlas Bindless | Ukuran | Prioritas File Font (di-bake via `stb_truetype`) | Peran Utama |
| :--- | :---: | :---: | :--- | :--- |
| **`Body`** | `0` | `15 px` | 1. `assets/fonts/Inter-Regular.ttf`<br>2. `C:/Windows/Fonts/segoeui.ttf`<br>3. `C:/Windows/Fonts/arial.ttf` | Label umum, menu, baris hierarki, deskripsi widget |
| **`Heading`** | `1` | `15 px` *(Semibold)* | 1. `assets/fonts/Inter-SemiBold.ttf`<br>2. `C:/Windows/Fonts/seguisb.ttf`<br>3. `C:/Windows/Fonts/segoeuib.ttf`<br>4. `C:/Windows/Fonts/arialbd.ttf` | Judul panel, `collapsingHeader`, `tabBar`, judul `graphNode` |
| **`MonoSmall`** | `2` | `13 px` | 1. `assets/fonts/JetBrainsMono-Regular.ttf`<br>2. `C:/Windows/Fonts/consola.ttf`<br>3. `C:/Windows/Fonts/lucon.ttf` | Readout numerik `sliderFloatRow`, log konsol, status bar, diagnostik shader |

- **Isolasi Dependensi (`0 byte` di Runtime):** [apps/editor/headers/font_ttf.hpp](../apps/editor/headers/font_ttf.hpp) dan [apps/editor/sources/stb_truetype_impl.cpp](../apps/editor/sources/stb_truetype_impl.cpp) telah diperluas menjadi **`EditorFontSet`** yang menyimpan 3 atlas terpisah sesuai `UiFontStyle` (`512×512`, oversampling `2×2`, fallback bitmap `font8x16.hpp`). [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) memuat **3 slot atlas bindless** (`fontAtlases[3]` / `fontBindlessIndices[3]`) melalui `loadEditorFontSet()` dan menerapkannya lewat `applyFontMetrics()`, tetap **100% terisolasi di `apps/editor`** (`0 byte` di library `aru` maupun executable `aru_sandbox.exe`).
- **Status Aset Font Opsional:** Direktori `assets/fonts/` belum ada di repositori saat spesifikasi ini ditulis, sehingga fallback font sistem Windows (`segoeui.ttf`, `seguisb.ttf`/`segoeuib.ttf`, `consola.ttf`, dst.) langsung aktif secara otomatis; bila file `.ttf` opsional diletakkan di `assets/fonts/`, prioritas pertama akan otomatis terpakai.

---

## 3. Katalog 31 Ikon Vektor SDF (`UiIconId`)

Seluruh ikon digambar secara **analitis dengan Signed Distance Field (SDF)** langsung di [shaders/ui.slang](../shaders/ui.slang) — **0 file gambar maupun font ikon eksternal**, tetap tajam pada semua skala DPI/zoom. Terdapat sentinel `None = 0` plus **31 ikon vektor aktif (`1..31`)**:

| Nilai | Enumerator | Kelompok | Nilai | Enumerator | Kelompok |
| :---: | :--- | :--- | :---: | :--- | :--- |
| `0` | `None` | Sentinel | `16` | `Cube` | Entitas / Primitif |
| `1` | `Creator` | Layer Mode | `17` | `Pyramid` | Entitas / Primitif |
| `2` | `Builder` | Layer Mode | `18` | `Sphere` | Entitas / Primitif |
| `3` | `Systems` | Layer Mode | `19` | `Camera` | Entitas / Komponen |
| `4` | `Select` | Tool Gizmo | `20` | `Light` | Entitas / Komponen |
| `5` | `Move` | Tool Gizmo | `21` | `Sprite` | Entitas / 2D |
| `6` | `Rotate` | Tool Gizmo | `22` | `Settings` | Utilitas TopBar |
| `7` | `Scale` | Tool Gizmo | `23` | `Palette` | Tema / Material |
| `8` | `Play` | Transport / Runtime | `24` | `Refresh` | Refresh / Reload |
| `9` | `Pause` | Transport / Runtime | `25` | `ChevronRight` | Tree / Collapsing Header |
| `10` | `Stop` | Transport / Runtime | `26` | `ChevronDown` | Tree / Collapsing Header |
| `11` | `Undo` | Riwayat Command | `27` | `Plus` | Aksi Tambah |
| `12` | `Redo` | Riwayat Command | `28` | `Trash` | Aksi Hapus |
| `13` | `Eye` | Visibilitas Aktif | `29` | `Node` | Graf / Visual Behavior |
| `14` | `EyeOff` | Visibilitas Tersembunyi | `30` | `Layers` | Hierarchy / Pass |
| `15` | `Search` | Input Filter | `31` | `Check` | Toggle / Konfirmasi |

---

## 4. Primitif GPU SDF Baru (Tetap 96 Byte `GpuUiPrimitive`)

Layout `alignas(16) struct GpuUiPrimitive` di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) dan [shaders/ui.slang](../shaders/ui.slang) **dipertahankan tepat 96 byte** (`static_assert(sizeof(GpuUiPrimitive) == 96u)`):

| Field | Tipe | Ukuran (byte) | Offset |
| :--- | :--- | :---: | :---: |
| `bounds` | `float[4]` (`x, y, width, height`) | `16` | `0` |
| `clipRect` | `float[4]` (`x, y, width, height`) | `16` | `16` |
| `color` | `float[4]` (`r, g, b, a`) | `16` | `32` |
| `p0p1` | `float[4]` (payload kontekstual per `kind`) | `16` | `48` |
| `p2p3` | `float[4]` (payload kontekstual per `kind`) | `16` | `64` |
| `kind` | `uint32_t` (`DrawPrimitiveKind`) | `4` | `80` |
| `textureIndex` | `uint32_t` (slot bindless atau ID ikon) | `4` | `84` |
| `cornerRadius` | `float` | `4` | `88` |
| `thickness` | `float` | `4` | `92` |

### Pemetaan `DrawPrimitiveKind` (`0..9`)

Di [engine/modules/ui/types.cppm](../engine/modules/ui/types.cppm), nilai `0..6` sudah aktif (`Rect`, `RoundedRect`, `Border`, `BezierEdge`, `TextGlyph`, `ViewportTexture`, `DotGrid`). Tiga primitif baru (`7..9`) dan pembaruan `TextGlyph` memakai field yang sudah ada tanpa menambah ukuran struct:

| Nilai | `DrawPrimitiveKind` | Status | Pemetaan Field GPU (`GpuUiPrimitive`) |
| :---: | :--- | :--- | :--- |
| `4` | `TextGlyph` | Diperbarui | `textureIndex` memilih slot atlas bindless sesuai `UiFontStyle` (`Body = 0`, `Heading = 1`, `MonoSmall = 2`) dari `resources.fontBindlessIndices[3]`. |
| `7` | `GradientRoundedRect` | Baru | `color` = warna atas (*top*), `p0p1` = warna bawah (*bottom*, RGBA), `p2p3` = radius per sudut `(rTL, rTR, rBR, rBL)`. Dipakai misalnya untuk header `graphNode` *top-rounded*. |
| `8` | `SoftShadow` | Baru | `color` = `ThemeTokens::shadowColor`, `cornerRadius` = radius bentuk induk, `p0p1 = (offsetX, offsetY, blur, spread)`. Vertex shader `vsMain` memperluas *bounding quad* secara otomatis agar *penumbra blur* tidak terpotong tepi quad. |
| `9` | `Icon` | Baru | `bounds` = kotak ikon, `color` = warna tint, `textureIndex = uint(UiIconId)`, `thickness` = ketebalan stroke garis SDF analitis di `fsMain`. |

> **Catatan Isolasi Modul:** `aru.ui` tetap tidak menyertakan tipe/header Vulkan; pemetaan `UiFontStyle` → indeks bindless GPU aktual dilakukan pada tahap upload primitif di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp).

---

## 5. Widget Baru & Peningkatan Visual `aru.ui`

### 5.1 Widget Baru (`aru.ui:Widgets`)

| Widget / API Baru | Peran & Perilaku Inti |
| :--- | :--- |
| `labelStyled` | Merender teks dengan pilihan eksplisit `UiFontStyle` (`Body`, `Heading`, `MonoSmall`) dan peran warna opsional |
| `icon` | Menampilkan satu `UiIconId` berukuran konsisten via primitif `DrawPrimitiveKind::Icon` |
| `tooltip` | Overlay ringan terpotong layar dengan `SoftShadow` saat elemen di-hover tanpa memakan slot layout |
| `badge` | Lencana *pill* ringkas (mis. indikator status `EDIT`/`PREVIEW`/`PAUSED`, `Vulkan-only`, atau hitungan error) |
| `segmentedControl` | Grup tombol bersambung di atas `bgSegmented` dengan highlight segmen aktif & dukungan ikon |
| `dropdown` | Tombol pemilih dengan menu popover *overlay* berbayangan (`SoftShadow`) |
| `beginScrollRegion` / `endScrollRegion` | Region daftar panjang dengan *clip rect*, *mouse wheel scrolling*, dan `ScrollState` persisten di `UiContext` |
| `beginOverlayPanel` / `endOverlayPanel` | Kontainer melayang (mis. popover `Settings` dari ikon gear *TopBar*) yang digambar di *overlay pass* akhir |
| `shouldCloseOverlay` | Helper deterministik untuk menutup popover/overlay saat klik di luar area maupun tombol `Escape` |

### 5.2 Peningkatan Widget Eksisting

Seluruh penyempurnaan dilakukan langsung pada API di [engine/modules/ui/widgets.cppm](../engine/modules/ui/widgets.cppm):

| Widget Lama | Peningkatan Visual & Interaksi |
| :--- | :--- |
| `beginMenu` | Menambahkan latar `SoftShadow` pada popup menu agar terpisah tegas dari viewport/panel |
| `button` | Dukungan `icon` (`UiIconId`), `iconOnly`, `fontStyle` (`UiFontStyle`), dan `tooltip` |
| `toggle` | Menggunakan ikon SDF `UiIconId::Check` saat aktif dengan kotak indikator yang selaras tema |
| `collapsingHeader` | Menggunakan `UiIconId::ChevronRight` / `ChevronDown`, teks `UiFontStyle::Heading`, dan latar pita `bgPanelHeader` |
| `searchBox` | Menampilkan ikon `UiIconId::Search` di sisi kiri input filter |
| `sliderFloatRow` | Track berbentuk *pill*, *thumb ring* kontras, serta readout numerik memakai `UiFontStyle::MonoSmall` |
| `tabBar` | Judul tab memakai `UiFontStyle::Heading` dengan garis bawah (*underline*) aktif setebal `2 px` |
| `graphNode` | Menggabungkan `SoftShadow`, header `GradientRoundedRect` (*top-rounded*) berdasar token gradien node (`nodeTrigger*` / `nodeTransform*` / `nodeMaterial*`), ikon `UiIconId`, dan lingkaran port input/output yang rapi |

### 5.3 Dukungan `aru.core:windowing`

| Fitur | Lokasi Aktual di Repo | Status Saat Ini |
| :--- | :--- | :--- |
| `KeyCode::Delete = 64` | [event.cppm](../engine/modules/core/windowing/event.cppm), [window_win32.cpp](../engine/sources/core/windowing/win32/window_win32.cpp) | **Sudah tersedia** (`VK_DELETE` → `KeyCode::Delete`); dipakai oleh shortcut global `Delete` (Bagian 7) |
| `handle::Window::setIconRgba8(width, height, rgba8Pixels)` | [window.cppm](../engine/modules/core/windowing/window.cppm), [window_win32.cpp](../engine/sources/core/windowing/win32/window_win32.cpp) | **Diimplementasikan & dipakai** (validasi overflow-safe, *box-downsample* proporsional maks `64×64`, cleanup GDI & `DestroyIcon`); dipanggil oleh `applyEditorWindowIcon()` di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) memakai piksel RGBA8 [assets/icon.png](../assets/icon.png) untuk ikon jendela & taskbar |

---

## 6. Modularisasi `aru.editor` & `EditorLayoutConfig`

### 6.1 Pemecahan `workspace.cpp` (Stage 3 Refactor)

File implementasi monolitik `workspace.cpp` telah dipecah tanpa mengubah kontrak `aru_editor_lib` di [engine/CMakeLists.txt](../engine/CMakeLists.txt):

| Unit File | Status | Tanggung Jawab |
| :--- | :--- | :--- |
| [engine/modules/editor/panels.cppm](../engine/modules/editor/panels.cppm) (`aru.editor:Panels`) | Selesai (Stage 3) | Antarmuka deklaratif 9 fungsi builder panel (`buildMainMenuBar`, `buildTopBar`, `buildEditorSettingsSection`, `buildSettingsPopover`, `buildLeftPanel`, `buildViewportPanel`, `buildInspectorPanel`, `buildBottomDockPanel`, `buildStatusBar`) |
| [engine/sources/editor/workspace_commands.cpp](../engine/sources/editor/workspace_commands.cpp) | Selesai (Stage 3) | Handler `CommandHistory` (`cmdSetLayerMode` .. `cmdSetEntityMaterial`), record Undo/Redo, serta mutasi `.arucsn`/preview snapshot |
| [engine/sources/editor/panels.cpp](../engine/sources/editor/panels.cpp) | Selesai (Stage 3) | Implementasi widget/panel visual masing-masing slot (`Creator`, `Builder`, `Systems`) dan popover `Settings` |
| [engine/sources/editor/workspace.cpp](../engine/sources/editor/workspace.cpp) | Dirampingkan (Stage 3) | Koordinator ringkas `buildEditorWorkspace()` (`65` baris) yang merangkai antar-panel, splitter, `buildSettingsPopover()`, serta sinkronisasi tema |

### 6.2 `ControlPlacement` & `EditorLayoutConfig`

Untuk menjaga *TopBar* bersih sekaligus fleksibel, lokasi penempatan kontrol utama dikendalikan oleh data konfigurasi di `aru.editor:Types`:

```cpp
// Implementasi aktif di engine/modules/editor/types.cppm (bebas exceptions/virtual/simbol backend).
enum class ControlPlacement : uint32_t {
    SettingsPopover = 0,
    TopBar          = 1,
    Both            = 2
};

struct EditorLayoutConfig {
    ControlPlacement refreshModePlacement{ControlPlacement::SettingsPopover};
    ControlPlacement themePlacement{ControlPlacement::SettingsPopover};
    ControlPlacement profilePlacement{ControlPlacement::TopBar};
    bool             showStatusBar{true};
    bool             showViewportHeader{true};
};
```

- **Tata Letak Default Bersih:** Kontrol **`Auto / 60Hz / Uncapped`** (`refreshModePlacement`) dan **`Theme` (`Dark / Wireframe`)** (`themePlacement`) dipindahkan secara default ke **popover `Settings`** (dibuka dari tombol ikon `UiIconId::Settings` di sisi kanan *TopBar*), sementara pemilih profil **`Portable / Vulkan`** tetap di *TopBar*.
- **Toggle Penempatan Langsung:** Di dalam popover `Settings` disediakan dua toggle modular langsung — ***Show Refresh in TopBar*** dan ***Show Theme in TopBar*** — untuk mengubah `ControlPlacement` secara instan tanpa me-restart editor.
- **Ruang Lingkup Opsi A:** ***Project Hub*** (layar pemilih/pembuat proyek sebelum workspace utama) **tidak** termasuk dalam pass ini dan ditunda ke tahap berikutnya sesuai [Blueprint Alur Aplikasi](app-flow.md).

---

## 7. Peta Global Keyboard Shortcuts

Shortcut global aktif dan ditangani terpusat di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) dengan pengaman konteks fokus agar tidak membajak pengetikan di `searchBox` maupun input teks lain:

| Shortcut | Aksi | Syarat Konteks Aktif |
| :--- | :--- | :--- |
| **`Ctrl+Z`** | Undo command terakhir (`CommandHistory::undo()`) | Tidak sedang fokus input teks; aktif selama ada riwayat undo |
| **`Ctrl+Y`** / **`Ctrl+Shift+Z`** | Redo command (`CommandHistory::redo()`) | Tidak sedang fokus input teks; aktif selama ada riwayat redo |
| **`Ctrl+S`** | Simpan scene aktif ke `.arucsn` (`saveActiveScene()`) | Global saat workspace aktif |
| **`F5`** | Toggle **`Play Scene`** / **`Stop Game`** (proses terpisah `aru_sandbox.exe`) | Global saat workspace aktif (mengikuti isolasi proses [app-flow.md](app-flow.md)) |
| **`Q`** / **`W`** / **`E`** / **`R`** | Pilih tool viewport: **`Select`** / **`Move`** / **`Rotate`** / **`Scale`** | Hanya saat `PreviewState::Editing` **dan** tidak fokus input teks |
| **`Delete`** | Hapus entitas terpilih (`deleteEntity()`) | Hanya saat `PreviewState::Editing` **dan** tidak fokus input teks |

---

## Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Konvensi modul C++23, aturan nol-exception/nol-virtual, & checklist selesai
- [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md) — Desain dasar 4 lapisan `aru.ui` & `ThemeTokens`
- [Blueprint Alur Aplikasi](app-flow.md) — Siklus `Editing` / `Previewing` / `Paused` / `Play Scene` & isolasi proses
- [Coding Style](coding-style.md) — Standar penamaan, formatting, dan isolasi header/simbol backend
- [Referensi API UI](api/ui.md) — Dokumentasi eksisting modul `aru.ui`
- [Referensi API Editor](api/editor.md) — Dokumentasi eksisting modul `aru.editor`
- [Referensi API Windowing](api/windowing.md) — Dokumentasi modul `aru.core:windowing`
- [engine/modules/ui/theme.cppm](../engine/modules/ui/theme.cppm) — Definisi `ThemeTokens`, `darkDefaultTheme()`, & `wireframeNeutralTheme()`
- [engine/modules/ui/types.cppm](../engine/modules/ui/types.cppm) — Definisi `DrawPrimitiveKind` & `UiDrawCommand`
- [engine/modules/ui/widgets.cppm](../engine/modules/ui/widgets.cppm) — Deklarasi widget eksisting `aru.ui`
- [engine/modules/ui/context.cppm](../engine/modules/ui/context.cppm) — State persisten `UiContext` & `handle::UiContext`
- [engine/modules/editor/types.cppm](../engine/modules/editor/types.cppm) — `EditorWorkspaceState`, `PreviewState`, & command IDs
- [engine/modules/editor/workspace.cppm](../engine/modules/editor/workspace.cppm) — Antarmuka `aru.editor:Workspace`
- [engine/modules/editor/panels.cppm](../engine/modules/editor/panels.cppm) — Deklarasi 9 fungsi builder panel (`aru.editor:Panels`)
- [engine/sources/editor/panels.cpp](../engine/sources/editor/panels.cpp) — Implementasi panel visual & popover `Settings`
- [engine/sources/editor/workspace_commands.cpp](../engine/sources/editor/workspace_commands.cpp) — Implementasi command handlers, Undo/Redo, & persistensi `.arucsn`
- [engine/sources/editor/workspace.cpp](../engine/sources/editor/workspace.cpp) — Koordinator ringkas `buildEditorWorkspace()`
- [engine/CMakeLists.txt](../engine/CMakeLists.txt) — Registrasi target `aru_editor_lib`
- [engine/modules/core/windowing/event.cppm](../engine/modules/core/windowing/event.cppm) — `KeyCode::Delete`
- [engine/modules/core/windowing/window.cppm](../engine/modules/core/windowing/window.cppm) — `handle::Window::setIconRgba8(...)`
- [engine/sources/core/windowing/win32/window_win32.cpp](../engine/sources/core/windowing/win32/window_win32.cpp) — Implementasi Win32 `VK_DELETE` & `setIconRgba8(...)`
- [shaders/ui.slang](../shaders/ui.slang) — Shader GPU SDF UI (primitif `0..9` & katalog 31 ikon vektor analitis)
- [apps/editor/headers/font_ttf.hpp](../apps/editor/headers/font_ttf.hpp) & [apps/editor/sources/stb_truetype_impl.cpp](../apps/editor/sources/stb_truetype_impl.cpp) — Loader `EditorFontSet` 3 atlas font `stb_truetype` terisolasi di `apps/editor`
- [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) — `GpuUiPrimitive` (96 byte), 3 slot atlas bindless (`EditorFontSet`), `window.setIconRgba8(...)` dari `assets/icon.png`, & global keyboard shortcuts
- [assets/UI.jpeg](../assets/UI.jpeg) & [assets/icon.png](../assets/icon.png) — Referensi visual workspace & ikon jendela Arunimesta
