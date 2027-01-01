# Roadmap UI & Aplikasi — Arunimesta Editor

Roadmap khusus ini memfokuskan pengembangan pada **UI Aplikasi Profesional** di atas **Arunimesta Editor (`aru_editor.exe`)**, lengkap dengan sistem animasi modern berbasis GPU SDF (**Slide**, **Morph**, dan **Shared Element Transitions**). Seluruh pekerjaan dalam roadmap ini berada ketat di wilayah aplikasi/UI dan terpisah dari pengembangan runtime inti.

---

## 1. Batas Wilayah Tim & Prinsip Arsitektur

### Batas Wilayah Kerja

| Kategori | Cakupan | Status |
| :--- | :--- | :--- |
| **Wilayah UI & Aplikasi (Dalam Cakupan)** | `aru.ui` (`engine/modules/ui/`, `engine/sources/ui/`, `engine/cmake/ui.cmake`), `aru.editor` (`engine/modules/editor/`, `engine/sources/editor/`, `engine/cmake/editor.cmake`), `apps/editor/`, `shaders/ui.slang`, `tests/ui_tests.cpp`, `tests/editor_tests.cpp`, `tests/cmake/ui_editor_tests.cmake`, dan dokumentasi UI (`docs/ui-*.md`, `docs/api/ui.md`, `docs/api/editor.md`) | **Aktif dikembangkan** |
| **Wilayah Core / Runtime (Di Luar Cakupan)** | `aru.core`, `aru.renderer`, `aru.engine`, `engine/modules/aru.cppm`, `apps/sandbox/`, shader non-UI (`triangle`, `sprite2d`, `mesh3d`, `grid3d`, `gizmo3d`), serta test & dokumentasi runtime | **Tidak disentuh** |

### Prinsip Arsitektur Wajib

1. **C++26 Named Modules (GCC):** Seluruh modul UI dan Editor mengikuti konvensi `aru.ui:*` / `aru.editor:*`, `PascalCase` tipe, `camelCase` method/fungsi, `snake_case` variabel, dan inisialisasi AAA (`auto x = T{};`).
2. **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, tanpa `virtual`, tanpa RTTI, dan tanpa `std::function`. Animasi dan callback state dibangun dengan value types, function pointer / command ID, serta flat arrays yang ramah cache.
3. **Budget Primitif GPU Tetap 96 Byte:** Layout `GpuUiPrimitive` di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) dan [shaders/ui.slang](../shaders/ui.slang) dipertahankan tepat **96 byte** (`static_assert(sizeof(GpuUiPrimitive) == 96u)`) — animasi morphing dan rotasi/transisi SDF memanfaatkan slot `p0p1`, `p2p3`, `cornerRadius`, `thickness`, dan `color` yang sudah ada.
4. **0% Idle CPU (Smart Auto-Refresh):** Saat ada animasi atau transisi aktif, `AnimationStore` memanggil `requestContinuousRefresh()` sehingga `UiContext::refreshHint()` mengembalikan `FrameRefreshHint::Continuous`. Begitu seluruh animasi mencapai ambang *settled* (error posisi/kecepatan di bawah epsilon), sistem otomatis kembali ke `FrameRefreshHint::Idle` (`waitEvents()` ~0% CPU).
5. **Isolasi Tooling 0 Byte:** Seluruh komponen UI, editor, animasi, dan font tetap berada di luar facade runtime `aru`.

---

## 2. Alur Motion Engine & Shared Element

```mermaid
flowchart LR
    Begin["UiContext::beginFrame(viewport, dt)"]
    Store["AnimationStore (Easing, Damped Spring, FLIP)"]
    Widgets["Widgets & Editor Panels (Slide, Morph, SharedElementKey)"]
    Check{"activeAnimationCount > 0?"}
    Cont["requestContinuousRefresh() -> Continuous"]
    Idle["Settled -> FrameRefreshHint::Idle"]
    Cmds["UiDrawCommand (bounds, clipRect, p0p1, p2p3, color)"]
    Shader["shaders/ui.slang (96-byte SDF Renderer)"]

    Begin --> Store
    Store --> Widgets
    Widgets --> Check
    Check -->|"Ya"| Cont
    Check -->|"Tidak"| Idle
    Cont --> Cmds
    Idle --> Cmds
    Cmds --> Shader
```

---

