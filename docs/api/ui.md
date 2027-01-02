# Referensi API UI — `aru.ui` (*Headless Core*)

Dokumen ini adalah referensi API resmi untuk primary module **`aru.ui`** beserta keenam partisinya. Seluruh deklarasi, nilai default, struct, enum, dan signature di bawah mengacu langsung pada implementasi aktual **Phase 5B–7C** beserta **UI Visual Polish Pass**.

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
| `aru.ui` | [engine/modules/ui/lib.cppm](../../engine/modules/ui/lib.cppm) | — (*facade*) | Me-re-export `:Types`, `:Animation`, `:Theme`, `:Layout`, `:Command`, `:Context`, `:Widgets` |
| `aru.ui:Types` | [types.cppm](../../engine/modules/ui/types.cppm) | — (*interface-only*) | `WidgetId`, `makeWidgetId()`, `combineWidgetId()`, `Color`, `TextAlign`, `UiFontStyle`, `UiIconId` (`None=0..Check=31`), `DrawPrimitiveKind` (`0..9`), `UiDrawCommand` (`colorBottom`, `iconId`, `fontStyle`, `textAlign`), `UiRefreshMode`, `FrameRefreshHint`, `TextMetrics` (monospace & proporsional) |
| `aru.ui:Animation` | [animation.cppm](../../engine/modules/ui/animation.cppm) | [animation.cpp](../../engine/sources/ui/animation.cpp) | `EasingKind`, `CubicBezier`, `evaluateEasing()`, `evaluateCubicBezier()`, `lerpFloat()`/`lerpVec2()`/`lerpRect()`/`lerpColor()`, `SpringConfig`/`springSnappy()`/`springSmooth()`/`springGentle()`, `SpringState`/`SpringVec2`/`SpringRect`/`SpringColor`, `TweenState`, `SharedElementSnapshot`, `AnimationStore` (`animateFloat`, `animateVec2`, `animateRect`, `animateColor`, `animateTween`, `animateAppear`, `seedSharedElement`, `animateSharedElement`, `lastDeltaSeconds`, auto-GC `120` frame) |
| `aru.ui:Theme` | [theme.cppm](../../engine/modules/ui/theme.cppm) | — (*interface-only*) | `ThemeTokens` (6 kategori, 30 token warna, motion tokens, `fontMetrics(UiFontStyle)`), `wireframeNeutralTheme()`, `darkDefaultTheme()` (**Obsidian Slate**), `graphiteProTheme()` (**Graphite Pro**), `lightStudioTheme()` (**Light Studio**), `lerpThemeTokens()` |
| `aru.ui:Layout` | [layout.cppm](../../engine/modules/ui/layout.cppm) | [layout.cpp](../../engine/sources/ui/layout.cpp) | `LayoutDirection`, `SizeMode`, `SizeSpec`, `LayoutAlign`, `LayoutNodeDesc` (`scrollableY`, `scrollOffsetY`, `isFloating`, `floatingRect`), `LayoutNode` (`contentMainSize`), `LayoutTree` (*2-pass solver* & *water-fill*) |
| `aru.ui:Command` | [command.cppm](../../engine/modules/ui/command.cppm) | [command.cpp](../../engine/sources/ui/command.cpp) | `CommandTypeId`, `maxCommandPayloadBytes`, `CommandPayload`, `packCommandPayload()`, `unpackCommandPayload()`, `Command`, `CommandApplyFn`, `CommandUndoFn`, `CommandHandler`, `CommandHistory` |
| `aru.ui:Context` | [context.cppm](../../engine/modules/ui/context.cppm) | [context.cpp](../../engine/sources/ui/context.cpp) | `ActiveMenuPopup`, `ScrollState` (`visualScrollY`), `UiContext` (3 Z-layer: `deferredDraws` → `overlayDraws` → `popupDraws`, `AnimationStore`, tracking double-click & `wantsTextInput()`), `UiContextOwner`, `createUiContext()`, `handle::UiContext` (`textInputCodepoints()`, `wantsTextInput()`, `deltaSeconds()`, `setReducedMotion()`, `reducedMotion()`, `animations()`, `activeAnimationCount()`) |
| `aru.ui:Widgets` | [widgets.cppm](../../engine/modules/ui/widgets.cppm) | [widgets.cpp](../../engine/sources/ui/widgets.cpp) | `PanelSurface`, `PanelDesc` (`crossAlign`, `sharpCorners`, `blocksInput`), `ButtonTone`, `ButtonDesc` (`muted`, `accentBarLeft`), `ColorSwatchDesc`, `ButtonResult` (`doubleClicked`), `ViewportSlotResult`, `PixelCanvasResult` (`rightPressed`/`rightHeld`/`rightReleased`), `GraphCanvasDesc`, `GraphCanvasResult`, `GraphNodeDesc` (`selected`, `linkingSource`), `ScrollRegionDesc`, `GraphNodeResult` (port hover/press/right-click & world positions), `beginPanel()`/`endPanel()`, `panelHeader()`, `label()`, `labelStyled()`, `icon()`, `tooltip()`, `badge()`, `colorSwatch()`, `beginScrollRegion()`/`endScrollRegion()`, `beginOverlayPanel()`/`endOverlayPanel()`, `shouldCloseOverlay()`, `separatorVertical()`/`separatorHorizontal()`/`spacer()`, `beginMenuBar()`/`endMenuBar()`/`beginMenu()`/`menuItem()`/`menuSeparator()`/`endMenu()`, `collapsingHeader()`, `searchBox()` (tombol clear `x` & 2-stage `Escape`), `button()`, `toggle()`, `sliderFloat()`, `sliderFloatRow()` (opsional `accentColor` & `Shift+Drag` presisi 0.15x), `splitter()`, `tabBar()`, `segmentedControl()`, `dropdown()`, `viewportSlot()`, `pixelCanvas()`, `beginGraphCanvas()`/`graphNode()`/`graphEdge()` (opsional `edgeColor` + drop shadow)/`endGraphCanvas()`/`resetGraphCanvasView()` |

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

