# Roadmap UI & Aplikasi — Arunimesta Editor (Visual-First Overhaul)

Roadmap khusus ini memfokuskan pengembangan pada **perombakan tampilan antarmuka (`aru_editor.exe`) agar modern, bersih, lega, dan profesional** dengan arah visual **Arunimesta Obsidian Slate** *(selaras [assets/UI.jpeg](../assets/UI.jpeg) & [assets/icon.png](../assets/icon.png))*, diikuti pemolesan animasi GPU SDF (**Slide**, **Morph**, dan **Shared Element Transitions**) di atas UI yang sudah matang. Seluruh pekerjaan berada ketat di wilayah aplikasi/UI dan terpisah dari pengembangan runtime inti.

---

## 1. Batas Wilayah Tim & Prinsip Arsitektur

### Batas Wilayah Kerja

| Kategori | Cakupan | Status |
| :--- | :--- | :--- |
| **Wilayah UI & Aplikasi (Dalam Cakupan)** | `aru.ui` (`engine/modules/ui/`, `engine/sources/ui/`, `engine/cmake/ui.cmake`), `aru.editor` (`engine/modules/editor/`, `engine/sources/editor/`, `engine/cmake/editor.cmake`), `apps/editor/`, `shaders/ui.slang`, `tests/ui_tests.cpp`, `tests/editor_tests.cpp`, `tests/cmake/ui_editor_tests.cmake`, dan dokumentasi UI (`docs/ui-*.md`, `docs/api/ui.md`, `docs/api/editor.md`) | **Aktif dikembangkan** |
| **Wilayah Core / Runtime (Di Luar Cakupan)** | `aru.core`, `aru.renderer`, `aru.engine`, `engine/modules/aru.cppm`, `apps/sandbox/`, shader non-UI (`triangle`, `sprite2d`, `mesh3d`, `grid3d`, `gizmo3d`), serta test & dokumentasi runtime | **Tidak disentuh** |

### Prinsip Arsitektur Wajib

1. **C++26 Named Modules (GCC):** Seluruh modul UI dan Editor mengikuti konvensi `aru.ui:*` / `aru.editor:*`, `PascalCase` tipe, `camelCase` method/fungsi, `snake_case` variabel, dan inisialisasi AAA (`auto x = T{};`).
2. **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, tanpa `virtual`, tanpa RTTI, dan tanpa `std::function`. Komponen visual, animasi, dan callback dibangun dengan value types, function pointer / command ID, serta flat arrays yang ramah cache.
3. **Budget Primitif GPU Tetap 96 Byte:** Layout `GpuUiPrimitive` di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) dan [shaders/ui.slang](../shaders/ui.slang) dipertahankan tepat **96 byte** (`static_assert(sizeof(GpuUiPrimitive) == 96u)`) — warna, gradient, corner radius per sudut (`p2p3`), shadow, dan ikon/morph SDF memanfaatkan slot yang sudah ada.
4. **0% Idle CPU (Smart Auto-Refresh):** Saat ada animasi/transisi aktif, `AnimationStore` memanggil `requestContinuousRefresh()` (`FrameRefreshHint::Continuous`). Begitu seluruh animasi *settled*, sistem otomatis kembali ke `FrameRefreshHint::Idle` (`waitEvents()` ~0% CPU).
5. **Isolasi Tooling 0 Byte:** Seluruh komponen UI, editor, animasi, dan font tetap berada di luar facade runtime `aru`.

---

## 2. Arah Desain & Tema Utama (Opsi 1 — Arunimesta Obsidian Slate)

Arah tema utama adalah **Arunimesta Obsidian Slate**: studio gelap modern yang tenang di mata, berhierarki permukaan jelas, dan membuat viewport 3D/2D menonjol tajam — sementara `wireframeNeutralTheme()` tetap dipertahankan untuk mode wireframe kontras tinggi.

### Hierarki Permukaan 4 Lapisan

