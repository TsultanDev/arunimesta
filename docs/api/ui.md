# Referensi API UI — `aru.ui` (*Headless Core*)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.ui`** beserta keenam partisinya. Seluruh deklarasi, nilai default, struct, enum, dan signature di bawah mengacu langsung pada implementasi aktual Phase 5B.

> **Isolasi Tooling & Konvensi Utama:**
> - Primary module adalah **`aru.ui`** dengan namespace **`aru::ui`**, dan target CMake **`aru_ui`**.
> - **0 byte di build game:** `aru.ui` **tidak** di-re-export oleh facade publik `aru` ([engine/modules/aru.cppm](../../engine/modules/aru.cppm)) dan **tidak** memiliki referensi sedikit pun ke `aru::graphics` maupun backend OS/GPU — 100% *headless* dan hanya bergantung pada `aru_core` (`aru::base`, `aru::math`, `aru::windowing::Event`/`InputState`).
> - **Opsi A Hybrid:** Memadukan *retained state* ringan di `UiContext` (`splitter`, `tabBar`, `scroll`, `graphCanvas`, fokus/hover/aktif) dengan deklarasi *immediate* & *2-pass layout solver* berbasis array datar (`LayoutTree`) yang menghasilkan daftar perintah gambar independen GPU (`UiDrawCommand`).
> - **Zero Exceptions & Zero Virtualism:** Tanpa `throw`/`try`/`catch`, `virtual`, vtable, RTTI, maupun `std::function`. Callback `CommandHistory` menggunakan *plain function pointer* + `void* userState`.

---

## 1. Ringkasan Modul & Pemetaan File

### Primary Module & Partisi `aru.ui:*`

| Modul / Partisi | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- |
| `aru.ui` | [engine/modules/ui/lib.cppm](../../engine/modules/ui/lib.cppm) | — (*facade*) | Me-re-export `:Types`, `:Theme`, `:Layout`, `:Command`, `:Context`, `:Widgets` |
| `aru.ui:Types` | [types.cppm](../../engine/modules/ui/types.cppm) | — (*interface-only*) | `WidgetId`, `makeWidgetId()`, `combineWidgetId()`, `Color`, `DrawPrimitiveKind`, `UiDrawCommand`, `UiRefreshMode`, `FrameRefreshHint`, `TextMetrics` |
| `aru.ui:Theme` | [theme.cppm](../../engine/modules/ui/theme.cppm) | — (*interface-only*) | `ThemeTokens` (6 kategori), `wireframeNeutralTheme()`, `darkDefaultTheme()` |
| `aru.ui:Layout` | [layout.cppm](../../engine/modules/ui/layout.cppm) | [layout.cpp](../../engine/sources/ui/layout.cpp) | `LayoutDirection`, `SizeMode`, `SizeSpec`, `LayoutAlign`, `LayoutNodeDesc`, `LayoutNode`, `LayoutTree` (*2-pass solver* & *water-fill*) |
| `aru.ui:Command` | [command.cppm](../../engine/modules/ui/command.cppm) | [command.cpp](../../engine/sources/ui/command.cpp) | `CommandTypeId`, `maxCommandPayloadBytes`, `CommandPayload`, `packCommandPayload()`, `unpackCommandPayload()`, `Command`, `CommandApplyFn`, `CommandUndoFn`, `CommandHandler`, `CommandHistory` |
| `aru.ui:Context` | [context.cppm](../../engine/modules/ui/context.cppm) | [context.cpp](../../engine/sources/ui/context.cpp) | `UiContext`, `UiContextOwner`, `createUiContext()`, `handle::UiContext` |
| `aru.ui:Widgets` | [widgets.cppm](../../engine/modules/ui/widgets.cppm) | [widgets.cpp](../../engine/sources/ui/widgets.cpp) | `PanelDesc`, `ButtonResult`, `ViewportSlotResult`, `GraphCanvasDesc`, `GraphNodeResult`, `beginPanel()`/`endPanel()`, `label()`, `button()`, `toggle()`, `sliderFloat()`, `splitter()`, `tabBar()`, `viewportSlot()`, `beginGraphCanvas()`/`graphNode()`/`graphEdge()`/`endGraphCanvas()` |

### Grafik Impor Internal