### Tipografi & Katalog Ikon (`UiFontStyle` & `UiIconId`)

```cpp
enum class UiFontStyle : uint32_t {
    Body      = 0,
    Heading   = 1,
    MonoSmall = 2
};

enum class UiIconId : uint32_t {
    None         = 0,
    Creator      = 1,
    Builder      = 2,
    Systems      = 3,
    Select       = 4,
    Move         = 5,
    Rotate       = 6,
    Scale        = 7,
    Play         = 8,
    Pause        = 9,
    Stop         = 10,
    Undo         = 11,
    Redo         = 12,
    Eye          = 13,
    EyeOff       = 14,
    Search       = 15,
    Cube         = 16,
    Pyramid      = 17,
    Sphere       = 18,
    Camera       = 19,
    Light        = 20,
    Sprite       = 21,
    Settings     = 22,
    Palette      = 23,
    Refresh      = 24,
    ChevronRight = 25,
    ChevronDown  = 26,
    Plus         = 27,
    Trash        = 28,
    Node         = 29,
    Layers       = 30,
    Check        = 31
};
```

- `UiFontStyle` memilih peran tipografi (`Body`, `Heading`, `MonoSmall`) dan dipetakan ke slot atlas bindless GPU di sisi host (`apps/editor`).
- `UiIconId` berisi sentinel `None = 0` plus **31 ikon vektor SDF** (`1..31`) yang digambar analitis di shader UI tanpa aset bitmap eksternal.

### Primitif Gambar (`DrawPrimitiveKind` & `UiDrawCommand`)

```cpp
enum class DrawPrimitiveKind : uint32_t {
    Rect                = 0,
    RoundedRect         = 1,
    Border              = 2,
    BezierEdge          = 3,
    TextGlyph           = 4,
    ViewportTexture     = 5,
    DotGrid             = 6,
    GradientRoundedRect = 7,
    SoftShadow          = 8,
    Icon                = 9
};

struct UiDrawCommand {
    DrawPrimitiveKind kind{DrawPrimitiveKind::Rect};
    aru::math::Rect   bounds{};
    aru::math::Rect   clipRect{};
    Color             color{};
    Color             colorBottom{0.0f, 0.0f, 0.0f, 0.0f};
    float             cornerRadius{0.0f};
    float             thickness{1.0f};
    aru::math::Vec2   p0{};
    aru::math::Vec2   p1{};
    aru::math::Vec2   p2{};
    aru::math::Vec2   p3{};
    uint64_t          resourceHandleId{0u};
    uint32_t          textOffset{0u};
    uint32_t          textLength{0u};
    UiIconId          iconId{UiIconId::None};
    UiFontStyle       fontStyle{UiFontStyle::Body};
};
```