| Lapisan | Token Utama | Hex | Peran Visual |
| :--- | :--- | :--- | :--- |
| **Lapisan 0 — Canvas** | `bgCanvas` | `#11151B` | Latar paling dalam, bingkai viewport & celah antar panel |
| **Lapisan 1 — Panel** | `bgPanel` | `#181D25` | Permukaan utama `LeftPanel`, `RightPanel`, `BottomDock`, dan `TopBar` |
| **Lapisan 2 — Elevated / Header** | `bgPanelHeader`, `bgElevated` | `#202733` | Pita header panel, `collapsingHeader`, kartu/popover, dan menu melayang |
| **Lapisan 3 — Input / Track** | `bgInput`, `bgSegmented` | `#12161D` | Kotak input, track `segmentedControl`, input pill nilai slider (border `#2A3342`) |

### Aksen Semantik

| Peran | Hex | Penggunaan |
| :--- | :--- | :--- |
| **Primary Accent (Cyan)** | `#16A8E0` | Seleksi aktif, tombol utama, border fokus, highlight aksi |
| **Secondary Accent (Vulkan Amber)** | `#F29120` | Badge profil Vulkan, node trigger (*When: Play*), peringatan halus |
| **Warm / Material Accent (Coral)** | `#E45B32` | Node material/warna (*Tint RGB*), aksi hapus/destruktif |
| **Axis Accents (Transform XYZ)** | Merah / Hijau / Biru | Indikator sumbu `X`, `Y`, `Z` pada Inspector Transform |

---

## 3. Alur Rendering & Motion Engine

```mermaid
flowchart LR
    Begin["UiContext::beginFrame(viewport, dt)"]
    Theme["Obsidian Slate ThemeTokens (4-Layer Depth)"]
    Store["AnimationStore (Easing, Spring, FLIP)"]
    Widgets["Widgets & Editor Panels (panelHeader, colorSwatch, Chips)"]
    Check{"activeAnimationCount > 0?"}
    Cont["Continuous Refresh"]
    Idle["Settled -> Idle (0% CPU)"]
    Shader["shaders/ui.slang (96-byte SDF Renderer)"]

    Begin --> Theme
    Theme --> Store
    Store --> Widgets
    Widgets --> Check
    Check -->|"Ya"| Cont
    Check -->|"Tidak"| Idle
    Cont --> Shader
    Idle --> Shader
```

---

## 4. Ringkasan Fase (`UI-0` – `UI-6`)