## 3. Ringkasan Fase (`UI-0` – `UI-6`)

| Fase | Fokus Utama | Modul / File Utama | Milestone Verifikasi | Status |
| :--- | :--- | :--- | :--- | :--- |
| **UI-0** | Sinkronisasi baseline build Editor (`ARU_BUILD_EDITOR=ON`) & kompatibilitas C++26 | `aru.ui`, `aru.editor`, `apps/editor`, `tests/ui_tests.cpp`, `tests/editor_tests.cpp` | Build Debug/Release hijau (`0` error, `0` warning), `aru_ui_tests` & `aru_editor_tests` PASS, `aru_editor.exe --smoke` exit `0` | Berikutnya |
| **UI-1** | Fondasi Motion Engine (`aru.ui:Animation`) — Easing, Damped Spring, Auto-Idle & Reduced Motion | `engine/modules/ui/animation.cppm`, `engine/sources/ui/animation.cpp`, `context.cppm`, `context.cpp`, `engine/cmake/ui.cmake` | Unit test deterministik *headless* easing/spring/settled/auto-idle & `reducedMotion` lulus 100% | Terencana |
| **UI-2** | Animasi *Slide* & Micro-Interactions Pro (popover, collapsing section, dock panel, toast, splitter) | `widgets.cppm`, `widgets.cpp`, `panels.cpp`, `types.cppm` | Seluruh slide berjalan mulus, bebas clipping, dan otomatis `Idle` saat selesai | Terencana |
| **UI-3** | Animasi *Morph* (bounds/corner/color/shadow morph, sliding tab/segmented pill, SDF icon morph) | `shaders/ui.slang`, `types.cppm`, `widgets.cppm`, `widgets.cpp`, `theme.cppm` | `spirv-val` lulus, `sizeof(GpuUiPrimitive) == 96u`, transisi shape/pill/ikon tajam di semua DPI | Terencana |
| **UI-4** | *Shared Element Transitions* (Hero / FLIP Layout Engine lintas state, mode, & panel) | `animation.cppm`, `context.cppm`, `widgets.cppm`, `panels.cpp` | Transisi hero *Mode Switch*, *Selection Glide*, *Color Picker*, dan *Maximize Viewport* mulus tanpa pop | Terencana |
| **UI-5** | Upgrade Komponen UI Editor Pro (`panelHeader`, `colorSwatch` + Color Picker, Inspector XYZ, Viewport Chips, Behavior Graph polish) | `widgets.cppm`, `widgets.cpp`, `panels.cpp`, `types.cppm`, `theme.cppm` | Seluruh panel utama selaras [assets/UI.jpeg](../assets/UI.jpeg), swatch warna asli aktif, & unit test editor hijau | Terencana |
| **UI-6** | Command Palette (`Ctrl+K`), Multi-Theme Cross-Fade & Audit Performa/UX Akhir | `panels.cpp`, `workspace_commands.cpp`, `apps/editor/sources/main.cpp`, `docs/api/ui.md`, `docs/api/editor.md` | Palette `Ctrl+K` responsif, cross-fade tema halus, **0 validation errors**, **0 leaks**, `0%` idle CPU terverifikasi | Terencana |

---

## 4. Rincian Setiap Fase

### UI-0 — Sinkronisasi Baseline Build Editor (`ARU_BUILD_EDITOR=ON`)
- **Tujuan:** Memastikan seluruh target UI/Aplikasi (`aru_ui`, `aru_editor_lib`, `aru_editor.exe`) selaras penuh dengan refaktor C++26 terbaru pada runtime sebelum membangun fitur visual dan animasi baru.
- **Deliverable Teknis:**
  - Verifikasi configure & build dengan `-DARU_BUILD_EDITOR=ON` pada preset `gcc-x64-debug` dan `gcc-x64-release`.
  - Penyesuaian panggilan API runtime hanya di sisi `aru.ui`, `aru.editor`, `apps/editor`, dan test UI/editor bila ditemukan ketidakcocokan tanda tangan (`Handle<T>`, penamaan `snake_case`, `std::reference_wrapper`).
  - Memastikan seluruh unit test UI/Editor berjalan tanpa modifikasi pada folder core/runtime.