- `DotGrid = 6` digunakan oleh `beginGraphCanvas()` untuk menggambar latar grid titik *procedural* dengan `p0` = offset pan dan `p1` = `{spacing, radius}` (`{20.0f * zoom, 1.25f}`).
- `GradientRoundedRect = 7` menggambar rounded rect bergradien vertikal dari `color` (atas) ke `colorBottom` (bawah) dengan radius per sudut `p2`/`p3` (`rTL, rTR, rBR, rBL`).
- `SoftShadow = 8` memancarkan bayangan elevasi lembut memakai `color` (`shadowColor`), `cornerRadius` bentuk induk, dan parameter `(offsetX, offsetY, blur, spread)` pada `p0`/`p1`.
- `Icon = 9` merender ikon SDF analitis berdasarkan `iconId` dan ketebalan `thickness`.
- `fontStyle` memilih peran tipografi untuk `TextGlyph = 4`.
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
    float                 charWidth{8.0f};
    float                 lineHeight{16.0f};
    std::array<float, 96> asciiAdvances{};
    bool                  useProportional{false};

    [[nodiscard]] constexpr float           advanceOf(char ch) const noexcept;
    [[nodiscard]] constexpr aru::math::Vec2 measureText(std::string_view text) const noexcept;
};
```

- `asciiAdvances` menyimpan *advance width* untuk 96 glif ASCII cetak (`0x20..0x7F`).
- `advanceOf(ch)`: bila `useProportional == true` dan `ch` berada di `0x20..0x7F` dengan entri `> 0.0f`, mengembalikan `asciiAdvances[ch - 0x20]`; selain itu jatuh kembali ke `charWidth` (monospace).
- `measureText()` menghitung bounding box satu baris maupun multi-baris (`\n`, mengabaikan `\r`) memakai `advanceOf(ch)`; mengembalikan `{0.0f, 0.0f}` untuk string kosong.

---

## 3. `aru.ui:Theme`

Sumber: [engine/modules/ui/theme.cppm](../../engine/modules/ui/theme.cppm) · Namespace: `aru::ui` · Impor internal: `:Types`

`ThemeTokens` memisahkan seluruh karakter visual dari kode widget ke dalam **6 kategori**:

```cpp
struct ThemeTokens {
    // 1. Color roles (30 token)
    Color bgCanvas{};
    Color bgPanel{};
    Color bgElevated{};
    Color bgInput{};
    Color bgTopBar{};
    Color bgPanelHeader{};
    Color bgSegmented{};
    Color shadowColor{};
    Color nodeTriggerTop{};
    Color nodeTriggerBottom{};
    Color nodeTransformTop{};
    Color nodeTransformBottom{};
    Color nodeMaterialTop{};
    Color nodeMaterialBottom{};
    Color textPrimary{};
    Color textSecondary{};
    Color textMuted{};
    Color textOnAccent{};
    Color accentPrimary{};
    Color accentHover{};
    Color accentMuted{};
    Color accentSecondary{};
    Color accentWarm{};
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

    [[nodiscard]] constexpr const TextMetrics& fontMetrics(UiFontStyle style) const noexcept;
};