| Fase | Fokus Utama | Modul / File Utama | Milestone Verifikasi | Status |
| :--- | :--- | :--- | :--- | :--- |
| **UI-0** | Sinkronisasi baseline build Editor (`ARU_BUILD_EDITOR=ON`) & verifikasi Lavapipe | `aru.ui`, `aru.editor`, `apps/editor`, `tests/ui_tests.cpp`, `tests/editor_tests.cpp` | Build Debug/Release hijau (`0` error, `0` warning), `aru_ui_tests` & `aru_editor_tests` PASS, `aru_editor.exe --smoke` exit `0` | Selesai |
| **UI-1** | Fondasi Motion Engine (`aru.ui:Animation`) — Easing, Damped Spring, Auto-Idle & Reduced Motion | `engine/modules/ui/animation.cppm`, `engine/sources/ui/animation.cpp`, `context.cppm`, `context.cpp`, `engine/cmake/ui.cmake` | Unit test deterministik *headless* easing/spring/settled/auto-idle & `reducedMotion` lulus 100% | Selesai |
| **UI-2** | **Rombak Design System, Depth & Workspace Shell** (Obsidian Slate 4-lapisan, `panelHeader()`, **4 layout presets**, TopBar, interactive `ViewportHeader` chips, Status Bar separators) | `theme.cppm`, `widgets.cppm`, `widgets.cpp`, `panels.cpp`, `workspace.cpp`, `types.cppm` | Tampilan shell jauh lebih rapi & kontras jelas, `aru_ui_tests`/`aru_editor_tests` PASS, `aru_editor.exe --smoke` exit `0` | Selesai |
| **UI-3** | **Rombak Inspector, Hierarchy & Color Authoring** (`colorSwatch()` + Color Picker popover, `sliderFloatRow()` input pill, aksen XYZ, Hierarchy selection bar + hidden dimming + SDF icon actions) | `widgets.cppm`, `widgets.cpp`, `panels.cpp`, `types.cppm` | Tombol teks warna diganti swatch visual, input pill sejajar rapi, unit test komponen baru lulus | Selesai |
| **UI-4** | **Rombak Bottom Dock, Visual Behavior Graph & Sprite Micro-Editor** (`+ Trigger ▾` / `+ Action ▾` toolbar, `graphNode` glow & `Linking` badge, colored port rings, pixel canvas + `colorSwatch()`, Console/Shader badges) | `widgets.cppm`, `widgets.cpp`, `panels.cpp`, `shaders/ui.slang` | Canvas node & pixel editor jauh lebih bersih & nyaman dipakai, `spirv-val` lulus, smoke exit `0` | Selesai |
| **UI-5** | **Animasi Halus di Atas UI Baru** (*Slide* Popover/Toast/Collapse/Scroll inertia, *Morph* elastic pill & SDF icon morph/spin, *Shared Element* FLIP Selection Glide & Color Swatch → Color Picker; **default OFF** via toggle `"UI Animations"`) | `animation.cppm`, `animation.cpp`, `context.cppm`, `widgets.cpp`, `panels.cpp`, `shaders/ui.slang` | Transisi halus tanpa flicker/clipping, `sizeof(GpuUiPrimitive) == 96u`, kembali `Idle` saat *settled* | Selesai |
| **UI-6** | **Command Palette (`Ctrl+K`), Preset Tema Tambahan (`Graphite Pro` / `Light Studio`) & Audit Visual Akhir** | `panels.cpp`, `workspace_commands.cpp`, `theme.cppm`, `apps/editor/sources/main.cpp`, `docs/api/ui.md`, `docs/api/editor.md` | Palette `Ctrl+K` responsif, preset tema halus, **0 validation errors**, **0 leaks**, docs UI sinkron | Selesai |

---

## 5. Rincian Setiap Fase

### UI-0 — Sinkronisasi Baseline Build Editor (`ARU_BUILD_EDITOR=ON`) — Selesai
- Build Debug & Release `-DARU_BUILD_EDITOR=ON` hijau (`0` error, `0` warning).
- `aru_ui_tests` & `aru_editor_tests` lulus di Debug & Release; `spirv-val --target-env vulkan1.3` lulus pada `ui.spv`.
- **Mesa Lavapipe** (`llvmpipe`, Vulkan `1.4.363`) terpasang dan `aru_editor.exe --smoke` lulus exit `0` (`valErrors=0`, `valWarnings=0`, `0` leaks).

---

### UI-1 — Fondasi Motion Engine (`aru.ui:Animation`) — Selesai
- Partisi `aru.ui:Animation` (`animation.cppm` / `animation.cpp`) aktif dengan easing library, `evaluateCubicBezier()`, damped spring solver (`SpringVec2`/`SpringRect`/`SpringColor`), tween state, dan `AnimationStore` auto-GC (`120` frame).
- Terintegrasi ke `UiContext` (otomatis `Continuous → Idle`), motion tokens di `ThemeTokens`, dan toggle **`Reduced Motion`** di popover `Settings`.
- `aru_ui_tests` **17/17 PASS**, `aru_editor_tests` **8/8 PASS**.

---