```mermaid
flowchart LR
    Core["aru.core"]
    Types[":Types"]
    Theme[":Theme"]
    Layout[":Layout"]
    Command[":Command"]
    Context[":Context"]
    Widgets[":Widgets"]

    Core --> Types
    Core --> Layout
    Core --> Command
    Core --> Context
    Core --> Widgets

    Types --> Theme
    Types --> Layout
    Types --> Context
    Theme --> Context
    Layout --> Context
    Types --> Widgets
    Layout --> Widgets
    Context --> Widgets
```

### Cara Mengimpor

Tautkan target CMake **`aru_ui`** (bukan `aru`), lalu impor:

```cpp
import aru.ui;
import aru.core;
```

---

## 2. `aru.ui:Types`

Sumber: [engine/modules/ui/types.cppm](../../engine/modules/ui/types.cppm) · Namespace: `aru::ui`

### `WidgetId` & Helper Hash (FNV-1a 64-bit)

```cpp
struct WidgetId {
    uint64_t value{0u};

    [[nodiscard]] constexpr bool isValid() const noexcept;
    [[nodiscard]] constexpr bool operator==(const WidgetId&) const noexcept = default;
};

[[nodiscard]] constexpr WidgetId makeWidgetId(std::string_view label, WidgetId scope = {}) noexcept;
[[nodiscard]] constexpr WidgetId combineWidgetId(WidgetId parent, uint64_t childKey) noexcept;
```

- `makeWidgetId(label, scope)`: menghasilkan hash FNV-1a 64-bit deterministik (di-*seed* dengan byte `scope.value` bila valid). Jika `label` kosong, mengembalikan `scope` apa adanya. Hasil hash `0u` digeser ke `1u` agar ID non-kosong selalu valid.
- `combineWidgetId(parent, childKey)`: menggabungkan `parent` dengan kunci numerik `childKey` (digunakan misalnya untuk ID item `tabBar`).

### `Color`

```cpp
struct Color {
    float r{0.0f};
    float g{0.0f};
    float b{0.0f};
    float a{1.0f};

    [[nodiscard]] static constexpr Color fromRgba8(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255u) noexcept;
    [[nodiscard]] constexpr Color        withAlpha(float alpha) const noexcept;
    [[nodiscard]] constexpr bool         operator==(const Color&) const noexcept = default;
};
```

### Primitif Gambar (`DrawPrimitiveKind` & `UiDrawCommand`)

```cpp
enum class DrawPrimitiveKind : uint32_t {
    Rect            = 0,
    RoundedRect     = 1,
    Border          = 2,
    BezierEdge      = 3,
    TextGlyph       = 4,
    ViewportTexture = 5
};

struct UiDrawCommand {
    DrawPrimitiveKind kind{DrawPrimitiveKind::Rect};
    aru::math::Rect   bounds{};
    aru::math::Rect   clipRect{};
    Color             color{};
    float             cornerRadius{0.0f};
    float             thickness{1.0f};
    aru::math::Vec2   p0{};
    aru::math::Vec2   p1{};
    aru::math::Vec2   p2{};
    aru::math::Vec2   p3{};
    uint64_t          resourceHandleId{0u};
    uint32_t          textOffset{0u};
    uint32_t          textLength{0u};
};
```

- `resourceHandleId` menyimpan handle tekstur *opaque* untuk `ViewportTexture` (tanpa dependensi ke `aru::graphics`).
- `textOffset` dan `textLength` mengindeks buffer teks per-frame yang dibaca lewat `handle::UiContext::commandText(cmd)`.

### Kebijakan Refresh & `TextMetrics`

```cpp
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

struct TextMetrics {
    float charWidth{8.0f};
    float lineHeight{16.0f};

    [[nodiscard]] constexpr aru::math::Vec2 measureText(std::string_view text) const noexcept;
};
```

`measureText()` menghitung ukuran bounding box monospace untuk string satu baris maupun multi-baris (`\n`, mengabaikan `\r`); mengembalikan `{0.0f, 0.0f}` untuk string kosong.

---

## 3. `aru.ui:Theme`

Sumber: [engine/modules/ui/theme.cppm](../../engine/modules/ui/theme.cppm) · Namespace: `aru::ui` · Impor internal: `:Types`

`ThemeTokens` memisahkan seluruh karakter visual dari kode widget ke dalam **6 kategori**:

```cpp
struct ThemeTokens {
    // 1. Color roles (18 token)
    Color bgCanvas{};
    Color bgPanel{};
    Color bgElevated{};
    Color bgInput{};
    Color textPrimary{};
    Color textSecondary{};
    Color textMuted{};
    Color textOnAccent{};
    Color accentPrimary{};
    Color accentHover{};
    Color accentMuted{};
    Color borderSubtle{};
    Color borderStrong{};
    Color borderFocus{};
    Color statusOk{};
    Color statusWarn{};
    Color statusError{};
    Color badgeVulkanOnly{};

    // 2. Spacing scale (basis 4px)
    float space1{4.0f};
    float space2{8.0f};
    float space3{12.0f};
    float space4{16.0f};
    float space6{24.0f};
    float space8{32.0f};

    // 3. Corner radius
    float radiusNone{0.0f};
    float radiusSm{2.0f};
    float radiusMd{4.0f};
    float radiusLg{8.0f};
    float radiusPill{999.0f};

    // 4. Typography scale
    TextMetrics fontUiSm{7.0f, 14.0f};
    TextMetrics fontUiBody{8.0f, 16.0f};
    TextMetrics fontUiHeading{10.0f, 22.0f};
    TextMetrics fontMono{8.0f, 16.0f};

    // 5. Border & elevation
    float strokeThin{1.0f};
    float strokeMedium{2.0f};
    float strokeFocus{2.0f};
    float shadowLevel0{0.0f};
    float shadowLevel1{4.0f};
    float shadowLevel2{8.0f};

    // 6. State tokens
    float stateHoverAlpha{0.12f};
    float statePressedAlpha{0.24f};
    float stateSelectedAlpha{0.20f};
    float stateDisabledAlpha{0.45f};
};

[[nodiscard]] constexpr ThemeTokens wireframeNeutralTheme() noexcept;
[[nodiscard]] constexpr ThemeTokens darkDefaultTheme() noexcept;
```

- **`wireframeNeutralTheme()`:** Palet abu-abu netral (*grayscale*), `radiusNone = radiusSm = 0.0f`, `radiusMd = radiusLg = 2.0f`, dan `shadowLevel1 = shadowLevel2 = 0.0f` — dipakai sebagai tema default untuk pengujian struktur *wireframe*.
- **`darkDefaultTheme()`:** Palet gelap dengan aksen biru dan status semantik hijau/kuning/merah serta mempertahankan radius & bayangan default `ThemeTokens`.

---

## 4. `aru.ui:Layout`

Sumber: [engine/modules/ui/layout.cppm](../../engine/modules/ui/layout.cppm) · Implementasi: [engine/sources/ui/layout.cpp](../../engine/sources/ui/layout.cpp) · Namespace: `aru::ui`

### Enum & Deskripsi Node

```cpp
enum class LayoutDirection : uint32_t {
    Row    = 0,
    Column = 1
};

enum class SizeMode : uint32_t {
    Fixed    = 0,
    Fill     = 1,
    Fit      = 2,
    Fraction = 3
};

struct SizeSpec {
    SizeMode mode{SizeMode::Fill};
    float    value{1.0f};
    float    minSize{0.0f};
    float    maxSize{1.0e9f};

    [[nodiscard]] static constexpr SizeSpec fixed(float v, float minV = 0.0f, float maxV = 1.0e9f) noexcept;
    [[nodiscard]] static constexpr SizeSpec fill(float weight = 1.0f, float minV = 0.0f, float maxV = 1.0e9f) noexcept;
    [[nodiscard]] static constexpr SizeSpec fit(float minV = 0.0f, float maxV = 1.0e9f) noexcept;
    [[nodiscard]] static constexpr SizeSpec fraction(float f, float minV = 0.0f, float maxV = 1.0e9f) noexcept;
};

enum class LayoutAlign : uint32_t {
    Start   = 0,
    Center  = 1,
    End     = 2,
    Stretch = 3
};

struct LayoutNodeDesc {
    WidgetId              id{};
    LayoutDirection       direction{LayoutDirection::Column};
    SizeSpec              width{SizeSpec::fill()};
    SizeSpec              height{SizeSpec::fill()};
    aru::math::EdgeInsets padding{};
    float                 gap{0.0f};
    LayoutAlign           crossAlign{LayoutAlign::Stretch};
    bool                  clipsChildren{true};
};

struct LayoutNode {
    LayoutNodeDesc  desc{};
    uint32_t        parent{aru::base::invalidIndex};
    uint32_t        firstChild{aru::base::invalidIndex};
    uint32_t        lastChild{aru::base::invalidIndex};
    uint32_t        nextSibling{aru::base::invalidIndex};
    aru::math::Vec2 intrinsicSize{};
    aru::math::Vec2 measuredSize{};
    aru::math::Rect computedRect{};
    aru::math::Rect clipRect{};
};
```