[[nodiscard]] constexpr ThemeTokens wireframeNeutralTheme() noexcept;
[[nodiscard]] constexpr ThemeTokens darkDefaultTheme() noexcept;
```

- `fontMetrics(UiFontStyle)` memetakan `Heading` → `fontUiHeading`, `MonoSmall` → `fontMono`, dan `Body` (default) → `fontUiBody`.
- **`wireframeNeutralTheme()`:** Palet abu-abu netral (*grayscale*), termasuk `bgTopBar = (30, 30, 30)`, `bgPanelHeader = (44, 44, 44)`, `bgSegmented = (22, 22, 22)`, `shadowColor = (0, 0, 0, 0)`, gradien node abu-abu netral (`nodeTrigger*`, `nodeTransform*`, `nodeMaterial*`), `accentSecondary = (168, 168, 168)`, dan `accentWarm = (140, 140, 140)`; `radiusNone = radiusSm = 0.0f`, `radiusMd = radiusLg = 2.0f`, dan `shadowLevel1 = shadowLevel2 = 0.0f` — dipakai untuk mode *wireframe* netral.
- **`darkDefaultTheme()`:** Palet **Arunimesta Dark Theme** yang diselaraskan dengan mockup [assets/UI.jpeg](../../assets/UI.jpeg) & ikon [assets/icon.png](../../assets/icon.png):

| Token | Nilai RGBA8 | Peran |
| :--- | :--- | :--- |
| `bgCanvas` / `bgInput` | `(22, 26, 32)` / `(23, 27, 34)` | Latar canvas graph & kolom input |
| `bgPanel` / `bgElevated` | `(30, 35, 43)` / `(39, 46, 56)` | Panel dock & permukaan terangkat/popup |
| `bgTopBar` / `bgPanelHeader` / `bgSegmented` | `(25, 30, 38)` / `(34, 41, 51)` / `(19, 23, 29)` | Pita *top bar*, header panel lipat, & track `segmentedControl` |
| `shadowColor` | `(0, 0, 0, 115)` | Warna bayangan lembut `SoftShadow` (alpha `~0.45`) |
| `nodeTriggerTop` / `nodeTriggerBottom` | `(240, 138, 29)` / `(196, 98, 16)` | Gradien header node pemicu (Vulkan Amber) |
| `nodeTransformTop` / `nodeTransformBottom` | `(18, 162, 218)` / `(10, 114, 158)` | Gradien header node transformasi/aksi (Cyan) |
| `nodeMaterialTop` / `nodeMaterialBottom` | `(230, 96, 52)` / `(178, 62, 32)` | Gradien header node material/warna (Coral) |
| `textPrimary` / `textSecondary` / `textMuted` | `(228, 233, 240)` / `(154, 166, 182)` / `(105, 117, 134)` | Hierarki tipografi |
| `accentPrimary` / `accentHover` / `accentMuted` | `(10, 157, 212)` / `(38, 180, 232)` / `(22, 70, 92)` | Aksen cyan-biru utama |
| `accentSecondary` / `accentWarm` / `badgeVulkanOnly` | `(240, 138, 29)` / `(224, 86, 43)` / `(240, 138, 29)` | Aksen amber/oranye sekunder & hangat (node graph, tombol sekunder, badge) |
| `borderSubtle` / `borderStrong` / `borderFocus` | `(45, 53, 66)` / `(68, 80, 99)` / `(38, 180, 232)` | Border hierarkis & fokus |
| `statusOk` / `statusWarn` / `statusError` | `(63, 199, 122)` / `(240, 165, 43)` / `(232, 86, 92)` | Status semantik |
| `radiusSm` / `radiusMd` / `radiusLg` | `4.0f` / `6.0f` / `8.0f` | Sudut membulat panel, tombol, & node |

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
    bool                  scrollableY{false};
    float                 scrollOffsetY{0.0f};
    bool                  isFloating{false};
    aru::math::Rect       floatingRect{};
};

struct LayoutNode {
    LayoutNodeDesc  desc{};
    uint32_t        parent{aru::base::invalidIndex};
    uint32_t        firstChild{aru::base::invalidIndex};
    uint32_t        lastChild{aru::base::invalidIndex};
    uint32_t        nextSibling{aru::base::invalidIndex};
    aru::math::Vec2 intrinsicSize{};
    aru::math::Vec2 measuredSize{};
    float           contentMainSize{0.0f};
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
        [[nodiscard]] std::span<const uint32_t>         textInputCodepoints() const noexcept;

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

### Kontrak Siklus Frame, Layer Overlay, Guard Kursor & Transisi `FrameRefreshHint`

- **Model Opsi A Hybrid:**
  - *Retained state* antar-frame: `splitterStates`, `tabBarStates`, `scrollStates`, `graphCanvasStates`, `prevFrameRects` (dipakai *hit-test* 1-frame lebih dulu sebelum layout frame aktif selesai), `openMenuId`/`openMenuRect`/`openMenuTriggerRect`, serta `hoveredId`/`activeId`/`focusedId`.
  - *Declarative 2-pass* tiap frame: `beginFrame()` mereset `LayoutTree`, `deferredDraws`, `overlayDraws`, `frameDrawCommands`, `frameTextBuffer`, serta flag menu per-frame (`menuBarActive`, `menuInteractedThisFrame`, `menuOpenedThisFrame`, `closeMenuAtEndOfFrame`, `activeMenuPopup`) lalu membuka root node `__aru_ui_root`; `endFrame()` menutup stack node terbuka, menjalankan `LayoutTree::solve(viewport)`, memperbarui `prevFrameRects`, menyelesaikan seluruh `deferredDraws` terlebih dahulu lalu diikuti **`overlayDraws`** ke `frameDrawCommands` (menjamin popup menu selalu di atas widget biasa dalam *Z-order*), mengevaluasi penutupan popup menu, memproses navigasi keyboard `Tab` / `Shift+Tab`, melepas `activeId` bila semua tombol mouse dilepas, menetapkan `refreshHint()`, lalu mengosongkan `frameTextCodepoints`.
- **Layer Overlay Popup (`overlayDraws`, `ActiveMenuPopup`, & Guard *Click-Through* `closeMenuAtEndOfFrame`):**
  - Struct internal `ActiveMenuPopup` (`id`, `popupRect`, `cursorY`, `itemIndex`, `itemWidth`, `bgOverlayIndex`, `borderOverlayIndex`) menyimpan posisi baris dan indeks draw background/border di `overlayDraws` agar tinggi dan lebar akhir popup dapat diperbarui di `endMenu()`.
  - Selama `openMenuId` aktif dan `!menuBarActive`, *hit-test* widget reguler (termasuk `graphNode`) di dalam `openMenuRect` diblokir agar tidak memicu interaksi di belakang popup.
  - Memilih item menu atau mengklik ulang trigger menu yang sedang terbuka menetapkan `closeMenuAtEndOfFrame = true` sehingga popup tetap tertutup di `endFrame()` tanpa *click-through* ke widget di bawahnya. Klik kiri di luar popup (`!menuInteractedThisFrame`) atau penekanan `Escape` juga menutup popup.
- **Input Teks (`textInputCodepoints()`):** `feedEvents()` menampung seluruh `event.codepoint` non-nol dari `EventType::TextInput` ke `frameTextCodepoints` selama frame berlangsung (dibaca oleh `searchBox()`), lalu mengosongkannya di `endFrame()`.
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

enum class ButtonTone : uint32_t {
    Default   = 0,
    Primary   = 1,
    Secondary = 2,
    Ghost     = 3
};

struct ButtonDesc {
    bool             selected{false};
    ButtonTone       tone{ButtonTone::Default};
    SizeSpec         width{SizeSpec::fit()};
    bool             alignLeft{false};
    UiIconId         icon{UiIconId::None};
    UiFontStyle      fontStyle{UiFontStyle::Body};
    bool             iconOnly{false};
    std::string_view tooltip{};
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

struct PixelCanvasResult {
    aru::math::Rect bounds{};
    bool            hovered{false};
    bool            pressed{false};
    bool            held{false};
    bool            released{false};
    uint32_t        pixelX{0u};
    uint32_t        pixelY{0u};
    bool            pixelValid{false};
};

struct GraphCanvasDesc {
    aru::math::Vec2 defaultPan{};
    float           defaultZoom{1.0f};
    SizeSpec        width{SizeSpec::fill()};
    SizeSpec        height{SizeSpec::fill()};
};

struct GraphNodeDesc {
    Color            headerColor{};
    Color            headerColorBottom{0.0f, 0.0f, 0.0f, 0.0f};
    UiIconId         headerIcon{UiIconId::None};
    std::string_view subtitle{};
    bool             useCustomHeaderColor{false};
    bool             hasInputPort{true};
    bool             hasOutputPort{true};
};

struct ScrollRegionDesc {
    SizeSpec              width{SizeSpec::fill()};
    SizeSpec              height{SizeSpec::fill()};
    aru::math::EdgeInsets padding{};
    float                 gap{6.0f};
};

struct GraphNodeResult {
    aru::math::Rect screenRect{};
    bool            selected{false};
    bool            dragged{false};
    bool            clicked{false};
};
```

