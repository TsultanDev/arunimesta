# Blueprint Alur Aplikasi — Arunimesta Engine

Dokumen ini menetapkan alur aplikasi resmi (**Opsi 1 *Flow-First*** + **Opsi C *Hybrid Execution***) untuk **Arunimesta Engine** dan **`aru_editor.exe`** sejak **Phase 7B** (diperluas pada **Phase 7C**). Seluruh simbol, nama tombol, menu, path sementara, dan mekanisme isolasi proses di bawah mengacu langsung pada implementasi aktual di `aru.engine`, `aru.editor`, [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp), [apps/editor/headers/process_launcher.hpp](../apps/editor/headers/process_launcher.hpp), [apps/editor/headers/shader_compiler.hpp](../apps/editor/headers/shader_compiler.hpp), dan [apps/sandbox/sources/main.cpp](../apps/sandbox/sources/main.cpp).

---

## 1. Filosofi Desain: Opsi 1 (*Flow-First*) + Opsi C (*Hybrid*)

Arunimesta memisahkan dengan tegas antara **waktu mengedit scene** (*authoring*), **waktu menguji perilaku cepat di dalam editor** (*in-viewport preview*), dan **waktu menjalankan game sebenarnya** (*standalone runtime*):

| Mode Eksekusi | Lokasi & Pemicu | Kondisi Simulasi & Viewport | Perilaku Data & Isolasi |
| :--- | :--- | :--- | :--- |
| **`Editing`** *(default)* | Awal membuka `aru_editor.exe`, atau setelah **`Stop`** | Viewport **beku** (*frozen*); `stepBehaviorSimulation()` langsung kembali tanpa mengeksekusi node. Di mode refresh `Auto` (default di popover **`Settings`** → ikon gear kanan `TopBar`), loop utama memanggil `waitEvents(250u)` saat `ui.refreshHint() == Idle` sehingga pemakaian CPU/GPU **~0%** saat diam. | Aman untuk *ray-picking*, *gizmo dragging* (`Sel`/`Mov`/`Rot`/`Scl`), edit komponen di `Inspector`, serta edit graf *Visual Behavior* dengan Undo/Redo deterministik. |
| **`Preview` / `Pause` / `Stop`** | Toolbar `TopBar` (`Preview`, `Pause`, `Stop`), dock `Visual Behavior`, & menu `Scene` (`Preview / Pause` / `Stop Preview`) | **`Previewing`**: `stepBehaviorSimulation()` menjalankan `FixedStepClock` + `evaluateBehaviorStep()` secara langsung di dalam Editor Viewport (`requestContinuousRefresh()` aktif). **`Paused`**: simulasi berhenti pada frame terakhir tanpa mereset scene. **`Stop`**: menghentikan simulasi dan mengembalikan state. | Sebelum masuk `Previewing` dari `Editing`, editor menyimpan **snapshot in-memory `.arucsn`** (`EditorWorkspaceState::previewSnapshotArucsn`). Saat `Stop`, snapshot dideserialisasi kembali ke `Scene` sementara lalu di-`swap()` agar **seluruh posisi, rotasi, skala, warna, dan visibilitas kembali persis seperti semula** tanpa menyentuh file disk maupun riwayat Undo. |
| **`Play Scene` / `Stop Game`** | Tombol **`Play Scene`** / **`Stop Game`** di `TopBar` dan menu `Scene -> Play Scene (Window)` | Editor menyimpan scene aktif ke **`%TEMP%\aru_editor_play.arucsn`** (fallback `aru_editor_play.arucsn` bila `%TEMP%` kosong), lalu **`RuntimeProcessLauncher`** (Win32 `CreateProcessW`) meluncurkan proses terpisah **`aru_sandbox.exe --scene "<path.arucsn>"`** (path disuntikkan via `ARU_RUNTIME_EXECUTABLE`). Runtime standalone mendukung **render terpadu 3D + 2D** (`Renderer3D` + `SpriteBatch`, opsi CLI `--mode auto|3d|2d`) serta membaca transform & proyeksi `MainCamera` primer. | Game berjalan di **jendela standalone terpisah** (`Arunimesta Runtime — <sceneName>`) dengan **0 byte** tooling (`aru.ui`, `aru.editor`, `stb_truetype`). **Crash-isolated**: kegagalan runtime tidak menjatuhkan `aru_editor.exe`. Tombol berubah menjadi **`Stop Game`** selama `pollRunning()` bernilai `true`. |

