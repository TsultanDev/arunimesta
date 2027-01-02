# Visi Produk & Identitas Unik — Arunimesta Engine

Dokumen ini mendefinisikan **visi jangka panjang, model produk, empat pilar keunikan, serta strategi multi-target** bagi **Arunimesta Engine**. Dokumen ini melengkapi [Arsitektur Besar](architecture.md), [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md), dan [Roadmap Pengembangan](roadmap.md) dalam koridor tata kelola [AGENTS.md](../AGENTS.md).

---

## 1. Ringkasan Eksekutif, Visi & Misi, & Model Produk

**Arunimesta** adalah game engine **modular berbasis C++26 Named Modules (GCC) dan Vulkan 1.3/1.4 Modern** yang dirancang dengan filosofi **"Low Floor, No Ceiling"**: ramah bagi pemula untuk langsung mewujudkan ide, namun tetap terbuka penuh hingga level *render graph*, alokasi memori, dan backend grafis bagi developer profesional.

### Visi & Misi

- **Visi:** Menjadikan Arunimesta sebagai game engine modular 2D/3D ringan/*stylized* berbasis **C++26 & Vulkan 1.3/1.4 Modern** yang menyatukan kemudahan masuk bagi pemula (*Low Floor*) dengan kontrol penuh level sistem bagi engineer (*No Ceiling*).
- **Misi:**
  1. Menyediakan runtime C++26 *zero-exceptions*, *zero-virtualism*, dan berjejak memori ramping (**0 byte** tooling di build rilis game).
  2. Memaksimalkan fitur GPU modern lewat filosofi *Target-First Graphics* (Vulkan 1.3/1.4 + Slang) tanpa kompromi rata-bawah.
  3. Memangkas siklus iterasi kreator melalui *Visual Behavior*, *in-engine micro-editors*, dan *Progressive Disclosure* (`Creator` → `Builder` → `Systems`).
  4. Menjaga arsitektur yang bersih, deterministik, dan terverifikasi ketat (unit test, smoke test, 0 Vulkan validation errors, 0 leaks) dengan kesiapan multi-target bertahap.

### Keputusan Model Produk

| Aspek | Keputusan Arunimesta | Implikasi Teknis |
| :--- | :--- | :--- |
| **Model Distribusi** | **Hybrid Engine** — fondasi library C++26 dibangun terlebih dahulu, lalu GUI Editor (`apps/editor` / `aru_editor.exe`) berdiri di atas runtime yang sama | Runtime (`aru.core`, `aru.renderer`, `aru.engine`) tetap bersih, bisa dipakai *code-only*, dan diuji *headless* via CTest |
| **Pemisahan Tooling** | Primary module opsional `aru.ui` (`namespace aru::ui`) dan `aru.editor` (`namespace aru::editor`) berada **di luar** facade runtime `aru` | Build rilis game membawa **0 byte** kode UI tooling maupun Editor |
| **Target Visual Awal** | **2D & 3D ringan / *stylized*** (indie, prototipe cepat, game atmosferik & artistik) | Fokus pada iterasi cepat, kualitas tooling, dan performa bersih; kompleksitas 3D AAA **bukan** prioritas tahap awal |
| **Prioritas Sistem UI** | **Tooling UI** didahulukan sebelum **In-Game UI** | `aru.ui` dibangun untuk panel, *docking*, *inspector*, *viewport*, dan *node graph* Editor terlebih dahulu, dengan desain *data-oriented* yang kelak dapat diperluas ke runtime game |
| **Disiplin Rekayasa** | **Zero Exceptions**, **Zero Virtualism** (tanpa `virtual`, RTTI, `std::function`), isolasi backend 100%, serta *Hybrid Ownership* | Prediktabilitas performa tinggi, waktu kompilasi & biner ramping, dan kontrol eksplisit atas *lifetime* resource |

---

## 2. Empat Pilar Keunikan Arunimesta

Mayoritas engine besar memaksa pengguna memilih salah satu ekstrem: mudah di permukaan tetapi tertutup di dalam, atau sangat kuat secara teknis tetapi memiliki kurva belajar curam dan *overhead* besar. Arunimesta dibangun di atas **empat pilar terpadu**:

### Pilar 1 — Modular & Ramah Pemula (*Zero-Syntax Entry*)
Pemula tidak seharusnya terhenti di depan dinding sintaks bahasa pemrograman sebelum melihat idenya hidup di layar.
- Lapisan ***Visual / Modular Behavior*** di atas `aru.engine` memungkinkan penyusunan logika interaktif (pemicu, gerak, animasi, state, kamera, audio) lewat blok/node visual yang jelas dan tervalidasi.
- Seluruh blok visual disusun di atas **data & perintah deterministik yang sama** dengan API C++26, sehingga proyek pemula tetap dapat diperiksa, diuji, dan diperluas oleh tim yang lebih teknis.

### Pilar 2 — *In-Engine Iterative Authoring*
Proses produksi game indie sering terpecah karena pengguna harus terus berpindah antara editor game, aplikasi gambar, editor UV/blockout, editor material, dan editor timeline.
- Arunimesta menyediakan ***micro-editor* pasang-lepas** langsung di dalam workspace Editor:
  - **2D / Sprite Micro-Editor** (edit cepat piksel, pivot, *slice*, collision box).
  - **3D Blockout / UV Ringan** (*greyboxing*, penyesuaian UV sederhana, penempatan prop).
  - **Material & Shader Authoring** (inspeksi parameter & pratinjau instan berbasis Slang).
  - **Timeline & Animasi** (keyframe properti, kurva *easing*, sinkronisasi event).
- *Micro-editor* ini dirancang untuk **memangkas siklus iterasi**, bukan menggantikan suite profesional penuh — jalur **impor aset eksternal** (mis. PNG, glTF, audio standar) tetap menjadi warga kelas satu.

### Pilar 3 — *Progressive Disclosure* ("Low Floor, No Ceiling")
Antarmuka Editor dan kode engine mengekspos **tiga lapis akses terpadu** yang dapat berpindah mulus dalam satu proyek yang sama:

```mermaid
flowchart LR
    Creator["Lapis 1: Creator\n(Preset, Visual Behavior,\nMicro-Editor Dasar)"]
    Builder["Lapis 2: Builder\n(Komponen Kustom, C++26 Modules /\nSkrip, Custom Shader Slang)"]
    Systems["Lapis 3: Systems / Pro\n(Render Graph, Pipeline Pass,\nMemory Budget, Backend Profil)"]

    Creator -->|"Perlu kontrol lebih"| Builder
    Builder -->|"Optimasi & arsitektur grafis"| Systems
    Systems -.->|"Ekspos ulang sebagai preset/node"| Creator
```

- **Creator (Pemula):** Workspace bersih tanpa jargon GPU. Fokus pada scene, aset, *micro-editor*, dan *Visual Behavior*.
- **Builder (Developer Menengah / Gameplay):** Membuka hierarki komponen kustom, integrasi modul C++26/skrip, *custom shader* Slang, dan *Command Palette*.
- **Systems / Pro (Graphics & Engine Engineer):** Membuka "kap mesin" secara penuh — menginspeksi dan merombak *Render Graph*, *pipeline pass*, *synchronization barrier*, *memory budget*, hingga *target profile* langsung lewat UI maupun kode.

### Pilar 4 — *Target-First Graphics* (Anti Rata-Bawah, 1 Codebase)
Arunimesta menolak pendekatan *lowest common denominator* yang memangkas kapabilitas GPU modern demi mengejar kompatibilitas platform terlemah.
- **Dedicated Desktop / High-End Mobile Profile:** Memanfaatkan penuh **Vulkan 1.3/1.4 Modern** — *Dynamic Rendering*, *Synchronization2*, *Timeline Semaphores*, *Buffer Device Address (BDA)*, dan *Descriptor Indexing* — tanpa lapisan emulasi yang mengebiri fitur.
- **Dedicated Web Profile (WASM + WebGPU):** Disediakan sebagai backend terpisah melalui ***compile/link-time polymorphism*** CMake (tanpa `virtual` di jalur render).
- **Slang (`slangc`) sebagai Bahasa Shader Tunggal:** Satu sumber shader dikompilasi ke berbagai target sesuai profil aktif (`SPIR-V` untuk Vulkan, serta kesiapan `WGSL` untuk WebGPU, `Metal`, dan `DXIL` di fase lintas platform).

### Posisi Arunimesta terhadap Celah Engine Populer

| Engine | Kekuatan Utama | Celah yang Ditutup Arunimesta |
| :--- | :--- | :--- |
| **Unity** | Ekosistem & onboarding luas | Kompleksitas runtime/API historis, akses internal renderer tertutup, dan beban tooling berat dibanding proyek 2D/3D ringan |
| **Unreal Engine** | Standar visual 3D AAA & Blueprint | Berat untuk target 2D/3D ringan/indie, waktu iterasi/kompilasi besar, serta hambatan masuk tinggi untuk *solo creator* |
| **Godot** | Ringan, ramah pemula, open-source | Abstraksi renderer menargetkan kompromi lintas API (kurang *target-first* Vulkan modern); alur *low-level render graph* dan *micro-editor* aset terpadu terbatas |
| **Bevy** | Arsitektur data-oriented modern (Rust) | Pendekatan *code-first* yang masih menuntut sintaks pemrograman sejak hari pertama; belum menekankan *zero-syntax entry* & *in-engine micro-editors* |
| **Arunimesta** | **C++26 Modules + Vulkan 1.3/1.4 Modern + Modular Tooling** | Menyatukan **onboarding tanpa sintaks**, ***micro-editor* internal**, **akses bertingkat hingga *Render Graph***, dan ***target-first* tanpa kompromi rata-bawah** |

> Tabel di atas merangkum positioning produk secara ringkas; keunggulan eksekusi Arunimesta dibuktikan secara bertahap lewat milestone teruji pada [roadmap.md](roadmap.md).

---

## 3. Prinsip 1 Codebase / 1 Editor untuk Multi-Target (Native vs Web)

Pengembang **tidak** perlu memelihara dua environment development terpisah (satu Editor desktop dan satu proyek terpisah untuk web).

### 3.1 Satu Editor Native, Banyak *Target Build Profile*
Workspace Editor (`apps/editor`) berjalan sebagai aplikasi **native** untuk performa, *file I/O* langsung, dan *in-engine authoring* yang responsif. Di dalam Editor yang sama, pengguna memilih ***Target Build Profile*** dan melihat ***Capability Tier*** secara transparan:

| Profil / Tier | Target Backend & Shader | Kemampuan & Guardrail di Editor |
| :--- | :--- | :--- |
| **Portable Preset** | Vulkan (Desktop) dan siap **WebGPU/WASM** via profil CMake terpisah; shader Slang (`SPIR-V` / `WGSL`) | Fitur grafis & pola I/O dibatasi ke irisan portabel sehingga proyek dapat di-build ulang ke Web tanpa menulis ulang game |
| **Dedicated Vulkan** | **Vulkan 1.3/1.4 Modern** penuh (`SPIR-V`) | Seluruh fitur modern terbuka (BDA, *dynamic push constants* agresif, *timeline* & pass khusus); Editor menampilkan **indikator eksplisit *Vulkan-only*** pada fitur yang tidak tersedia di WebGPU |

Pendekatan ini menjaga dua janji sekaligus: pengguna web mendapatkan jaminan kompatibilitas sejak dini, sementara pengguna desktop/Vulkan tidak pernah dikorbankan oleh batasan browser.

### 3.2 Dua Kontrak Arsitektur Ringan Sejak Awal

Agar kesiapan multi-target tidak membebani pengembangan saat ini, hanya **dua kontrak ringan** yang dijaga sejak fondasi:

1. ***Step-based Main Loop*** — Alih-alih mengunci logika game di dalam loop `while` monolitik milik OS, `aru.engine` memisahkan siklus aplikasi menjadi empat langkah eksplisit: `init()`, `tick(float delta_seconds)`, `render()`, dan `shutdown()`.
   - Pada Desktop (Windows/Linux), host native memanggil `tick()`/`render()` di dalam loop `while`.
   - Pada Browser (WASM + WebGPU), callback `requestAnimationFrame` memanggil langkah yang sama per frame tanpa memblokir thread UI browser.

   ```cpp
   // Ilustrasi kontrak ringan step-based loop (kontrak ringan di aru.engine:App)
   // Bebas exception, bebas virtual, bebas tipe backend/OS.
   #include <cstdint>

   namespace aru::engine {
       enum class StepStatus : uint32_t {
           Continue = 0,
           Exit     = 1
       };

       struct FrameContext {
           float    delta_seconds{0.0f};
           uint32_t frame_index{0u};
       };

       // Desktop memanggil di dalam loop while; Web/WASM memanggil dari frame callback.
       // Implementasi konkret dipilih pada compile/link-time atau function pointer statis.
   }
   ```

2. **Abstraksi `Asset / IO` Siap Sinkron & Asinkron** — Kontrak pemuatan aset dan berkas di lapisan engine dirancang agar permintaan (`AssetRequest` → status `Pending` / `Ready` / `Failed` + hasil data) tidak mengasumsikan *blocking disk read* langsung di setiap pemanggilan.
   - Pada Desktop, pemuatan dapat dijalankan secara sinkron cepat maupun melalui worker lokal.
   - Pada Browser/WASM, implementasi dapat memetakan permintaan ke *fetch* asinkron tanpa mengubah kode scene, renderer, maupun *Visual Behavior*.

---

## 4. Prioritas Eksekusi Saat Ini

- **Fondasi Selesai (`Phase 0 – Phase 7D` + Refaktor C++26 GCC):** RHI Vulkan 1.3/1.4 + VMA + Slang, `aru.renderer` (`RenderGraph`, 2D `SpriteBatch`, 3D `Renderer3D`), `aru.engine` (`StepApp`, **ECS 2.0**, `BehaviorGraph`, **2D/3D `Collision`**, `ARUCSN 1`, `AssetRegistry`), `aru_sandbox.exe` (Interactive ECS 2.0 + Collision Arena & Play Scene 3D+2D terpadu), serta shell `aru.ui` & `aru.editor` yang terisolasi (**0 byte** di runtime `aru`).
- **Jalur Runtime Engine (`Phase 8 – Phase 12`, [roadmap.md](roadmap.md)):**
  1. **Phase 8 (Berikutnya):** *Rendering 3D & 2D Next-Level* (*Directional Shadow Mapping* & *Point Lights*, *Textured 3D* / glTF 2.0 minimal, *Sprite Animation* & *Tilemap*).
  2. **Phase 9:** *Gameplay Systems, Kinematics & Audio* (`shapeCast`/`moveAndSlide`, *Event Bus* & *Prefab*, `aru.core:audio`).
  3. **Phase 10:** *Particles, Animation & Post-Processing* (*Instanced Particles*, *Keyframe/Skeletal Animation*, HDR/Bloom/ACES Tonemapping/FXAA).
  4. **Phase 11:** *Profiling, Asset Packaging & Showcase Game* (GPU *Timestamp Queries*, `.arupak`, *Showcase Mini-Game*).
  5. **Phase 12 (Disampingkan Sementara):** *Multi-Target Portability* (Linux Wayland/X11 & Web/WASM + WebGPU).
- **Jalur UI & Aplikasi Paralel (`UI-0`–`UI-6`, [ui-roadmap.md](ui-roadmap.md)):** Dikerjakan terpisah pada branch `interface` untuk motion engine SDF (*Slide*, *Morph*, *Shared Element Transitions*), *Command Palette*, dan *Project Hub*.

---

## 5. Referensi Terkait

- [AGENTS.md](../AGENTS.md) — Protokol orkestrasi, konvensi modul C++26, & aturan Zero Exceptions / Zero Virtualism
- [Arsitektur Besar](architecture.md) — Diagram layer, batas impor, *hybrid ownership*, & isolasi tooling
- [Arsitektur `aru.ui` & `aru.editor`](ui-editor-architecture.md) — Cetak biru 4 lapisan `aru.ui`, shell `aru.editor`, wireframe 3 mode, & kontrak `ThemeTokens`
- [Roadmap Engine Runtime](roadmap.md) — Urutan fase & milestone verifikasi dari Phase 0 hingga Phase 12
- [Roadmap UI & Aplikasi](ui-roadmap.md) — Jalur paralel `UI-0`–`UI-6` pada branch `interface`
- [Referensi API Graphics](api/graphics.md) — RHI Vulkan 1.3/1.4 (`aru.core:graphics.*`)
- [Referensi API Engine](api/engine.md) — `StepApp`, `Behavior`, **ECS 2.0**, `Collision`, `ARUCSN 1`, & `AssetRegistry`