### Fungsi Widget

```cpp
void beginPanel(handle::UiContext& ui, std::string_view id, const PanelDesc& desc = {});
void endPanel(handle::UiContext& ui);

void label(handle::UiContext& ui, std::string_view text);
void labelStyled(handle::UiContext& ui, std::string_view text, UiFontStyle fontStyle, Color color);
void icon(handle::UiContext& ui, UiIconId iconId, float size = 14.0f, Color color = {0.0f, 0.0f, 0.0f, 0.0f});
void tooltip(handle::UiContext& ui, std::string_view text);
void badge(handle::UiContext& ui, std::string_view text, Color tint, UiIconId iconId = UiIconId::None);

void beginScrollRegion(handle::UiContext& ui, std::string_view id, const ScrollRegionDesc& desc = {});
void endScrollRegion(handle::UiContext& ui);

void beginOverlayPanel(handle::UiContext& ui, std::string_view id, aru::math::Rect rect, const PanelDesc& desc = {});
void endOverlayPanel(handle::UiContext& ui);
[[nodiscard]] bool shouldCloseOverlay(handle::UiContext& ui, aru::math::Rect overlayRect, aru::math::Rect anchorRect = {}) noexcept;

void separatorVertical(handle::UiContext& ui, float height = 20.0f);
void separatorHorizontal(handle::UiContext& ui);
void spacer(handle::UiContext& ui, SizeSpec width = SizeSpec::fill(), SizeSpec height = SizeSpec::fixed(1.0f));

void               beginMenuBar(handle::UiContext& ui, std::string_view id = "MenuBar");
void               endMenuBar(handle::UiContext& ui);
[[nodiscard]] bool beginMenu(handle::UiContext& ui, std::string_view label);
[[nodiscard]] bool menuItem(handle::UiContext& ui, std::string_view label, std::string_view shortcut = {});
void               menuSeparator(handle::UiContext& ui);
void               endMenu(handle::UiContext& ui);

bool collapsingHeader(handle::UiContext& ui, std::string_view title, bool& open);
bool searchBox(handle::UiContext& ui, std::string_view id, std::string_view placeholder, std::string& text, size_t maxLength = 64u);

[[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text);
[[nodiscard]] ButtonResult button(handle::UiContext& ui, std::string_view text, const ButtonDesc& desc);
bool toggle(handle::UiContext& ui, std::string_view text, bool& value);
bool sliderFloat(handle::UiContext& ui, std::string_view text, float& value, float minVal, float maxVal);
bool sliderFloatRow(handle::UiContext& ui, std::string_view labelText, float& value, float minVal, float maxVal, std::string_view formattedValue);
bool splitter(handle::UiContext& ui, std::string_view id, LayoutDirection direction, float& ratio, float minRatio = 0.1f, float maxRatio = 0.9f);
bool tabBar(handle::UiContext& ui, std::string_view id, std::span<const std::string_view> labels, uint32_t& activeIndex);
bool segmentedControl(
    handle::UiContext&                ui,
    std::string_view                  id,
    std::span<const std::string_view> labels,
    uint32_t&                         activeIndex,
    std::span<const UiIconId>         icons = {}
);
bool dropdown(
    handle::UiContext&                ui,
    std::string_view                  id,
    std::span<const std::string_view> options,
    uint32_t&                         selectedIndex,
    SizeSpec                          width = SizeSpec::fill()
);

[[nodiscard]] ViewportSlotResult viewportSlot(
    handle::UiContext& ui,
    std::string_view   id,
    uint64_t           textureHandleId,
    SizeSpec           width  = SizeSpec::fill(),
    SizeSpec           height = SizeSpec::fill()
);

[[nodiscard]] PixelCanvasResult pixelCanvas(
    handle::UiContext& ui,
    std::string_view   id,
    uint64_t           textureHandleId,
    uint32_t           gridWidth,
    uint32_t           gridHeight,
    SizeSpec           width  = SizeSpec::fixed(160.0f),
    SizeSpec           height = SizeSpec::fixed(160.0f)
);

void beginGraphCanvas(handle::UiContext& ui, std::string_view id, const GraphCanvasDesc& desc = {});
[[nodiscard]] GraphNodeResult graphNode(
    handle::UiContext& ui,
    std::string_view   id,
    std::string_view   title,
    aru::math::Vec2&   position,
    aru::math::Vec2    size = {180.0f, 80.0f}
);
[[nodiscard]] GraphNodeResult graphNode(
    handle::UiContext&   ui,
    std::string_view     id,
    std::string_view     title,
    aru::math::Vec2&     position,
    aru::math::Vec2      size,
    const GraphNodeDesc& desc
);
void graphEdge(handle::UiContext& ui, aru::math::Vec2 fromPos, aru::math::Vec2 toPos);
void endGraphCanvas(handle::UiContext& ui);
```