### `LayoutTree` (*2-Pass Solver* & *Water-Fill*)

```cpp
class LayoutTree {
    public:
    LayoutTree() noexcept = default;

    LayoutTree(const LayoutTree&)            = delete;
    LayoutTree& operator=(const LayoutTree&) = delete;

    LayoutTree(LayoutTree&&) noexcept            = default;
    LayoutTree& operator=(LayoutTree&&) noexcept = default;

    void clear() noexcept;

    uint32_t beginNode(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize = {});
    uint32_t addLeaf(const LayoutNodeDesc& desc, aru::math::Vec2 intrinsicSize = {});
    bool     endNode() noexcept;

    void solve(aru::math::Rect rootBounds) noexcept;

    [[nodiscard]] uint32_t          nodeCount() const noexcept;
    [[nodiscard]] const LayoutNode* node(uint32_t index) const noexcept;
    [[nodiscard]] LayoutNode*       nodeMutable(uint32_t index) noexcept;
    [[nodiscard]] const LayoutNode* findById(WidgetId id) const noexcept;
};
```

- **Struktur datar:** Seluruh node disimpan berurutan di satu `std::vector<LayoutNode>` dengan tautan indeks (`parent`, `firstChild`, `lastChild`, `nextSibling`).
- **Pass 1 (`measureNode` *bottom-up*):** Menghitung `measuredSize` tiap node berdasarkan ukuran intrinsik, akumulasi anak (`mainSum`, `crossMax`, `gap`), `padding`, serta *clamp* `[minSize, maxSize]`.
- **Pass 2 (`arrangeNode` *top-down*):**
  1. **Pass 2a:** Mengalokasikan ukuran utama untuk anak `Fixed`, `Fit`, dan `Fraction` (`usableMain * clamp(value, 0, 1)`), lalu menandainya sebagai *locked*.
  2. **Pass 2b (*Water-fill*):** Membagikan ruang tersisa ke seluruh anak `Fill` secara proporsional terhadap bobot `value`. Bila ada anak yang menyentuh `minSize` atau `maxSize`, anak tersebut dikunci (*locked*) dan sisa ruang didistribusikan ulang ke anak `Fill` lain sampai stabil.
  3. **Pass 2c:** Menentukan ukuran & offset *cross-axis* sesuai `crossAlign`, menurunkan `clipRect` hierarkis (`parentClip.intersect(rect)` bila `clipsChildren`), lalu melanjutkan rekursi ke seluruh anak.

---

## 5. `aru.ui:Command`

Sumber: [engine/modules/ui/command.cppm](../../engine/modules/ui/command.cppm) · Implementasi: [engine/sources/ui/command.cpp](../../engine/sources/ui/command.cpp) · Namespace: `aru::ui`

### Payload & Command Bus (Zero-Virtualism)

```cpp
using CommandTypeId = uint32_t;

inline constexpr size_t maxCommandPayloadBytes = 64u;

struct CommandPayload {
    std::array<std::byte, maxCommandPayloadBytes> bytes{};
    uint32_t                                      size{0u};
};

template <typename T>
[[nodiscard]] CommandPayload packCommandPayload(const T& value) noexcept;

template <typename T>
[[nodiscard]] std::optional<T> unpackCommandPayload(const CommandPayload& payload) noexcept;

struct Command {
    CommandTypeId  typeId{0u};
    std::string    label{};
    CommandPayload payload{};
};

using CommandApplyFn = aru::base::Result<void> (*)(void* userState, const CommandPayload& payload);
using CommandUndoFn  = aru::base::Result<void> (*)(void* userState, const CommandPayload& payload);

struct CommandHandler {
    CommandTypeId  typeId{0u};
    CommandApplyFn apply{};
    CommandUndoFn  undo{};
    void*          userState{};
};
```