- **Contoh di `aru_editor`:** `aru_editor.exe` membuka window `1280×720`, merender 3 atlas font `EditorFontSet`, scene 3D/2D, dan popup menu dengan stabil.
- **Verifikasi:** Build Debug/Release `0` error/`0` warning, `aru_ui_tests` & `aru_editor_tests` PASS, serta `aru_editor.exe --smoke` exit `0` dengan `0` Vulkan validation errors.

---

### UI-1 — Fondasi Motion Engine (`aru.ui:Animation`)
- **Tujuan:** Membangun mesin animasi *headless*, deterministik, bebas alokasi per-frame yang tidak perlu, dan terintegrasi langsung dengan mekanisme dirty-refresh `UiContext`.
- **Deliverable Teknis:**
  - Partisi baru `aru.ui:Animation` (`engine/modules/ui/animation.cppm` & `engine/sources/ui/animation.cpp`, didaftarkan di [engine/cmake/ui.cmake](../engine/cmake/ui.cmake)).
  - **Easing Library:** `linear`, `easeOutCubic`, `easeInOutCubic`, `easeOutExpo`, `easeOutQuint`, serta `cubicBezier(x1, y1, x2, y2)`.
  - **Damped Spring Solver (Semi-Implicit Euler / Analytical Critically Damped):** `SpringConfig { stiffness, damping, mass, epsilon }`, `SpringValue<float>`, `SpringVec2`, `SpringRect`, dan `SpringColor` dengan clamping `deltaSeconds` aman (tahan frame hitch).
  - **`AnimationStore` di `UiContext`:** Penyimpanan state animasi berindeks `WidgetId` dengan *auto-garbage collection* untuk ID yang sudah tidak dirender beberapa frame.
  - **Motion Tokens di `ThemeTokens`:** `motionFast` (~`120 ms`), `motionNormal` (~`200 ms`), `motionSlow` (~`320 ms`), dan preset spring `springSnappy` / `springSmooth` / `springGentle`.
  - **Auto-Idle Hook & Accessibility:** Pemanggilan otomatis `requestContinuousRefresh()` saat `activeAnimationCount > 0`, kembali `Idle` saat *settled*, serta flag `reducedMotion` (memangkas durasi ke instan) yang dapat diatur dari popover `Settings`.
- **Contoh di `aru_editor`:** Fondasi tunggal yang menggerakkan seluruh hover tint, toggle, slide panel, morph tab pill, dan transisi shared element secara konsisten di satu tempat.
- **Verifikasi:** Unit test *headless* di `tests/ui_tests.cpp` untuk monotonicitas easing, konvergensi & stability damped spring pada `dt` bervariasi, reset saat `reducedMotion = true`, pembersihan ID yatim, serta transisi `Continuous → Idle`.

---

### UI-2 — Animasi *Slide* & Micro-Interactions Pro
- **Tujuan:** Membuat seluruh kemunculan, penyembunyian, dan perubahan tata letak panel terasa ringan, fisik, dan berarah jelas tanpa *hard pop*.
- **Deliverable Teknis:**
  - **Popover & Menu Slide + Fade:** Dropdown, menu bar popup, dan popover `Settings` meluncur turun `8–12 px` disertai fade-in alpha dan animasi bayangan `SoftShadow` saat dibuka/ditutup.
  - **Collapsing Header Smooth Height:** Konten di dalam `collapsingHeader` membuka/menutup dengan animasi tinggi (`clipRect` ter-interpolasi) serta rotasi chevron halus.
  - **Dock & Side Panel Slide:** Toggle visibilitas `LeftPanel`, `RightPanel`, dan `BottomDock` meluncur masuk/keluar dari tepi layar dengan spring `springSmooth`.
  - **Toast Notification System (`toastQueue`):** Notifikasi non-blocking (*Saved scene*, *Shader reloaded*, *PNG exported*, *Link rejected*) meluncur naik dari kanan bawah dengan progress timer dan dismiss otomatis.
  - **Scroll Inertia & Smooth Scroll:** `beginScrollRegion` mendukung *wheel velocity damping* dan *scrollbar thumb* yang membesar lembut saat di-hover.
  - **Splitter & Hover Micro-Interaction:** Garis aksen `splitter()` memudar masuk saat di-hover/drag; `button()` memiliki transisi warna hover/press dan sedikit penekanan visual saat ditahan.