### Perilaku Interaksi Utama

- **`beginPanel` / `endPanel`:** Membuka kontainer `LayoutTree` dengan `clipsChildren = true`, opsional menggambar background & border, serta mendorong/mengeluarkan `pushId`/`popId` untuk scoping ID anak.
- **`label` / `labelStyled` / `icon` / `tooltip` / `badge`:** `label` memakai `theme().fontUiBody`; `labelStyled` menerima `UiFontStyle` dan warna eksplisit; `icon` memancarkan `DrawPrimitiveKind::Icon` dengan ukuran default `14.0f`; `tooltip` mendaftarkan overlay teks berbayangan (`SoftShadow`) saat widget di-hover; `badge` merender lencana *pill* bertint warna dengan ikon `UiIconId` opsional.
- **`beginScrollRegion` / `endScrollRegion`:** Kontainer daftar vertikal dengan `scrollableY = true`, `contentMainSize`, *clip rect*, *mouse wheel scrolling*, dan `ScrollState` persisten di `UiContext` (termasuk dukungan drag thumb).
- **`beginOverlayPanel` / `endOverlayPanel` / `shouldCloseOverlay`:** Kontainer melayang berbasis `isFloating = true` dan `floatingRect` yang digambar di layer overlay akhir (dengan elevasi `SoftShadow`); `shouldCloseOverlay()` mengembalikan `true` saat klik di luar area overlay maupun `Escape`.
- **`separatorVertical` / `separatorHorizontal` / `spacer`:** Garis pemisah 1-px (`borderSubtle`, ketebalan `theme().strokeThin`) di dalam row/column toolbar serta pengisi ruang kosong fleksibel (`SizeSpec`).
- **`beginMenuBar` / `endMenuBar` / `beginMenu` / `menuItem` / `menuSeparator` / `endMenu`:** Menu bar horizontal setinggi `28px` dengan perpindahan hover antar-menu saat popup terbuka, popup mengambang berbayangan **`SoftShadow`** di layer `overlayDraws` (lebar minimal `220px`, otomatis menyesuaikan lebar label + teks `shortcut`), garis pemisah horizontal menu, penutupan via `closeMenuAtEndOfFrame` (anti *click-through*), klik di luar popup, atau tombol `Escape`.
- **`collapsingHeader`:** Baris header lipat berlatar pita **`bgPanelHeader`**, ikon **`UiIconId::ChevronRight` / `ChevronDown`**, dan judul **`UiFontStyle::Heading`**; mendukung klik mouse maupun `Enter`/`Space` saat fokus untuk membalik `open`.
- **`searchBox`:** Kolom pencarian teks 1 baris dengan ikon **`UiIconId::Search`** di sisi kiri dan `placeholder` (`textMuted`) saat kosong; saat fokus menerima karakter ASCII cetak `0x20..0x7E` dari `ui.textInputCodepoints()` hingga `maxLength`, mendukung `Backspace`, dan melepas fokus saat `Escape` atau klik di luar.
- **`button(ui, text)` / `button(ui, text, desc)`:** Overload `ButtonDesc` mengatur status `selected`, `tone` (`Default`, `Primary`, `Secondary` memakai `accentSecondary`, `Ghost` tanpa latar/border saat diam), lebar `SizeSpec`, perataan teks kiri (`alignLeft`), **`icon` (`UiIconId`)**, **`fontStyle` (`UiFontStyle`)**, **`iconOnly`**, dan **`tooltip`**. Fokus via `Tab` atau klik; klik terjadi saat mouse dilepas di atas tombol atau saat `Enter`/`Space` ditekan ketika fokus.
- **`toggle`:** Baris kotak centang + label yang menampilkan ikon SDF **`UiIconId::Check`** saat aktif; membalik `value` pada pelepasan klik di atas widget atau `Enter`/`Space` saat fokus, dan mengembalikan `true` bila berubah.
- **`sliderFloat` / `sliderFloatRow`:** `sliderFloat` menggeser `value` secara linier pada satu baris penuh; `sliderFloatRow` menampilkan tata letak 3 kolom (label | track *pill* dengan *thumb ring* kontras | kotak readout `formattedValue` memakai **`UiFontStyle::MonoSmall`**) dan meng-*clamp* `value` ke `[minVal, maxVal]`.
- **`splitter`:** Menyimpan *retained* `ratio` di `UiContext` (di-*clamp* ke `[minRatio, maxRatio]`); rasio dihitung relatif terhadap ukuran `parentRect` yang ter-cache (fallback `viewport`).
- **`tabBar`:** Menyimpan *retained* `activeIndex` di `UiContext`; setiap tab diberi ID `combineWidgetId(id, index + 1u)`, mendukung aktivasi mouse maupun `Enter`/`Space` saat fokus, memakai judul **`UiFontStyle::Heading`**, serta menggambar garis dasar `borderSubtle` dan **bottom accent bar `2px` (`theme().accentPrimary`)** pada tab aktif.
- **`segmentedControl`:** Grup tombol bersambung di atas track **`bgSegmented`** dengan highlight segmen aktif dan dukungan array `icons` (`std::span<const UiIconId>` opsional).
- **`dropdown`:** Pemilih nilai berbasis tombol dengan daftar opsi *overlay* berbayangan **`SoftShadow`** yang menutup otomatis saat memilih item, klik di luar area, atau `Escape`.
- **`viewportSlot`:** Mendaftarkan area `DrawPrimitiveKind::ViewportTexture` dengan `resourceHandleId = textureHandleId` serta mengembalikan `localMousePos` relatif terhadap sudut kiri-atas slot.
- **`pixelCanvas` *(Phase 7C)*:** Kanvas piksel **100% GPU-agnostic** untuk *micro-editor* berbasis grid (`gridWidth × gridHeight`). Menggambar latar `theme.bgCanvas`, memancarkan `DrawPrimitiveKind::ViewportTexture` (`p0 = {0, 0}`, `p1 = {1, 1}`, `resourceHandleId = textureHandleId`) bila `textureHandleId != 0u`, border fokus/hover, serta **border sel hover** (`theme.accentHover`, terklip ke `nodeIdx`) ketika `hovered && pixelValid`. Memetakan posisi mouse lokal ke koordinat integer `(pixelX, pixelY)` yang di-clamp aman (tahan NaN/Inf) dan mengembalikan flag siklus interaksi `pressed`/`held`/`released` agar pemanggil dapat menggabungkan satu sapuan drag menjadi satu transaksi Undo.
- **`beginGraphCanvas` / `graphNode` / `graphEdge` / `endGraphCanvas`:**
  - `beginGraphCanvas` memancarkan primitif latar **`DrawPrimitiveKind::DotGrid`** (`p0 = state.pan`, `p1 = {20.0f * state.zoom, 1.25f}`, `color = theme.borderSubtle`).
  - *Zoom* via scroll wheel di-*clamp* ke `[0.25f, 4.0f]`.
  - *Pan* dengan drag tombol mouse tengah/kanan, atau drag tombol kiri pada area kosong canvas (`nodeClaimedLeftPress == false`).
  - `graphNode` menggabungkan bayangan **`SoftShadow`**, header **`GradientRoundedRect`** (*top-rounded*, memakai `headerColor` / `headerColorBottom` atau default `theme.accentPrimary`), **`headerIcon` (`UiIconId`)**, judul **`UiFontStyle::Heading`**, teks sekunder opsional **`subtitle`** di bawah header (`theme.textSecondary`, dirender bila `screenRect.height > headerH + 8.0f`), serta titik port bundar input/output (`hasInputPort`, `hasOutputPort`). Node mengklaim klik kiri terlebih dahulu (mengembalikan **`clicked = true`** pada frame *mouse press* tersebut), menggeser `position` dalam koordinat dunia canvas (dibagi `safeZoom`), dan menghormati blokir area `openMenuRect` / overlay aktif.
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