---

## 2. Diagram State Siklus Eksekusi (`Opsi C Hybrid`)

```mermaid
stateDiagram-v2
    [*] --> Editing
    Editing --> Previewing: "Preview (simpan snapshot in-memory ARUCSN)"
    Previewing --> Paused: "Pause (bekukan simulasi pada frame terakhir)"
    Paused --> Previewing: "Preview (lanjutkan simulasi)"
    Previewing --> Editing: "Stop (restore snapshot in-memory ke Scene)"
    Paused --> Editing: "Stop (restore snapshot in-memory ke Scene)"

    state "Play Scene (Proses Terpisah)" as StandaloneRuntime {
        [*] --> SavingTempScene
        SavingTempScene --> LaunchingSandbox: "Simpan %TEMP%/aru_editor_play.arucsn"
        LaunchingSandbox --> GameRunning: "CreateProcessW aru_sandbox.exe --scene"
        GameRunning --> GameStopped: "Stop Game atau jendela game ditutup"
        GameStopped --> [*]
    }
```

> **Catatan Isolasi Proses:** Proses `StandaloneRuntime` berjalan **paralel** terhadap state `Editing` / `Previewing` / `Paused` di `aru_editor.exe`. Menutup jendela `aru_sandbox.exe` atau menekan **`Stop Game`** tidak mengubah `EditorWorkspaceState::scene` maupun `sceneDirty` di editor; pada `Stop Game`, file sementara `%TEMP%\aru_editor_play.arucsn` dihapus kembali.

---

## 3. Matriks Eksekusi: *Compiled Native* vs *Interpreted Data-Driven*

Arunimesta memilih strategi eksekusi berdasarkan lapisan agar tetap ringan tanpa mengorbankan performa native maupun iterasi cepat:

| Lapisan / Fitur | Model Eksekusi | Waktu Kompilasi Ulang | Implikasi Performa & Keamanan |
| :--- | :--- | :--- | :--- |
| **Core, RHI Vulkan, `aru.renderer`, `aru.engine`, ECS** | **Compiled Native C++26 Modules (GCC)** | Saat build CMake/Ninja | Zero exceptions, zero `virtual`/RTTI/`std::function`, *cache-friendly* Sparse-Set ECS |
| **Shader GPU (`.slang`)** | **Compiled ke SPIR-V 1.6** (`slangc` via `aru_shaders` & *live hot-reload*) | Saat build atau *hot-reload* langsung di editor (**Phase 7C**) | Divalidasi `spirv-val --target-env vulkan1.3`; `slangc` → `AssetRegistry` → `deferDestroyPipeline()` berbasis `TimelineSemaphore` menjaga pipeline lama tetap utuh bila kompilasi gagal |
| **`Visual Behavior` (`BehaviorGraph`)** | ***Data-Driven Evaluator*** (`evaluateBehaviorStep()`, zero-virtualism) | **0 ms** (langsung aktif di `Preview` maupun `Play Scene`) | Dievaluasi lewat `switch` di atas `BehaviorNodeKind` + BFS pada DAG bebas siklus; mendukung Undo/Redo & serialisasi `.arucsn` |
| **Gameplay Khusus (`Builder` / `Systems`)** | **Compiled C++26 Modules (GCC)** menautkan `aru` | Build proyek game C++26 | Akses penuh tanpa batas ke `aru.core`, `aru.renderer`, dan `aru.engine` (*No Ceiling*) |