- **Contoh di `aru_editor`:** Membuka popover `Settings`, melipat seksi `Transform` di Inspector, menyimpan scene (`Ctrl+S` → toast *Saved*), dan menggulir daftar log shader/console dengan inersia halus.
- **Verifikasi:** Pengujian unit state slide & clipping bounds (`tests/ui_tests.cpp`), pemeriksaan tidak ada *layout flicker* saat resize window, serta `aru_editor.exe --smoke` exit `0`.

---

### UI-3 — Animasi *Morph* (Shape, Color, Pill & SDF Icon)
- **Tujuan:** Menghadirkan transisi bentuk mulus khas aplikasi desain modern dengan memanfaatkan penuh renderer SDF 96-byte di [shaders/ui.slang](../shaders/ui.slang).
- **Deliverable Teknis:**
  - **Morphing Surface Primitives:** Helper `morphRect()` / `morphStyle()` di `aru.ui` untuk menginterpolasi secara simultan: `bounds`, per-corner radius (`p2p3`: `rTL, rTR, rBR, rBL`), warna/gradien (`color` + `colorBottom`), ketebalan border, dan elevasi `SoftShadow`.
  - **Elastic Sliding Indicator Pill:** Indikator aktif pada `segmentedControl()` (`Creator | Builder | Systems`, `3D | 2D`, `Portable | Vulkan`) dan garis aktif pada `tabBar()` (`Inspector | Overrides`, tab bottom dock) meluncur dan *stretch-compress* (leading edge sedikit lebih cepat dari trailing edge) mengikuti perubahan indeks.
  - **SDF Icon Morph & Transform di `shaders/ui.slang`:** Penambahan dukungan rotasi dan *blend/morph* dua bentuk SDF tanpa menambah ukuran `GpuUiPrimitive` (tetap **96 byte**), di antaranya:
    - `ChevronRight` ↔ `ChevronDown` (rotasi `0° → 90°` di `collapsingHeader`).
    - `Play` ↔ `Pause` (morph/transisi halus pada transport `Preview`).
    - `Refresh` (putaran kontinyu selama shader hot-reload berlangsung).
    - `Eye` ↔ `EyeOff` (animasi *slash draw-in* saat toggle visibilitas entitas/pass).
  - **Toggle Switch Morph:** Opsi tampilan *pill toggle switch* dengan knob bulat yang meluncur dan merenggang halus saat berubah `ON` ↔ `OFF`.
- **Contoh di `aru_editor`:** Berpindah mode `Creator → Builder → Systems` membuat pill aksen meluncur elastis; klik `Preview` memutar/mem-morph ikon `Play` menjadi `Pause`; *reload shader* memutar ikon `Refresh`.
- **Verifikasi:** Validasi `spirv-val --target-env vulkan1.3 shaders/ui.slang`, `static_assert(sizeof(GpuUiPrimitive) == 96u)`, serta pengujian unit `aru_ui_tests` untuk interpolasi `p2p3` corner radius dan spring pill.

---

### UI-4 — *Shared Element Transitions* (Hero / FLIP Layout Engine)
- **Tujuan:** Menghubungkan dua state UI yang berbeda secara visual sehingga mata pengguna selalu memahami *dari mana* dan *ke mana* sebuah elemen berpindah (**First, Last, Invert, Play**).
- **Deliverable Teknis:**
  - **API `SharedElementKey` & `registerSharedElement()`:** Menggunakan key `uint64_t` berbasis hash di `aru.ui:Animation`. Pada akhir frame N, sistem mencatat snapshot `SharedElementSnapshot { rect, cornerRadius, color, colorBottom, iconId }` untuk tiap elemen terdaftar.
  - **FLIP Solver Otomatis:** Saat `SharedElementKey` muncul kembali pada posisi/layout berbeda di frame N+1 (atau berpindah scope/panel), `AnimationStore` otomatis membuat *flight transition* spring yang menginterpolasi `bounds`, `cornerRadius`, warna/gradien, dan `SoftShadow` dari snapshot asal menuju rect target pada layer overlay atau slot layout.
  - **Coordinated Fade & Clipping Guard:** Elemen tujuan memudar masuk di akhir kurva sementara *ghost/hero primitive* tetap rapi di atas dengan `clipRect` aman dan mengabaikan *hit-test* selama animasi.
  - **Batas Keamanan:** Jika selisih posisi melampaui ambang atau `reducedMotion` aktif, transisi otomatis di-snap agar tidak mengganggu produktivitas saat drag-resize ekstrem.