Unit test [tests/ui_tests.cpp](../../tests/ui_tests.cpp) (`aru_ui_tests`) terverifikasi **24/24 PASS** (100% ***headless*** tanpa window maupun GPU):

1. `ui.WidgetId and TextMetrics`
2. `ui.TextMetrics proportional measurement`
3. `ui.LayoutTree 2-pass solver`
4. `ui.CommandHistory transactional Undo/Redo`
5. `ui.ThemeTokens skin swap`
6. `ui.Widgets headless interaction`
7. `ui.GraphCanvas pan, node drag, and bezier edge`
8. `ui.FrameRefreshHint policy`
9. `ui.MenuBar popup overlay, Z-order, click-through guard, and dismissal`
10. `ui.CollapsingHeader, SearchBox, SliderFloatRow, DotGrid, and colored GraphNode`
11. `ui.graphNode subtitle and clicked edge` *(Phase 7B)*
12. `ui.pixelCanvas coordinate mapping, drag, and hover border` *(Phase 7C)*
13. `ui.UiIconId, UiFontStyle, and ThemeTokens fontMetrics` *(UI Visual Polish Pass)*
14. `ui.polish primitives, segmentedControl, dropdown, scrollRegion, overlayPanel, tooltip, and badge` *(UI Visual Polish Pass)*
15. `ui.Animation easing curves and cubic bezier` *(UI-1)*
16. `ui.Animation damped spring stability and convergence` *(UI-1)*
17. `ui.Animation store auto-idle, reducedMotion, and GC` *(UI-1)*
18. `ui.ObsidianSlate theme layers and panelHeader` *(UI-2)*
19. `ui.Visual bug regressions: text align, tabBar sync, overlay clamp` *(Visual Bug Fixes)*
20. `ui.colorSwatch, accentBarLeft, muted button, and axis slider` *(UI-3)*
21. `ui.PhaseUI4 graphNode glow, colored graphEdge shadow, and pixelCanvas checkerboard` *(UI-4)*
22. `ui.PhaseUI5 animateAppear, shared element FLIP, and gliding indicators` *(UI-5)*
23. `ui.PhaseUI6 GraphitePro, LightStudio, and lerpThemeTokens` *(UI-6)*
24. `ui.UX direct port drag, right-click empty canvas, searchBox clear, wantsTextInput, right-click pixelCanvas` *(UX Simplification Pass)*