- `packCommandPayload<T>` / `unpackCommandPayload<T>` memvalidasi `std::is_trivially_copyable_v<T>` dan `sizeof(T) <= maxCommandPayloadBytes` saat *compile-time* (`static_assert`), lalu memakai `std::memcpy`. `unpackCommandPayload<T>` mengembalikan `std::nullopt` bila `payload.size != sizeof(T)`.

### `CommandHistory`

```cpp
class CommandHistory {
    public:
    explicit CommandHistory(size_t maxDepthLimit = 128u) noexcept;

    [[nodiscard]] aru::base::Result<void> registerHandler(CommandHandler handler);
    [[nodiscard]] aru::base::Result<void> execute(const Command& command);
    [[nodiscard]] aru::base::Result<bool> undo();
    [[nodiscard]] aru::base::Result<bool> redo();

    [[nodiscard]] bool             canUndo() const noexcept;
    [[nodiscard]] bool             canRedo() const noexcept;
    [[nodiscard]] size_t           undoCount() const noexcept;
    [[nodiscard]] size_t           redoCount() const noexcept;
    [[nodiscard]] std::string_view lastUndoLabel() const noexcept;
    [[nodiscard]] std::string_view lastRedoLabel() const noexcept;

    void clear() noexcept;
};
```

- **Validasi handler:** `registerHandler()` mengembalikan `ErrorCode::InvalidArgument` jika `apply` atau `undo` bernilai `nullptr`, serta `ErrorCode::AlreadyExists` bila `typeId` sudah terdaftar.
- **Eksekusi transaksional:** `execute()` mengembalikan `ErrorCode::NotFound` jika handler tidak ditemukan; riwayat hanya diperbarui bila `apply()` sukses. Perintah baru memotong ekor *redo* di atas `cursor`.
- **Batas kedalaman:** Saat riwayat melebihi `maxDepth`, entri paling lama dibuang (*evicted*). Bila `maxDepth == 0u`, perintah tetap dijalankan tanpa menyimpan riwayat undo.
- **`undo()` / `redo()`:** Mengembalikan `false` bila tumpukan kosong, `true` bila berhasil, atau `Error` bila handler tidak ditemukan atau callback gagal.

---

## 6. `aru.ui:Context`

Sumber: [engine/modules/ui/context.cppm](../../engine/modules/ui/context.cppm) · Implementasi: [engine/sources/ui/context.cpp](../../engine/sources/ui/context.cpp) · Namespace: `aru::ui`

### `UiContext` (Pinned Data Class) & Factory

```cpp
using UiContextOwner = aru::base::Owner<UiContext>;

[[nodiscard]] aru::base::Result<UiContextOwner> createUiContext(const ThemeTokens& theme = wireframeNeutralTheme());
```

- `UiContext` memenuhi `aru::base::PinnedDataClass<UiContext>` (copy & move `= delete`, konstruktor `private`, destruktor `public noexcept`).
- `createUiContext()` mengalokasikan menggunakan `new (std::nothrow)` dan mengembalikan `ErrorCode::OutOfMemory` bila gagal, lalu membungkusnya via `aru::base::adoptOwner()`.

### `handle::UiContext`

```cpp
namespace handle {
    class UiContext {
        public:
        explicit UiContext(aru::ui::UiContext& target) noexcept;

        UiContext(const UiContext&) noexcept = default;
        UiContext(UiContext&&) noexcept      = default;

        void                             setTheme(const ThemeTokens& newTheme) noexcept;
        [[nodiscard]] const ThemeTokens& theme() const noexcept;

        void                           setRefreshMode(UiRefreshMode mode) noexcept;
        [[nodiscard]] UiRefreshMode    refreshMode() const noexcept;
        [[nodiscard]] FrameRefreshHint refreshHint() const noexcept;
        void                           requestContinuousRefresh() noexcept;

        void                                            feedEvents(std::span<const aru::windowing::Event> events) noexcept;
        [[nodiscard]] const aru::windowing::InputState& input() const noexcept;

        void beginFrame(aru::math::Rect viewport, float deltaSeconds) noexcept;
        void endFrame() noexcept;

        void                   pushId(std::string_view scope) noexcept;
        void                   popId() noexcept;
        [[nodiscard]] WidgetId currentScopeId() const noexcept;

        [[nodiscard]] WidgetId hoveredId() const noexcept;
        [[nodiscard]] WidgetId activeId() const noexcept;
        [[nodiscard]] WidgetId focusedId() const noexcept;
        void                   setFocusedId(WidgetId id) noexcept;

        [[nodiscard]] std::optional<aru::math::Rect> findWidgetRect(WidgetId id) const noexcept;
        [[nodiscard]] std::span<const UiDrawCommand> drawCommands() const noexcept;
        [[nodiscard]] std::string_view               commandText(const UiDrawCommand& command) const noexcept;

        [[nodiscard]] uint64_t frameCount() const noexcept;
        [[nodiscard]] uint32_t layoutNodeCount() const noexcept;
    };
}
```