- **Contoh di `aru_editor`:**
  1. **Selection Highlight Glide:** Baris seleksi pada `Objects / Scene` & `Hierarchy` meluncur mulus dari entitas lama ke entitas baru alih-alih melompat instan.
  2. **Mode Switch Header & Badge:** Pill mode aktif dan badge status (`EDIT` / `PREVIEW` / `PAUSED`) bermorph & berpindah halus saat mengganti mode `Creator` / `Builder` / `Systems`.
  3. **Color Swatch → Color Picker Popover:** Mengklik kotak `colorSwatch()` pada Inspector/Material atau Sprite Micro-Editor mem-morph kotak kecil tersebut menjadi popover Color Picker besar, lalu kembali menyusut ke swatch saat ditutup.
  4. **Viewport Maximize / Restore:** Transisi ukuran penuh viewport (`Alt+Enter` atau tombol maximize di ViewportHeader) dengan FLIP yang menarik seluruh slot viewport tanpa putus visual.
- **Verifikasi:** Unit test *headless* di `tests/ui_tests.cpp` untuk deteksi perpindahan rect lintas frame, interpolasi midpoint `t = 0.5`, snap pada `reducedMotion`, pembatalan rapi saat *interrupted mid-flight* (ganti target di tengah animasi), dan `FrameRefreshHint::Idle` sesudah mendarat.

---

### UI-5 — Upgrade Komponen UI Editor Pro
- **Tujuan:** Menyatukan mesin animasi di atas dengan peningkatan kualitas visual dan kegunaan sehari-hari pada seluruh panel utama `aru_editor` (selaras referensi [assets/UI.jpeg](../assets/UI.jpeg)).
- **Deliverable Teknis:**
  - **`panelHeader()` Terpadu:** Pita header konsisten (`bgPanelHeader` + ikon + judul `Heading` + aksi cepat kanan) untuk `Objects / Scene`, `Properties`, dan `BottomDock`.
  - **`colorSwatch()` + Popover Color Picker:** Menggantikan 6 tombol teks warna pada `Inspector -> Material` dan 12 tombol teks pada `Sprite Micro-Editor` dengan kotak warna asli ber-border seleksi & transisi *Shared Element* ke Color Picker (HSV/RGB/Hex).
  - **Inspector Transform XYZ & Input Pill:** `sliderFloatRow()` memakai kotak nilai *pill* (`bgInput` + `borderSubtle`, font `MonoSmall`), serta aksen warna sumbu standar (**X = Merah**, **Y = Hijau**, **Z = Biru**).
  - **Viewport Interactive Chips:** Mengubah teks statis (`Shaded | Grid [On] | Gizmo [On]`) di `ViewportHeader` menjadi chip toggle interaktif yang langsung responsif dengan animasi morph warna & icon.
  - **Visual Behavior Graph Polish:** Toolbar dikelompokkan bersih (Trigger vs Action), border highlight berdenyut lembut saat node menjadi sumber `Link`, port input/output berbentuk *ring* berwarna semantik (Amber/Cyan/Coral), dan garis Bezier berkontras tinggi di atas `DotGrid`.
  - **Left Panel & Status Bar:** Entitas tersembunyi (`visible == false`) meredupkan teks/ikon ke `textMuted`; tombol aksi entitas memakai ikon SDF proporsional; Status Bar diberi pemisah vertikal tipis antar metrik.
- **Contoh di `aru_editor`:** Pengalaman inspeksi dan pengeditan warna/transformasi/behavior node setara tool kreatif modern dengan kepadatan informasi tetap rapi.
- **Verifikasi:** Unit test `aru_ui_tests` & `aru_editor_tests` (termasuk `colorSwatch`, `panelHeader`, interactive viewport chips, dan graph highlight), build Debug/Release bersih, dan `aru_editor.exe --smoke` exit `0`.

---