Seluruh tipe utama diverifikasi dengan `static_assert`: `PinnedDataClass<UiContext>` serta `!std::is_polymorphic_v<...>` pada `WidgetId`, `Color`, `UiDrawCommand`, `TextMetrics`, `ThemeTokens`, `SizeSpec`, `LayoutNodeDesc`, `LayoutNode`, `LayoutTree`, `CommandPayload`, `Command`, `CommandHandler`, `CommandHistory`, `UiContext`, dan `handle::UiContext`.

---

## 10. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, hybrid ownership, & aturan kerja
- [Blueprint Alur Aplikasi](../app-flow.md) — Integrasi `GraphNodeDesc::subtitle` & `GraphNodeResult::clicked` pada *Visual Behavior*
- [Arsitektur `aru.ui` & `aru.editor`](../ui-editor-architecture.md) — Blueprint Opsi A, wireframe 3 mode, & alur *Wireframe → Mockup → Implementasi*
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Referensi API Math](math.md) — Dokumentasi lengkap `aru.core:math.*`
- [Referensi API Windowing](windowing.md) — Dokumentasi lengkap `aru.core:windowing.*` (`Event` & `InputState`)
- [Panduan Build](../building.md) — Target `aru_ui`, preset CMake, & pengujian
- [Coding Style](../coding-style.md) — Konvensi penamaan, formatting, & anatomi `.cppm` / `.cpp`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