### Kontrak Siklus Frame, Guard Kursor & Transisi `FrameRefreshHint`

- **Model Opsi A Hybrid:**
  - *Retained state* antar-frame: `splitterStates`, `tabBarStates`, `scrollStates`, `graphCanvasStates`, `prevFrameRects` (dipakai *hit-test* 1-frame lebih dulu sebelum layout frame aktif selesai), serta `hoveredId`/`activeId`/`focusedId`.
  - *Declarative 2-pass* tiap frame: `beginFrame()` mereset `LayoutTree`, `deferredDraws`, `frameDrawCommands`, dan `frameTextBuffer` lalu membuka root node `__aru_ui_root`; `endFrame()` menutup stack node terbuka, menjalankan `LayoutTree::solve(viewport)`, memperbarui `prevFrameRects`, menyelesaikan seluruh `DeferredDrawItem` menjadi `UiDrawCommand`, memproses navigasi keyboard `Tab` / `Shift+Tab`, melepas `activeId` bila semua tombol mouse dilepas, lalu menetapkan `refreshHint()`.
- **Guard `hasCursorPosition` (anti *phantom hover*):** Sebelum ada event `MouseMoved`, `MouseButtonDown`, atau `MouseButtonUp` yang masuk ke `feedEvents()`, `hasCursorPosition` bernilai `false` sehingga *hit-test* tidak memicu *hover* palsu di koordinat awal `(0, 0)`.
- **Transisi `FrameRefreshHint` (evaluasi di `endFrame()`):**
  - **`Continuous`:** jika `refreshMode() == UiRefreshMode::Uncapped`, `requestContinuousRefresh()` dipanggil pada frame tersebut, atau `activeId().isValid()` (mis. sedang drag widget/pan canvas).
  - **`RedrawOnce`:** jika `frameCount() == 1u`, ada event baru (`hadEventsThisFrame`), tema berubah (`setTheme()`), viewport berubah, **mode refresh berubah (`setRefreshMode()` hanya menyalakan flag *dirty* `refreshModeChangedThisFrame` bila nilai baru berbeda)**, *hover* berubah, atau *fokus* berubah.
  - **`Idle`:** bila tidak ada satu pun kondisi di atas yang aktif.

---

## 7. `aru.ui:Widgets`

Sumber: [engine/modules/ui/widgets.cppm](../../engine/modules/ui/widgets.cppm) · Implementasi: [engine/sources/ui/widgets.cpp](../../engine/sources/ui/widgets.cpp) · Namespace: `aru::ui`

### Struct Deskripsi & Hasil

```cpp
struct PanelDesc {
    LayoutDirection       direction{LayoutDirection::Column};
    SizeSpec              width{SizeSpec::fill()};
    SizeSpec              height{SizeSpec::fill()};
    aru::math::EdgeInsets padding{};
    float                 gap{0.0f};
    bool                  drawBackground{true};
    bool                  drawBorder{true};
    bool                  elevated{false};
};

struct ButtonResult {
    bool            clicked{false};
    bool            hovered{false};
    bool            held{false};
    aru::math::Rect rect{};
};

struct ViewportSlotResult {
    aru::math::Rect bounds{};
    bool            hovered{false};
    bool            focused{false};
    aru::math::Vec2 localMousePos{};
};

struct GraphCanvasDesc {
    aru::math::Vec2 defaultPan{};
    float           defaultZoom{1.0f};
    SizeSpec        width{SizeSpec::fill()};
    SizeSpec        height{SizeSpec::fill()};
};

struct GraphNodeResult {
    aru::math::Rect screenRect{};
    bool            selected{false};
    bool            dragged{false};
};
```

### Fungsi Widget