### UI-2 — Rombak Design System, Depth & Workspace Shell
- **Tujuan:** Mengubah kesan visual keseluruhan `aru_editor.exe` menjadi studio gelap profesional **Arunimesta Obsidian Slate** dengan pemisahan kedalaman 4 lapisan, header panel tegas, dan ruang napas yang nyaman.
- **Deliverable Teknis:**
  - Pembaruan palet `darkDefaultTheme()` di [engine/modules/ui/theme.cppm](../engine/modules/ui/theme.cppm) ke spesifikasi **Obsidian Slate** (`#11151B` → `#181D25` → `#202733` → `#12161D`, border `#2A3342`, aksen `#16A8E0` / `#F29120` / `#E45B32`).
  - Helper baru **`panelHeader()`** di `aru.ui:Widgets` (pita `bgPanelHeader`, ikon aksen, judul `Heading`, slot kanan opsional, garis bawah tipis) dipakai di `Objects / Scene`, `Properties`, dan `BottomDock`.
  - Perapian **TopBar & Menu Bar**: pengelompokan pill yang konsisten, spacing bernapas, kontras border halus, dan hierarki tombol utama (`Play Scene`) yang jelas tanpa terasa ramai.
  - **Interactive `ViewportHeader` Chips:** Mengubah teks status statis (`Shaded | Grid [On] | Gizmo [On]`) menjadi chip toggle interaktif yang langsung bisa diklik, dengan readout kamera (`Dist` / `Zoom`) sejajar di kanan.
  - **Status Bar Rapi:** Menambahkan pemisah vertikal tipis antar metrik (`Mode`, `Profile`, `Hint`, `FPS`, `GPU Draws`, `UI Prims`, `ValErr`) dengan indikator warna status.
  - **Feedback `splitter()`:** Garis highlight aksen saat di-hover atau di-drag agar batas panel resizable terasa responsif.
  - **4 Layout Presets (`EditorLayoutPreset`):** `Classic` (3-kolom + dock bawah), `Wide` (viewport lebar + `RightStack` kanan), `Focus` (viewport penuh + Inspector), dan `Node Studio` (dock bawah besar), tersedia di menu `Window`, dropdown `Settings`, dan chip cycle di `ViewportHeader`.
- **Verifikasi:** Build Debug/Release `0` error/`0` warning, `aru_ui_tests` & `aru_editor_tests` PASS, `aru_editor.exe --smoke` exit `0` via Lavapipe, dan tinjauan visual langsung `aru_editor.exe`.

---

### UI-3 — Rombak Inspector, Hierarchy & Color Authoring
- **Tujuan:** Meningkatkan keterbacaan dan kenyamanan interaksi harian pada panel kiri (`Objects / Scene` / `Hierarchy`) dan kanan (`Properties / Inspector`).
- **Deliverable Teknis:**
  - **Widget baru `colorSwatch()` + Popover Color Picker:** Kotak warna asli rounded dengan border/ring seleksi aktif & hover; menyediakan Color Picker ringkas (RGB/HSV/Hex) saat diklik. Menggantikan 6 tombol teks warna pada `Inspector -> Material`.
  - **Perbaikan `sliderFloatRow()` (Input Pill):** Readout nilai numerik ditempatkan di dalam kotak *input pill* (`bgInput` + `borderSubtle`, font `MonoSmall`) selaras [assets/UI.jpeg](../assets/UI.jpeg), lengkap dengan dukungan aksen warna opsional.
  - **Inspector Transform XYZ & Card Sections:** Aksen warna sumbu standar (**X = Merah**, **Y = Hijau**, **Z = Biru**) pada kontrol Transform, serta pemisahan visual rapi antar seksi `State & Playback`, `Transform`, `Material`, `Behavior Node`, dan `Graphics Pass`.
  - **Hierarchy / Scene Outliner Polish:** Indikator bar aksen tipis di sisi kiri baris terpilih, redupkan teks & ikon entitas tersembunyi (`visible == false`) ke `textMuted`, dan rapikan baris tombol `+Cube / +Pyr / +Sph / Del` memakai ikon SDF proporsional.
- **Verifikasi:** Unit test `colorSwatch`, `sliderFloatRow`, dan layout Inspector/Hierarchy di `tests/ui_tests.cpp` & `tests/editor_tests.cpp`, build Debug/Release bersih, dan smoke exit `0`.

---