### UI-6 — Command Palette (`Ctrl+K`), Multi-Theme Cross-Fade & Audit Akhir
- **Tujuan:** Melengkapi ergonomi kelas profesional untuk navigasi cepat lewat keyboard serta melakukan audit performa, memori, dan konsistensi UX secara menyeluruh.
- **Deliverable Teknis:**
  - **Command Palette (`Ctrl+K`):** Overlay terpusat dengan *slide + scale morph*, `SoftShadow` level 2, pencarian fuzzy langsung (*Add Entity*, *Switch Mode*, *Toggle Grid/Gizmo*, *Reload Shaders*, *Save/Open Scene*, *Toggle Theme*), navigasi panah atas/bawah + `Enter` dengan *Selection Glide* (`Shared Element`).
  - **Multi-Theme Cross-Fade:** Saat beralih antara `darkDefaultTheme()` dan `wireframeNeutralTheme()`, seluruh token warna, radius, dan bayangan di-interpolasi halus selama `motionNormal` (~`200 ms`) sehingga perpindahan tema tidak mengagetkan mata.
  - **Audit `reducedMotion`, Performa & Idle CPU:** Verifikasi beban CPU/GPU selama animasi berjalan vs `0%` saat `Idle`, pengecekan tidak ada alokasi heap berlebih per frame, serta pemeriksaan konsistensi visual di berbagai rasio layar dan DPI.
  - **Sinkronisasi Dokumentasi UI:** Pembaruan [docs/api/ui.md](api/ui.md), [docs/api/editor.md](api/editor.md), dan [docs/ui-polish-spec.md](ui-polish-spec.md) agar selalu mencerminkan API nyata.
- **Contoh di `aru_editor`:** Tekan `Ctrl+K`, ketik `"reload"`, tekan `Enter` → shader di-reload, ikon `Refresh` berputar, dan toast konfirmasi meluncur naik dari kanan bawah.
- **Verifikasi:** Build Debug/Release `0` error/`0` warning, `spirv-val` lulus, seluruh test UI/Editor lulus, `aru_editor.exe --smoke` exit `0` (`0` Vulkan validation errors, `0` leaks), serta verifikasi manual visual `Slide` + `Morph` + `Shared Element` + `Idle CPU`.

---

## 5. Checklist Verifikasi Setiap Fase

Gunakan perintah berikut pada setiap penyelesaian fase (khusus target UI/Editor):

```powershell
# Configure & Build Debug dengan UI + Editor aktif
cmake --preset gcc-x64-debug -DARU_BUILD_EDITOR=ON
cmake --build --preset build-debug

# Build Release
cmake --preset gcc-x64-release -DARU_BUILD_EDITOR=ON
cmake --build --preset build-release

# Unit tests UI & Editor
ctest --test-dir build/gcc-x64-debug -R "aru_ui_tests|aru_editor_tests" --output-on-failure

# Validasi shader UI (setelah perubahan shaders/ui.slang)
spirv-val --target-env vulkan1.3 build/gcc-x64-debug/shaders/ui.spv

# Smoke test executable Editor
.\build\gcc-x64-debug\apps\editor\aru_editor.exe --smoke
```

Checklist wajib sebelum menutup fase:
- [ ] Perubahan hanya menyentuh wilayah UI/Aplikasi (`aru.ui`, `aru.editor`, `apps/editor`, `shaders/ui.slang`, test/docs UI).
- [ ] Tidak ada perubahan pada `aru.core`, `aru.renderer`, `aru.engine`, maupun `apps/sandbox`.
- [ ] `sizeof(GpuUiPrimitive) == 96u` dan `shaders/ui.slang` lulus `spirv-val --target-env vulkan1.3`.
- [ ] Tidak ada `virtual`, `throw`/`try`/`catch`, RTTI, atau `std::function`.
- [ ] Animasi otomatis kembali ke `FrameRefreshHint::Idle` saat *settled* (dan menghormati `reducedMotion`).
- [ ] Build Debug/Release hijau tanpa warning baru dan `aru_editor.exe --smoke` exit `0` tanpa validation error atau leak.

---

## 6. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Aturan orkestrasi *human-in-the-loop*, konvensi C++26, & Definition of Done
- [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md) — Desain 4 lapisan `aru.ui` & kontrak `ThemeTokens`
- [Spesifikasi UI Visual Polish Pass](ui-polish-spec.md) — Tipografi `EditorFontSet`, 31 ikon SDF, primitif 96 byte, & `EditorLayoutConfig`
- [Blueprint Alur Aplikasi](app-flow.md) — Alur `Editing` / `Previewing` / `Paused` / `Play Scene` & isolasi proses
- [Referensi API UI](api/ui.md) — Dokumentasi modul `aru.ui`
- [Referensi API Editor](api/editor.md) — Dokumentasi modul `aru.editor` & `apps/editor`