```cpp
void beginPanel(handle::UiContext& ui, std::string_view id, const PanelDesc& desc = {});
void endPanel(handle::UiContext& ui);

void label(handle::UiContext& ui, std::string_view text);

[[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text);
bool toggle(handle::UiContext& ui, std::string_view text, bool& value);
bool sliderFloat(handle::UiContext& ui, std::string_view text, float& value, float minVal, float maxVal);
bool splitter(handle::UiContext& ui, std::string_view id, LayoutDirection direction, float& ratio, float minRatio = 0.1f, float maxRatio = 0.9f);
bool tabBar(handle::UiContext& ui, std::string_view id, std::span<const std::string_view> labels, uint32_t& activeIndex);

[[nodiscard]] ViewportSlotResult viewportSlot(
    handle::UiContext& ui,
    std::string_view   id,
    uint64_t           textureHandleId,
    SizeSpec           width  = SizeSpec::fill(),
    SizeSpec           height = SizeSpec::fill()
);

void beginGraphCanvas(handle::UiContext& ui, std::string_view id, const GraphCanvasDesc& desc = {});
[[nodiscard]] GraphNodeResult graphNode(
    handle::UiContext& ui,
    std::string_view   id,
    std::string_view   title,
    aru::math::Vec2&   position,
    aru::math::Vec2    size = {180.0f, 80.0f}
);
void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos);
void endGraphCanvas(handle::UiContext& ui);
```

### Perilaku Interaksi Utama

- **`beginPanel` / `endPanel`:** Membuka kontainer `LayoutTree` dengan `clipsChildren = true`, opsional menggambar background & border, serta mendorong/mengeluarkan `pushId`/`popId` untuk scoping ID anak.
- **`label`:** Leaf teks berukuran `fit()` mengikuti `theme().fontUiBody`.
- **`button`:** Fokus via `Tab` atau klik; klik terjadi saat mouse dilepas di atas tombol atau saat tombol `Enter`/`Space` ditekan ketika fokus.
- **`toggle`:** Baris kotak centang + label; membalik `value` pada pelepasan klik di atas widget atau `Enter`/`Space` saat fokus, dan mengembalikan `true` bila berubah.
- **`sliderFloat`:** Menggeser `value` secara linier mengikuti posisi kursor horizontal dan meng-*clamp* ke `[minVal, maxVal]` (mengembalikan `true` bila berubah).
- **`splitter`:** Menyimpan *retained* `ratio` di `UiContext` (di-*clamp* ke `[minRatio, maxRatio]`); rasio dihitung relatif terhadap ukuran `parentRect` yang ter-cache (fallback `viewport`).
- **`tabBar`:** Menyimpan *retained* `activeIndex` di `UiContext`; setiap tab diberi ID `combineWidgetId(id, index + 1u)` dan mendukung aktivasi mouse maupun `Enter`/`Space` saat fokus.
- **`viewportSlot`:** Mendaftarkan area `DrawPrimitiveKind::ViewportTexture` dengan `resourceHandleId = textureHandleId` serta mengembalikan `localMousePos` relatif terhadap sudut kiri-atas slot.
- **`beginGraphCanvas` / `graphNode` / `graphEdge` / `endGraphCanvas`:**
  - *Zoom* via scroll wheel di-*clamp* ke `[0.25f, 4.0f]`.
  - *Pan* dengan drag tombol mouse tengah/kanan, atau drag tombol kiri pada area kosong canvas (`nodeClaimedLeftPress == false`).
  - `graphNode` mengklaim klik kiri terlebih dahulu untuk menggeser `position` dalam koordinat dunia canvas (dibagi `safeZoom`).
  - `graphEdge` memancarkan primitif `DrawPrimitiveKind::BezierEdge` dengan titik kontrol kubik horizontal di antara `fromPos` dan `toPos`.

---

## 8. Contoh Penggunaan *Headless* C++23