### UI-4 — Rombak Bottom Dock, Visual Behavior Graph & Sprite Micro-Editor
- **Tujuan:** Membawa area kerja bawah ke kualitas visual yang setara dengan panel utama, baik di mode `Creator`, `Builder`, maupun `Systems`.
- **Deliverable Teknis:**
  - **Visual Behavior Toolbar Ringkas:** Mengelompokkan tombol rapat (`+Tick`, `+Hold`, ..., `+Vis`) menjadi dropdown/grup bersih (**`+ Trigger ▾`**, **`+ Action ▾`**, `Link`, `Unlink`, `Del`) + status visual jelas saat mode `Linking from #id`.
  - **Behavior Graph Node Card Pro:** Border highlight aksen pada node terpilih / sumber `Link`, port input/output berbentuk *ring* berwarna sesuai kategori node (Amber/Cyan/Coral), serta garis Bezier berkontras lebih baik di atas latar `DotGrid`.
  - **Sprite Micro-Editor Polish:** Frame pixel canvas berlatar checkerboard transparan halus, dan mengganti 12 tombol teks palet dengan grid **`colorSwatch()`** visual.
  - **Tab `Builder` (`Console / Shaders / Assets`) & `Systems`:** Badge status warna sejajar rapi (`[OK]`, `[ERR]`, `[Shader]`, `[Undo]`), spacing baris nyaman, dan kontras `Render Graph` lebih tegas.
- **Verifikasi:** `spirv-val --target-env vulkan1.3 shaders/ui.slang`, unit test UI/Editor lulus, build Debug/Release bersih, dan `aru_editor.exe --smoke` exit `0`.

---

### UI-5 — Animasi Halus di Atas UI Baru (*Slide*, *Morph*, *Shared Element*) — Selesai
- **Default OFF:** `EditorWorkspaceState::uiAnimationsEnabled` bernilai **`false`** secara default; dapat dihidupkan lewat toggle **`"UI Animations"`** di `Editor Settings` (otomatis memanggil `ui.setReducedMotion(!state.uiAnimationsEnabled)`).
- **Motion Engine (`aru.ui:Animation`):** Menambahkan `SharedElementSnapshot`, `animateAppear()`, `seedSharedElement()`, `animateSharedElement()`, dan `lastDeltaSeconds()` dengan auto-GC dan auto-idle.
- **Shader & Widgets:** Menambahkan rotasi & morph ikon SDF (`p0p1`) di `shaders/ui.slang` + forwarding di `main.cpp` (budget `GpuUiPrimitive` tetap **96 byte**), slide+fade pada overlay/menu/dropdown (dengan clamping vertikal aman), rotasi chevron pada `collapsingHeader`, smoothing warna `button()`/`splitter()`, smooth scroll `visualScrollY`, serta gliding pill/indicator pada `segmentedControl()` & `tabBar()`.
- **Toast & Shared Element Hero:** Menambahkan `EditorToast`, `pushEditorToast()` (maks 3 toast, non-blocking via `PanelDesc::blocksInput = false`), dan `buildToastOverlay()` di kanan bawah dengan auto-expiry ke `Idle`, serta transisi FLIP `BaseColorSwatch -> MaterialColorPickerPopover`.
- **Verifikasi:** Build Debug/Release `0` error/`0` warning, `spirv-val --target-env vulkan1.3` lulus pada `ui.spv`, `aru_ui_tests` & `aru_editor_tests` PASS (Debug & Release), dan `aru_editor.exe --smoke` exit `0` (`valErrors=0`, `valWarnings=0`, `0` leaks).

---