---

## 4. *Dirty Flag* (`*`), Siklus Hidup `.arucsn`, & Konsistensi Data

### Penanda Perubahan Belum Tersimpan (`sceneDirty`)

- `EditorWorkspaceState::sceneDirty` bernilai awal `false` setelah `initEditorWorkspace()`, `File -> New Scene`, `saveActiveScene()`, maupun `loadActiveScene()`.
- Setiap mutasi **saat `previewState == PreviewState::Editing`** — seperti menambah/menghapus entitas, mengubah transform atau visibilitas, menggeser nilai `LightComponent::intensity`, menambah/menghapus/menghubungkan/memutus/mengedit/menyeret node *Visual Behavior* — menyetel `sceneDirty = true` melalui `markSceneDirtyIfEditing()`.
- Mutasi yang terjadi selama **`Previewing`** atau **`Paused`** **tidak** menandai `sceneDirty` karena seluruh perubahan sementara akan dikembalikan persis oleh snapshot saat `Stop`.
- `ViewportHeader` menampilkan indikator bintang **`*`** tepat di belakang nama scene bila `sceneDirty == true`, misalnya: `[EDIT] Default Showcase* | Perspective | Lit | ...`.

### Siklus Simpan / Muat `.arucsn`

1. **Simpan (`File -> Save Scene (.arucsn)` / `saveActiveScene()`):**
   - Menulis `[scene]`, `[entity <uid>]`, `[behavior_node <id>]`, dan `[behavior_edge]` berformat teks `ARUCSN 1` (*locale-independent* via `std::to_chars` & `std::from_chars`).
   - Bila berhasil, `sceneDirty` direset ke `false` (dan `activeScenePath` diperbarui jika `pathOverride` tidak kosong).
2. **Muat (`File -> Open Scene (.arucsn)` / `loadActiveScene()`):**
   - Mem-parsing secara **transaksional** ke `Scene` sementara terlebih dahulu; file rusak/siklik ditolak tanpa merusak scene aktif.
   - Bila valid, menukar state lewat `state.scene.swap(loadedScene)`, membersihkan riwayat Undo/Redo & state drag gizmo, mereset `previewState` ke `Editing`, menyetel `sceneDirty = false`, dan memilih entitas default (`Pyramid3D` bila ada atau entitas pertama).
   - **Kompatibel mundur 100%** dengan file `.arucsn` Phase 7A yang belum memiliki bagian `[behavior_node]` maupun `[behavior_edge]`.
3. **Reset (`File -> New Scene`):**
   - Membersihkan riwayat Undo/Redo, mereset `previewState` & `sceneDirty`, lalu mengisi ulang 6 entitas, 7 node perilaku, dan 4 edge via `seedDefaultShowcaseScene()`.
4. **Luncur Standalone (`Play Scene`):**
   - Menyimpan snapshot scene saat ini (termasuk perubahan *unsaved* yang sedang dikerjakan) ke `%TEMP%\aru_editor_play.arucsn` **tanpa** menimpa `activeScenePath` maupun mengubah `sceneDirty`.

---

## 5. Perjalanan Pengguna 3 Mode (*Progressive Disclosure*) & Kontrol Cepat

Arunimesta menjaga satu jendela editor yang sama namun menyesuaikan panel untuk tiga tingkat kedalaman pengguna:

1. **`Creator` (Low Floor — Desain Scene & Perilaku Visual)**
   - Menata entitas di panel kiri (`+Cube`, `+Pyr`, `+Sph`, `Del`, toggle visibilitas), memilih & menggeser gizmo di viewport `Editing` yang beku.
   - Merakit logika di dock bawah **`Visual Behavior`** (`+Tick`, `+Key`, `+Rot`, `+Mov`, `+Clr`, `+Vis`, `Link`, `Unlink`, `Del`, drag node, & edit properti di `Inspector -> Behavior Node`).
   - Menguji cepat via **`Preview` / `Pause` / `Stop`** (snapshot restore otomatis), lalu melihat hasil bersih tanpa tooling lewat **`Play Scene`**.