```cpp
#include <array>
#include <cstdint>
#include <span>

import aru.ui;
import aru.core;

namespace {
    struct StepPayload {
        int32_t delta{0};
    };

    struct CounterState {
        int32_t count{0};
    };

    aru::base::Result<void> applyStep(void* userState, const aru::ui::CommandPayload& payload) {
        const auto data = aru::ui::unpackCommandPayload<StepPayload>(payload);
        if (userState == nullptr || !data.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid step payload.");
        }
        static_cast<CounterState*>(userState)->count += data->delta;
        return {};
    }

    aru::base::Result<void> undoStep(void* userState, const aru::ui::CommandPayload& payload) {
        const auto data = aru::ui::unpackCommandPayload<StepPayload>(payload);
        if (userState == nullptr || !data.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Invalid step payload.");
        }
        static_cast<CounterState*>(userState)->count -= data->delta;
        return {};
    }
}

int main() {
    auto ctxResult = aru::ui::createUiContext(aru::ui::wireframeNeutralTheme());
    if (!ctxResult.has_value()) {
        return 1;
    }

    aru::ui::UiContextOwner    owner = std::move(ctxResult.value());
    aru::ui::handle::UiContext ui{*owner};

    CounterState            state{};
    aru::ui::CommandHistory history{64u};
    constexpr aru::ui::CommandTypeId stepCmd = 1u;
    if (!history.registerHandler({stepCmd, applyStep, undoStep, &state}).has_value()) {
        return 1;
    }

    const aru::math::Rect viewport{0.0f, 0.0f, 800.0f, 600.0f};
    const auto renderFrame = [&](std::span<const aru::windowing::Event> events) {
        ui.feedEvents(events);
        ui.beginFrame(viewport, 0.016f);
        aru::ui::beginPanel(ui, "toolbar", {.padding = aru::math::EdgeInsets::uniform(8.0f), .gap = 6.0f});
        if (aru::ui::button(ui, "Increment").clicked) {
            (void)history.execute({stepCmd, "Increment", aru::ui::packCommandPayload(StepPayload{1})});
        }
        aru::ui::endPanel(ui);
        ui.endFrame();
    };

    // Frame 1: RedrawOnce, Frame 2 tanpa event: Idle.
    renderFrame({});
    const bool firstRedraw = (ui.refreshHint() == aru::ui::FrameRefreshHint::RedrawOnce);
    renderFrame({});
    const bool secondIdle  = (ui.refreshHint() == aru::ui::FrameRefreshHint::Idle);

    // Simulasi klik keyboard pada tombol (Tab -> Enter).
    const std::array<aru::windowing::Event, 1> focusTab{{{.type = aru::windowing::EventType::KeyDown, .key = aru::windowing::KeyCode::Tab}}};
    const std::array<aru::windowing::Event, 2> pressEnter{{
        {.type = aru::windowing::EventType::KeyDown, .key = aru::windowing::KeyCode::Enter},
        {.type = aru::windowing::EventType::KeyUp, .key = aru::windowing::KeyCode::Enter}
    }};
    renderFrame(focusTab);
    renderFrame(pressEnter);

    const bool undone = history.undo().value_or(false);
    return (firstRedraw && secondIdle && undone && state.count == 0) ? 0 : 1;
}
```

---

## 9. Status Verifikasi

Unit test [tests/ui_tests.cpp](../../tests/ui_tests.cpp) (`aru_ui_tests`) terverifikasi **7/7 PASS** (100% ***headless*** tanpa window maupun GPU):

1. `ui.WidgetId and TextMetrics`
2. `ui.LayoutTree 2-pass solver`
3. `ui.CommandHistory transactional Undo/Redo`
4. `ui.ThemeTokens skin swap`
5. `ui.Widgets headless interaction`
6. `ui.GraphCanvas pan, node drag, and bezier edge`
7. `ui.FrameRefreshHint policy`

Seluruh tipe utama diverifikasi dengan `static_assert`: `PinnedDataClass<UiContext>` serta `!std::is_polymorphic_v<...>` pada `WidgetId`, `Color`, `UiDrawCommand`, `TextMetrics`, `ThemeTokens`, `SizeSpec`, `LayoutNodeDesc`, `LayoutNode`, `LayoutTree`, `CommandPayload`, `Command`, `CommandHandler`, `CommandHistory`, `UiContext`, dan `handle::UiContext`.

---

## 10. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Blueprint Opsi A, wireframe 3 mode, & alur *Wireframe → Mockup → Implementasi*
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](math.md) — Dokumentasi lengkap `aru.core:math.*`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*` (`Event` & `InputState`)
- [Panduan Build](../building.md) — Target `aru_ui`, preset CMake, & pengujian
- [Coding Style](../coding-style.md) — Konvensi penamaan, formatting, & anatomi `.cppm` / `.cpp`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