### UI-6 — Command Palette (`Ctrl+K`), Preset Tema Tambahan & Audit Akhir — Selesai
- **Preset Tema (`aru.ui:Theme` & `aru.editor`):** Menambahkan `graphiteProTheme()`, `lightStudioTheme()`, `lerpThemeTokens()`, serta `EditorThemePreset` (`Obsidian Slate`, `Graphite Pro`, `Light Studio`, `Wireframe`) dengan dropdown `ThemePresetDropdown` di `Editor Settings`, sinkronisasi `clearSrc` swapchain di `main.cpp`, dan *cross-fade* halus (saat `uiAnimationsEnabled == true`, otomatis kembali ke `Idle`).
- **Command Palette (`Ctrl+K`):** Overlay terpusat (`buildCommandPaletteOverlay()`) dengan 24 perintah (layout, tema, mode, scene/viewport, shader reload, animasi, settings), pencarian fuzzy (*substring + subsequence*), navigasi `Up`/`Down`, eksekusi `Enter`, dan penutupan `Escape` / klik luar.
- **Sinkronisasi Dokumentasi UI:** [docs/api/ui.md](api/ui.md) dan [docs/api/editor.md](api/editor.md) disinkronkan dengan seluruh API UI-1 s.d. UI-6.
- **Verifikasi:** Build Debug/Release `0` error/`0` warning, `spirv-val --target-env vulkan1.3` PASS, `aru_ui_tests` & `aru_editor_tests` PASS (Debug & Release), dan `aru_editor.exe --smoke` exit `0` (`valErrors=0`, `valWarnings=0`, `0` leaks).

---

## 6. Checklist Verifikasi Setiap Fase

```powershell
# Setup PATH + Lavapipe ICD untuk GPU smoke test lokal (jika hardware GPU hanya Vulkan 1.2)
$env:PATH = "C:\msys64\ucrt64\bin;C:\VulkanSDK\1.4.370.0\Bin;$env:PATH"
$env:VK_ICD_FILENAMES = "C:\msys64\ucrt64\share\vulkan\icd.d\lvp_icd.x86_64.json"

# Build Debug & Release (UI + Editor aktif)
cmake --build --preset build-debug
cmake --build --preset build-release

# Unit tests UI & Editor
ctest --test-dir build/gcc-x64-debug -R "aru_ui_tests|aru_editor_tests" --output-on-failure
ctest --test-dir build/gcc-x64-release -R "aru_ui_tests|aru_editor_tests" --output-on-failure

# Validasi shader UI (setelah perubahan shaders/ui.slang)
spirv-val --target-env vulkan1.3 build/gcc-x64-debug/shaders/ui.spv

# Smoke test & buka interaktif Editor
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke
.\build\gcc-x64-release\apps\editor\aru_editor.exe
```

Checklist wajib sebelum menutup fase:
- [x] Perubahan hanya menyentuh wilayah UI/Aplikasi (`aru.ui`, `aru.editor`, `apps/editor`, `shaders/ui.slang`, test/docs UI).
- [x] Tidak ada perubahan pada `aru.core`, `aru.renderer`, `aru.engine`, maupun `apps/sandbox`.
- [x] `sizeof(GpuUiPrimitive) == 96u` dan `shaders/ui.slang` lulus `spirv-val --target-env vulkan1.3`.
- [x] Tidak ada `virtual`, `throw`/`try`/`catch`, RTTI, atau `std::function`.
- [x] Animasi otomatis kembali ke `FrameRefreshHint::Idle` saat *settled* (dan menghormati `reducedMotion`).
- [x] Build Debug/Release hijau tanpa warning baru dan `aru_editor.exe --smoke` exit `0` tanpa validation error atau leak.

---

## 7. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Aturan orkestrasi *human-in-the-loop*, konvensi C++26, & Definition of Done
- [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md) — Desain 4 lapisan `aru.ui` & kontrak `ThemeTokens`
- [Spesifikasi UI Visual Polish Pass](ui-polish-spec.md) — Tipografi `EditorFontSet`, 31 ikon SDF, primitif 96 byte, & `EditorLayoutConfig`
- [Blueprint Alur Aplikasi](app-flow.md) — Alur `Editing` / `Previewing` / `Paused` / `Play Scene` & isolasi proses
- [Referensi API UI](api/ui.md) — Dokumentasi modul `aru.ui`
- [Referensi API Editor](api/editor.md) — Dokumentasi modul `aru.editor` & `apps/editor`