2. **`Builder` (Integrasi Teknis & Debug Perilaku)**
   - Mengamati log eksekusi (`[Preview]`, `[Behavior]`, `[Editor]`, `[Undo]`, `[Error]`) di tab **`Console / Logs`**, meninjau daftar shader di tab **`Shaders`**, dan mengelola aset proyek di tab **`Assets`**.
   - Memvalidasi round-trip `.arucsn` serta hasil di proses terpisah `aru_sandbox.exe --scene`.
3. **`Systems` (No Ceiling — Tuning Render & Memori)**
   - Menginspeksi dan mengaktifkan/menonaktifkan 5 pass live `RenderGraph` (`Scene3DPass`, `Grid3DPass`, `Gizmo3DPass`, `Sprite2DPass`, `UiComposite`) melalui panel kiri dan tab **`Render Graph`**.
   - Memantau alokasi VRAM, `allocationCount`, `drawCommands`, dan `validationErrors` / `validationWarnings` di tab **`Memory Budget`**, serta menguji profil target (`Portable` vs `Vulkan`).

### Popover `Settings` & Penempatan Kontrol Modular

- Secara default, kontrol **`Auto / 60Hz / Uncapped`** (*Refresh Rate*) dan **`Theme` (`Dark / Wireframe`)** dipindahkan ke **popover `Settings`** (dibuka dari tombol **ikon gear** di sisi kanan `TopBar`), sementara pemilih profil **`Portable / Vulkan`** tetap di `TopBar` agar toolbar utama lebih lapang.
- Di dalam popover `Settings` tersedia dua toggle penempatan modular (**`Show Refresh in TopBar`** dan **`Show Theme in TopBar`**) untuk mengubah `EditorLayoutConfig` secara instan tanpa me-restart editor.

### Global Keyboard Shortcuts

Ditangani terpusat di [apps/editor/sources/main.cpp](../apps/editor/sources/main.cpp) dengan guard fokus agar tidak mengganggu pengetikan di input teks:

| Shortcut | Aksi | Syarat Konteks Aktif |
| :--- | :--- | :--- |
| **`Ctrl+Z`** | Undo command terakhir (`CommandHistory::undo()`) | Aktif selama tidak menekan `Shift` |
| **`Ctrl+Y`** / **`Ctrl+Shift+Z`** | Redo command (`CommandHistory::redo()`) | Global saat workspace aktif |
| **`Ctrl+S`** | Simpan scene aktif ke `.arucsn` (`saveActiveScene()`) | Global saat workspace aktif |
| **`F5`** | Toggle **`Play Scene`** / **`Stop Game`** (`aru_sandbox.exe`) | Global saat workspace aktif |
| **`Q`** / **`W`** / **`E`** / **`R`** | Pilih tool viewport: **`Select`** / **`Move`** / **`Rotate`** / **`Scale`** | Hanya saat `PreviewState::Editing`, tanpa `Ctrl`, dan tidak fokus input teks (`!ui.focusedId().isValid()`) |
| **`Delete`** | Hapus entitas terpilih (`deleteEntity()`) | Hanya saat `PreviewState::Editing`, tanpa `Ctrl`, entitas masih hidup, dan tidak fokus input teks (`!ui.focusedId().isValid()`) |

---

## 6. Fitur *Authoring* & Iterasi Cepat (**Implemented in Phase 7C**)

Alur **Opsi 1 + Opsi C** kini diperkaya langsung di dalam `aru_editor.exe` tanpa restart aplikasi:

- ***Sprite Micro-Editor* (`Creator -> Sprite Micro-Editor`):** *Implemented in Phase 7C.* Kanvas piksel *headless* (`aru.editor:SpriteMicroEditor`, widget `aru::ui::pixelCanvas()`) mendukung ukuran **`8×8`**, **`16×16`**, dan **`32×32`**, palet 12 warna, tool `Brush`, `Erase`, `MirrorX`, `Fill`, dan `Clear` dengan Undo/Redo per sapuan (`cmdPaintSpriteStroke = 19u`), **sinkronisasi langsung ke tekstur GPU bindless** (`Use 2D`), serta **ekspor PNG** (`Export PNG` via [apps/editor/headers/png_exporter.hpp](../apps/editor/headers/png_exporter.hpp) & `stb_image_write_impl.cpp` yang terisolasi ketat di `apps/editor`).
- ***3D Material Authoring* (`Inspector -> Material`):** *Implemented in Phase 7C.* Menyunting warna dasar (`White`/`Cyan`/`Gold`/`Coral`/`Green`/`Slate`) dan `Rim Power` (`0.5..8.0`) untuk `MeshRendererComponent` dengan Undo/Redo (`cmdSetEntityMaterial = 20u`) dan integrasi *dirty flag* (`*`).
- ***Live Shader Hot-Reload* (`Builder -> Shaders` & `Assets -> Reload Shaders`):** *Implemented in Phase 7C.* Mendukung reload manual (**`Reload Shaders`**) maupun pemantauan otomatis (**`Auto-Watch`**, interval polling `0.5s`) menggunakan alur **`slangc` → `AssetRegistry::loadSync()` → `reloadPipelines()` / `reloadPipeline()` → `deferDestroyPipeline()`** (`TimelineSemaphore`). Pipeline baru dikompilasi penuh terlebih dahulu; bila gagal, diagnostik tersanitasi ditampilkan di `Builder -> Shaders` sementara pipeline lama tetap berjalan aman.

### Status Penyempurnaan & Milestone Alur Berikutnya

- ***UI Visual Polish Pass* (Selesai & Terverifikasi):** Tipografi 3 skala `EditorFontSet`, 31 ikon vektor SDF analitis, primitif GPU 96 byte (`GradientRoundedRect`, `SoftShadow`, `Icon`), ikon jendela `window.setIconRgba8(...)` dari `assets/icon.png`, global keyboard shortcuts, modularisasi `aru.editor:Panels`, dan popover `Settings` berbasis `EditorLayoutConfig`. Detail di [ui-polish-spec.md](ui-polish-spec.md).
- **`Project Hub` *(Opsional berikutnya)*:** Layar pembuka ringkas untuk memilih, membuat, atau membuka proyek `.arucsn`/folder aset sebelum masuk ke ruang kerja editor.

---

## 7. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Konvensi modul, isolasi tooling, & protokol *human-in-the-loop*
- [Visi Produk](vision.md) — Filosofi *Low Floor, No Ceiling* & 4 pilar Arunimesta
- [Arsitektur Besar](architecture.md) — Lapisan runtime vs tooling & isolasi facade `aru`
- [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md) — Desain workspace 3 mode & `ThemeTokens`
- [Spesifikasi UI Visual Polish Pass](ui-polish-spec.md) — Status *Implemented & Verified*, `EditorFontSet`, ikon SDF, & `EditorLayoutConfig`
- [Referensi API Engine](api/engine.md) — `BehaviorGraph`, `evaluateBehaviorStep()`, & `.arucsn`
- [Referensi API Editor](api/editor.md) — `PreviewState`, `RuntimeProcessLauncher`, & command `cmdAddBehaviorNode`..`cmdUpdateBehaviorNode`
- [Referensi API UI](api/ui.md) — `GraphNodeDesc::subtitle` & `GraphNodeResult::clicked`
- [Panduan Build](building.md) — Target `aru_editor`, `aru_sandbox`, & `ARU_RUNTIME_EXECUTABLE`
- [Roadmap Phase 0–7](roadmap.md) — Status Phase 7C & rencana Phase 7D
- [README.md](../README.md) — Ringkasan proyek & perintah cepat
