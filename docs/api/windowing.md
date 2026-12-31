# Referensi API Windowing — `aru.core:windowing.*`

Dokumen ini adalah referensi API resmi untuk seluruh partisi Layer 2 (*Platform & Windowing*) pada primary module **`aru.core`** (partisi `:windowing.*`). Seluruh deklarasi, tipe, konstanta, enum, struct, dan signature di bawah mengacu langsung pada implementasi aktual Phase 2 beserta perluasan Phase 5C (`EventType::TextInput`, `infiniteWaitMs`, dan `handle::Context::waitEvents()`).

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:windowing.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::windowing`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `int32_t`, `int64_t`, `float`, `size_t`) tanpa alias pendek Rust-style.
> - **Zero Exceptions & Zero Virtualism:** Tidak ada `throw`/`try`/`catch`, `virtual`, vtable, RTTI (`dynamic_cast`), maupun `std::function`. Kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).
> - **Isolasi Backend Penuh:** Seluruh file `.cppm` bebas dari header, tipe, maupun penamaan simbol OS/backend (`HWND`, `HINSTANCE`, `HMODULE`, `DWORD`, `Vk*`, `vk*`). Handle native disimpan secara opaque sebagai `void*`.

---

## 1. Ringkasan Modul & Pemetaan File

### Partisi `aru.core:windowing.*`

Seluruh lima partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), yang pada gilirannya diekspor ulang oleh facade publik [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:windowing.Event` | `aru::windowing` | [event.cppm](../../engine/modules/core/windowing/event.cppm) | — (*interface-only*) | `KeyCode` (termasuk `Delete = 64`), `MouseButton`, `KeyModifier`, `KeyModifierFlagBits`, `EventType` (termasuk `TextInput`), `infiniteWaitMs`, `Event` |
| `aru.core:windowing.Input` | `aru::windowing` | [input.cppm](../../engine/modules/core/windowing/input.cppm) | [input.cpp](../../engine/sources/core/windowing/input.cpp) | `InputState` (*OS-agnostic*) |
| `aru.core:windowing.DynLib` | `aru::windowing` | [dynlib.cppm](../../engine/modules/core/windowing/dynlib.cppm) | [dynlib_win32.cpp](../../engine/sources/core/windowing/win32/dynlib_win32.cpp) | `DynLib`, `DynLibOwner`, `loadDynLib()`, `handle::DynLib` |
| `aru.core:windowing.Window` | `aru::windowing` | [window.cppm](../../engine/modules/core/windowing/window.cppm) | [window_win32.cpp](../../engine/sources/core/windowing/win32/window_win32.cpp) | `WindowExtent`, `WindowFlag`, `WindowFlagBits`, `WindowDesc`, `NativeSurfaceHandle`, `Window`, `WindowOwner`, `handle::Window` |
| `aru.core:windowing.Context` | `aru::windowing` | [context.cppm](../../engine/modules/core/windowing/context.cppm) | [context_win32.cpp](../../engine/sources/core/windowing/win32/context_win32.cpp) | `Context`, `ContextOwner`, `createContext()`, `handle::Context` |

Helper privat khusus backend Win32 (hanya di-`#include` pada Global Module Fragment di `win32/*.cpp`, **tidak** diekspor ke modul mana pun):
- [engine/headers/core/windowing/win32/win32_internal.hpp](../../engine/headers/core/windowing/win32/win32_internal.hpp) — mendefinisikan `UNICODE`, `_UNICODE`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX`, meng-include `<windows.h>`, menyediakan `aru::windowing::win32::utf8ToWide(std::string_view)`, serta mendeklarasikan prosedur jendela `extern "C" aruWin32WindowProc`.

Pada [engine/CMakeLists.txt](../../engine/CMakeLists.txt), seluruh `win32/*.cpp` dipilih secara *compile/link-time* di dalam blok `if(WIN32)` dan ditautkan ke pustaka sistem `PRIVATE user32`.

### Grafik Impor Internal

Seluruh grafik impor interface `.cppm` bersifat asiklik (DAG murni):

```mermaid
flowchart LR
    BaseTypes[":base.Types"]
    BaseOwner[":base.Owner"]
    BaseError[":base.Error"]
    BaseFlags[":base.Flags"]

    Event[":windowing.Event"]
    Input[":windowing.Input"]
    DynLib[":windowing.DynLib"]
    Window[":windowing.Window"]
    Context[":windowing.Context"]

    Input --> Event
    DynLib --> BaseOwner
    DynLib --> BaseError
    Window --> BaseTypes
    Window --> BaseOwner
    Window --> BaseError
    Window --> BaseFlags
    Window --> Event
    Window --> Input
    Context --> BaseOwner
    Context --> BaseError
    Context --> Event
    Context --> Window
```

Unit implementasi `.cpp` memakai `module aru.core;` dan meng-import partisi yang dibutuhkan:
- `input.cpp` → `:windowing.Event`, `:windowing.Input`
- `dynlib_win32.cpp` → `:base.Owner`, `:base.Error`, `:windowing.DynLib`
- `window_win32.cpp` → `:base.Types`, `:base.Error`, `:windowing.Event`, `:windowing.Input`, `:windowing.Window`
- `context_win32.cpp` → `:base.Owner`, `:base.Error`, `:windowing.Event`, `:windowing.Window`, `:windowing.Context`

### Cara Mengimpor

Aplikasi dan unit uji eksternal cukup menautkan target CMake `aru` dan mengimpor facade:

```cpp
import aru;
```

Konsumen internal yang hanya membutuhkan `aru.core` dapat menautkan `aru_core` dan memakai:

```cpp
import aru.core;
```

---

## 2. `aru.core:windowing.Event`

Sumber: [engine/modules/core/windowing/event.cppm](../../engine/modules/core/windowing/event.cppm) · Namespace: `aru::windowing` · Impor internal: *(hanya `<cstdint>`)*

### Enum `KeyCode`

```cpp
enum class KeyCode : uint32_t {
    Unknown      = 0,
    Escape       = 1,
    Enter        = 2,
    Space        = 3,
    Tab          = 4,
    Backspace    = 5,
    Left         = 6,
    Right        = 7,
    Up           = 8,
    Down         = 9,
    A            = 10,
    B            = 11,
    C            = 12,
    D            = 13,
    E            = 14,
    F            = 15,
    G            = 16,
    H            = 17,
    I            = 18,
    J            = 19,
    K            = 20,
    L            = 21,
    M            = 22,
    N            = 23,
    O            = 24,
    P            = 25,
    Q            = 26,
    R            = 27,
    S            = 28,
    T            = 29,
    U            = 30,
    V            = 31,
    W            = 32,
    X            = 33,
    Y            = 34,
    Z            = 35,
    Num0         = 36,
    Num1         = 37,
    Num2         = 38,
    Num3         = 39,
    Num4         = 40,
    Num5         = 41,
    Num6         = 42,
    Num7         = 43,
    Num8         = 44,
    Num9         = 45,
    F1           = 46,
    F2           = 47,
    F3           = 48,
    F4           = 49,
    F5           = 50,
    F6           = 51,
    F7           = 52,
    F8           = 53,
    F9           = 54,
    F10          = 55,
    F11          = 56,
    F12          = 57,
    LeftShift    = 58,
    RightShift   = 59,
    LeftControl  = 60,
    RightControl = 61,
    LeftAlt      = 62,
    RightAlt     = 63,
    Delete       = 64,
    Count        = 65
};
```

### Enum `MouseButton`

```cpp
enum class MouseButton : uint32_t {
    Left   = 0,
    Right  = 1,
    Middle = 2,
    Extra1 = 3,
    Extra2 = 4,
    Count  = 5
};
```

### Enum `KeyModifier` & Alias `KeyModifierFlagBits`

```cpp
enum class KeyModifier : uint32_t {
    None    = 0x00000000,
    Shift   = 0x00000001,
    Control = 0x00000002,
    Alt     = 0x00000004,
    Super   = 0x00000008,
    FlagMax = 0xFFFFFFFF
};

using KeyModifierFlagBits = uint32_t;
```

Gunakan helper pada `aru.core:base.Flags` (mis. `aru::base::hasFlag(event.modifiers, KeyModifier::Shift)`) untuk memeriksa kombinasi modifier pada `Event::modifiers`.

### Enum `EventType`

```cpp
enum class EventType : uint32_t {
    None                 = 0,
    WindowCloseRequested = 1,
    WindowResized        = 2,
    WindowMinimized      = 3,
    WindowRestored       = 4,
    WindowFocused        = 5,
    WindowUnfocused      = 6,
    KeyDown              = 7,
    KeyUp                = 8,
    MouseMoved           = 9,
    MouseButtonDown      = 10,
    MouseButtonUp        = 11,
    MouseScrolled        = 12,
    TextInput            = 13
};

inline constexpr uint32_t infiniteWaitMs = 0xFFFFFFFFu;
```

### Struct `Event`

```cpp
struct Event {
    EventType           type{EventType::None};
    uint32_t            windowId{0u};
    uint32_t            width{0u};
    uint32_t            height{0u};
    KeyCode             key{KeyCode::Unknown};
    KeyModifierFlagBits modifiers{0u};
    MouseButton         mouseButton{MouseButton::Left};
    int32_t             mouseX{0};
    int32_t             mouseY{0};
    float               scrollDeltaX{0.0f};
    float               scrollDeltaY{0.0f};
    uint32_t            codepoint{0u};
    bool                repeated{false};
};
```

`Event` adalah *trivially copyable value type* (diverifikasi dengan `static_assert(std::is_trivially_copyable_v<Event>)` di unit test). Field yang relevan per `EventType`:

| `EventType` | Field yang Diisi |
| :--- | :--- |
| `WindowCloseRequested`, `WindowFocused`, `WindowUnfocused` | `type`, `windowId` |
| `WindowResized`, `WindowMinimized`, `WindowRestored` | `type`, `windowId`, `width`, `height` |
| `KeyDown` | `type`, `windowId`, `key`, `modifiers`, `repeated` |
| `KeyUp` | `type`, `windowId`, `key`, `modifiers` |
| `MouseMoved` | `type`, `windowId`, `modifiers`, `mouseX`, `mouseY` |
| `MouseButtonDown`, `MouseButtonUp` | `type`, `windowId`, `modifiers`, `mouseButton`, `mouseX`, `mouseY` |
| `MouseScrolled` | `type`, `windowId`, `modifiers`, `mouseX`, `mouseY`, `scrollDeltaX`, `scrollDeltaY` |
| `TextInput` | `type`, `windowId`, `modifiers`, `codepoint` (scalar Unicode UTF-32) |

---

## 3. `aru.core:windowing.Input`

Sumber: [engine/modules/core/windowing/input.cppm](../../engine/modules/core/windowing/input.cppm) · Implementasi: [engine/sources/core/windowing/input.cpp](../../engine/sources/core/windowing/input.cpp) · Namespace: `aru::windowing` · Impor internal: `:windowing.Event`

### Class `InputState`

```cpp
class InputState {
    public:
    InputState() noexcept = default;

    void beginFrame() noexcept;
    void applyEvent(const Event& event) noexcept;
    void clearAll() noexcept;

    [[nodiscard]] bool isKeyDown(KeyCode key) const noexcept;
    [[nodiscard]] bool isKeyPressed(KeyCode key) const noexcept;
    [[nodiscard]] bool isKeyReleased(KeyCode key) const noexcept;

    [[nodiscard]] bool isMouseButtonDown(MouseButton button) const noexcept;
    [[nodiscard]] bool isMouseButtonPressed(MouseButton button) const noexcept;
    [[nodiscard]] bool isMouseButtonReleased(MouseButton button) const noexcept;

    [[nodiscard]] int32_t mouseX() const noexcept;
    [[nodiscard]] int32_t mouseY() const noexcept;
    [[nodiscard]] int32_t mouseDeltaX() const noexcept;
    [[nodiscard]] int32_t mouseDeltaY() const noexcept;

    [[nodiscard]] float scrollDeltaX() const noexcept;
    [[nodiscard]] float scrollDeltaY() const noexcept;
};
```

### Kontrak & Perilaku

- **State per frame (dikelola otomatis oleh `handle::Context::pollEvents()`):**
  - `beginFrame()` mereset *edge flags* (`keysPressed`, `keysReleased`, `mousePressed`, `mouseReleased`), `deltaX`/`deltaY`, dan `wheelX`/`wheelY`, namun mempertahankan status tombol yang sedang ditahan (`keysDown`, `mouseDown`) dan posisi kursor terakhir (`cursorX`, `cursorY`).
  - `applyEvent(event)` memperbarui state tombol/kursor/scroll berdasarkan `EventType` dan menjaga batas indeks (`< KeyCode::Count` / `< MouseButton::Count`).
- **Penyaringan auto-repeat tombol:** Pada `EventType::KeyDown`, `keysPressed` hanya di-set `true` bila `!event.repeated && !keysDown[idx]`. Event *key repeat* saat tombol ditahan tidak memicu `isKeyPressed()` ulang.
- **Pencegahan lonjakan delta kursor (*delta spike*):**
  - Event `MouseMoved` pertama hanya menginisialisasi `cursorX`/`cursorY` dan menandai `hasCursorPosition = true` tanpa menambah delta.
  - Event `MouseMoved` berikutnya mengakumulasi `(event.mouseX - cursorX)` dan `(event.mouseY - cursorY)` ke `deltaX`/`deltaY`.
- **Kehilangan fokus (`EventType::WindowUnfocused`):** Otomatis memanggil `clearAll()`, menghapus seluruh state tombol/mouse/delta/scroll dan mereset `hasCursorPosition = false` sehingga tidak terjadi tombol "nyangkut" maupun lonjakan delta kursor saat window kembali fokus.
- **Akses dari aplikasi:** Setiap `Window` memiliki instance `InputState` sendiri yang dapat dibaca via `handle::Window::input()`.

---

## 4. `aru.core:windowing.DynLib`

Sumber: [engine/modules/core/windowing/dynlib.cppm](../../engine/modules/core/windowing/dynlib.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/dynlib_win32.cpp](../../engine/sources/core/windowing/win32/dynlib_win32.cpp) · Namespace: `aru::windowing` · Impor internal: `:base.Owner`, `:base.Error`

### Deklarasi Publik

```cpp
namespace handle {
    class DynLib;
}

class DynLib;
using DynLibOwner = aru::base::Owner<DynLib>;

[[nodiscard]] aru::base::Result<DynLibOwner> loadDynLib(std::string_view libraryName);

class DynLib {
    void*       nativeHandle{};
    std::string libraryPath{};

    DynLib(void* rawHandle, std::string path) noexcept;

    friend class handle::DynLib;
    friend aru::base::Result<DynLibOwner> loadDynLib(std::string_view libraryName);

    public:
    ~DynLib() noexcept;

    DynLib(const DynLib&)            = delete;
    DynLib& operator=(const DynLib&) = delete;

    DynLib(DynLib&&) noexcept            = delete;
    DynLib& operator=(DynLib&&) noexcept = delete;
};

namespace handle {
    class DynLib {
        aru::windowing::DynLib& baseDynLib;

        public:
        explicit DynLib(aru::windowing::DynLib& target) noexcept;

        DynLib(const DynLib&) noexcept = default;
        DynLib(DynLib&&) noexcept      = default;

        [[nodiscard]] bool                     isLoaded() const noexcept;
        [[nodiscard]] std::string_view         path() const noexcept;
        [[nodiscard]] aru::base::Result<void*> symbolRaw(std::string_view symbolName) const;

        template <typename FnPtr>
        [[nodiscard]] aru::base::Result<FnPtr> symbol(std::string_view symbolName) const {
            static_assert(std::is_pointer_v<FnPtr>, "handle::DynLib::symbol requires a pointer type");
            const aru::base::Result<void*> rawResult = symbolRaw(symbolName);
            if (!rawResult.has_value()) {
                return std::unexpected(rawResult.error());
            }
            return reinterpret_cast<FnPtr>(rawResult.value());
        }
    };
}
```

### Kontrak & Error Code

| Operasi | Kode Error (`aru::base::ErrorCode`) | Penyebab |
| :--- | :--- | :--- |
| `loadDynLib(libraryName)` | `InvalidArgument` | `libraryName` kosong, mengandung `'\0'`, atau bukan UTF-8 valid |
| `loadDynLib(libraryName)` | `LibraryLoadFailed` | Pemanggilan loader OS gagal (menyertakan `nativeCode` dari kode error OS) |
| `handle::DynLib::symbolRaw(symbolName)` | `InvalidState` | Handle native pustaka belum termuat (`nativeHandle == nullptr`) |
| `handle::DynLib::symbolRaw(symbolName)` | `InvalidArgument` | `symbolName` kosong atau mengandung null byte (`'\0'`) |
| `handle::DynLib::symbolRaw(symbolName)` | `NotFound` | Simbol tidak ditemukan di pustaka (menyertakan `nativeCode` dari kode error OS) |

- **Kepemilikan & Lifetime:** `DynLib` memenuhi `aru::base::PinnedDataClass<DynLib>`. Saat `DynLibOwner` keluar dari cakupan, `~DynLib()` melepaskan handle pustaka secara deterministik (`FreeLibrary` pada Win32).
- **Perilaku Backend Win32:** `loadDynLib()` mengonversi `libraryName` ke UTF-16 via `win32::utf8ToWide()` lalu memanggil `LoadLibraryW()`. `symbolRaw()` menggunakan `GetProcAddress()` dan `std::bit_cast<void*>`.
- **Perilaku `handle::DynLib`:** Copy/move constructor aktif (`= default`), sedangkan copy/move assignment ter-delete secara implisit karena member referensi `baseDynLib`.
- **Peran di Phase 3+:** Dipakai oleh loader Vulkan dinamis untuk memuat `vulkan-1.dll` tanpa menautkan `vulkan-1.lib`.

---

## 5. `aru.core:windowing.Window`

Sumber: [engine/modules/core/windowing/window.cppm](../../engine/modules/core/windowing/window.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/window_win32.cpp](../../engine/sources/core/windowing/win32/window_win32.cpp) · Namespace: `aru::windowing` · Impor internal: `:base.Types`, `:base.Owner`, `:base.Error`, `:base.Flags`, `:windowing.Event`, `:windowing.Input`

### Tipe Nilai, Flags & Deskriptor

```cpp
struct WindowExtent {
    uint32_t width{0u};
    uint32_t height{0u};

    [[nodiscard]] constexpr bool operator==(const WindowExtent&) const noexcept = default;
};

enum class WindowFlag : uint32_t {
    None      = 0x00000000,
    Resizable = 0x00000001,
    Visible   = 0x00000002,
    Centered  = 0x00000004,
    HighDpi   = 0x00000008,
    FlagMax   = 0xFFFFFFFF
};

using WindowFlagBits = uint32_t;

struct WindowDesc {
    std::string                  title{"Arunimesta"};
    WindowExtent                 extent{1280u, 720u};
    aru::base::Flags<WindowFlag> flags{WindowFlag::Resizable | aru::base::Flags<WindowFlag>{WindowFlag::Visible}};
};

struct NativeSurfaceHandle {
    aru::base::Platform platform{aru::base::currentPlatform()};
    void*               displayOrInstance{};
    void*               windowOrSurface{};

    [[nodiscard]] constexpr bool isValid() const noexcept {
        return displayOrInstance != nullptr && windowOrSurface != nullptr;
    }
};
```

Makna setiap `WindowFlag`:
- `Resizable`: window memiliki border resize dan tombol maximize (`WS_THICKFRAME | WS_MAXIMIZEBOX` pada Win32).
- `Visible`: window langsung ditampilkan dan diperbarui setelah dibuat. Tanpa flag ini, window dibuat dalam kondisi tersembunyi (dipakai oleh smoke test dan unit test).
- `Centered`: posisi awal dipusatkan pada layar utama berdasarkan ukuran luar window (*outer rect*) hasil penyesuaian frame OS.
- `HighDpi`: memicu upaya aktivasi *Per-Monitor DPI Awareness v2* sekali seumur proses pada Win32.

### Data Class `Window` & Behavioral Handle `handle::Window`

```cpp
namespace handle {
    class Window;
    class Context;
}

class Context;

class Window {
    uint32_t            id{0u};
    void*               nativeHandle{};
    void*               nativeInstance{};
    void*               nativeIcon{};
    std::string         title{};
    WindowExtent        clientExtent{};
    bool                closeRequested{false};
    bool                minimized{false};
    bool                focused{false};
    bool                visible{false};
    uint16_t            pendingHighSurrogate{0u};
    InputState          input{};
    std::vector<Event>* eventSink{};

    Window(uint32_t windowId, void* instanceHandle, std::string windowTitle, WindowExtent extent, bool isVisible, std::vector<Event>* sink) noexcept;

    friend struct WindowInternal;
    friend class handle::Window;
    friend class Context;
    friend class handle::Context;

    public:
    ~Window() noexcept;

    Window(const Window&)            = delete;
    Window& operator=(const Window&) = delete;

    Window(Window&&) noexcept            = delete;
    Window& operator=(Window&&) noexcept = delete;
};

using WindowOwner = aru::base::Owner<Window>;

namespace handle {
    class Window {
        aru::windowing::Window& baseWindow;

        public:
        explicit Window(aru::windowing::Window& target) noexcept;

        Window(const Window&) noexcept = default;
        Window(Window&&) noexcept      = default;

        [[nodiscard]] uint32_t                id() const noexcept;
        [[nodiscard]] std::string_view        title() const noexcept;
        [[nodiscard]] aru::base::Result<void> setTitle(std::string_view newTitle);
        [[nodiscard]] aru::base::Result<void> setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8Pixels);
        [[nodiscard]] WindowExtent            extent() const noexcept;
        [[nodiscard]] bool                    shouldClose() const noexcept;
        void                                  requestClose() noexcept;
        [[nodiscard]] bool                    isMinimized() const noexcept;
        [[nodiscard]] bool                    isFocused() const noexcept;
        [[nodiscard]] bool                    isVisible() const noexcept;
        void                                  show() noexcept;
        void                                  hide() noexcept;
        [[nodiscard]] const InputState&       input() const noexcept;
        [[nodiscard]] NativeSurfaceHandle     nativeSurfaceHandle() const noexcept;
    };
}
```

### Kontrak Penting & Catatan Perilaku `handle::Window`

- **Pinned Data Class:** `Window` memenuhi `aru::base::PinnedDataClass<Window>` dan seluruh kepemilikannya (`WindowOwner`) dipegang oleh `Context`.
- **Copy/Move vs Assignment pada `handle::Window`:**
  - **Copy constructor dan move constructor aktif** (`= default`), sehingga `handle::Window window = windowResult.value();` sah dan berbiaya satu referensi.
  - **Copy assignment dan move assignment ter-delete secara implisit** karena member referensi non-owning `aru::windowing::Window& baseWindow;`. Karena itu, jangan mencoba melakukan re-assignment (`win = otherWin;`) atau menaruh `handle::Window` di dalam operasi kontainer yang menuntut *copy/move-assignable*; simpan `uint32_t windowId` bila perlu identitas persisten atau bentuk objek `handle::Window` baru saat diperlukan.
- **Validitas Handle:** `handle::Window` hanya valid selama window tersebut masih dimiliki oleh `Context`. Setelah `handle::Context::destroyWindow(id)` atau `~Context()`, handle lama menjadi *dangling* dan tidak boleh digunakan lagi.
- **`setTitle(newTitle)`:**
  - `InvalidState` jika `nativeHandle == nullptr`.
  - `InvalidArgument` jika `newTitle` bukan UTF-8 valid atau mengandung `'\0'` tersemat.
  - `PlatformFailure` (dengan `nativeCode` error OS) jika `SetWindowTextW` gagal.
  - String `title()` hanya diperbarui jika panggilan OS berhasil.
- **`setIconRgba8(width, height, rgba8Pixels)`:**
  - Validasi *overflow-safe*: mengembalikan `InvalidState` bila `nativeHandle == nullptr`, `InvalidArgument` bila `width == 0` / `height == 0` atau `(rgba8Pixels.size() % 4 != 0)` / `(uint64_t(width) * uint64_t(height) != rgba8Pixels.size() / 4)`.
  - Bila dimensi melebihi `64×64`, melakukan *box-downsample* proporsional dengan bobot alpha (*alpha-premultiplied averaging*, dimensi terjaga di rentang `[1, 64]`).
  - Pada backend Win32: membuat DIB section BGRA 32-bit dan mask bitmap 1-bit, membentuk ikon via `CreateIconIndirect`, selalu melakukan cleanup objek GDI (`ReleaseDC`, `DeleteObject(hMask)`, `DeleteObject(hColor)`) di seluruh jalur, memasang `ICON_SMALL` & `ICON_BIG` lewat `WM_SETICON`, serta membebaskan ikon lama/terakhir dengan `DestroyIcon` (baik saat penggantian maupun di `Window::~Window()`). Kegagalan GDI/`CreateIconIndirect` mengembalikan `PlatformFailure`.
- **`show()` / `hide()`:** Memanggil `ShowWindow(..., SW_SHOW / SW_HIDE)` dan memperbarui flag `visible` secara langsung.
- **`requestClose()`:** Menyetel `closeRequested = true` tanpa menghancurkan window secara langsung; aplikasi memeriksa `shouldClose()` di akhir/awal loop frame.
- **`nativeSurfaceHandle()`:** Mengembalikan pasangan opaque `{ platform, displayOrInstance, windowOrSurface }` untuk dikonsumsi oleh `aru.core:graphics.Surface` di unit implementasi `.cpp` (Phase 3+).
- **`WindowInternal` (*private module linkage*):** Di dalam `window.cppm`, `struct WindowInternal;` hanya di-*forward-declare* di namespace non-exported `aru::windowing` dan didefinisikan di `window_win32.cpp`. Dengan demikian, prosedur event Win32 (`aruWin32WindowProc`) dapat memperbarui state internal `Window` (`nativeHandle`, `clientExtent`, `minimized`, `focused`, `closeRequested`, dan mendorong event ke `eventSink`) tanpa mengekspos setter publik apa pun.

---

## 6. `aru.core:windowing.Context`

Sumber: [engine/modules/core/windowing/context.cppm](../../engine/modules/core/windowing/context.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/context_win32.cpp](../../engine/sources/core/windowing/win32/context_win32.cpp) · Namespace: `aru::windowing` · Impor internal: `:base.Owner`, `:base.Error`, `:windowing.Event`, `:windowing.Window`

### Deklarasi Publik

```cpp
namespace handle {
    class Context;
}

class Context;
using ContextOwner = aru::base::Owner<Context>;

[[nodiscard]] aru::base::Result<ContextOwner> createContext();

class Context {
    void*                    nativeInstance{};
    std::string              windowClassName{};
    uint32_t                 nextWindowId{1u};
    std::vector<WindowOwner> windows{};
    std::vector<Event>       frameEvents{};

    Context(void* instanceHandle, std::string className) noexcept;

    friend class handle::Context;
    friend aru::base::Result<ContextOwner> createContext();

    public:
    ~Context() noexcept;

    Context(const Context&)            = delete;
    Context& operator=(const Context&) = delete;

    Context(Context&&) noexcept            = delete;
    Context& operator=(Context&&) noexcept = delete;
};

namespace handle {
    class Context {
        aru::windowing::Context& baseContext;

        public:
        explicit Context(aru::windowing::Context& target) noexcept;

        Context(const Context&) noexcept = default;
        Context(Context&&) noexcept      = default;

        [[nodiscard]] aru::base::Result<Window> createWindow(const WindowDesc& desc);
        [[nodiscard]] bool                      destroyWindow(uint32_t windowId) noexcept;
        void                                    pollEvents() noexcept;
        void                                    waitEvents(uint32_t timeoutMs = infiniteWaitMs) noexcept;
        [[nodiscard]] std::span<const Event>    events() const noexcept;
        [[nodiscard]] size_t                    windowCount() const noexcept;
    };
}
```

### Kontrak & Error Code

| Operasi | Kode Error (`aru::base::ErrorCode`) | Penyebab |
| :--- | :--- | :--- |
| `createContext()` | `PlatformFailure` | Gagal memperoleh instance modul OS (`GetModuleHandleW`), gagal meng-encode nama kelas window, atau `RegisterClassExW` gagal (menyertakan `nativeCode` bila tersedia) |
| `handle::Context::createWindow(desc)` | `InvalidArgument` | `extent.width == 0`, `extent.height == 0`, dimensi melebihi `std::numeric_limits<int>::max()`, atau `desc.title` bukan UTF-8 valid / mengandung `'\0'` |
| `handle::Context::createWindow(desc)` | `InvalidState` | `windowClassName` tidak valid atau `nativeInstance == nullptr` |
| `handle::Context::createWindow(desc)` | `PlatformFailure` | `AdjustWindowRectEx` atau `CreateWindowExW` gagal (menyertakan `nativeCode`) |

### Perilaku Event Queue Polling & `events()`

1. `pollEvents()` memanggil `beginFrame()` pada `InputState` milik setiap window yang aktif.
2. Buffer `frameEvents` dikosongkan (`clear()`).
3. Antrean pesan OS dikuras secara non-blocking (`PeekMessageW(..., PM_REMOVE)` → `TranslateMessage` → `DispatchMessageW`). Event yang dihasilkan `aruWin32WindowProc` ditambahkan ke `frameEvents` melalui `WindowInternal::pushEvent()`.
4. Seluruh event di `frameEvents` diteruskan ke `InputState::applyEvent(event)` milik window dengan `event.windowId` yang cocok.
5. `events()` mengembalikan `std::span<const Event>` read-only yang menunjuk ke `frameEvents`. **Masa berlaku span:** valid hingga pemanggilan `pollEvents()`/`waitEvents()` berikutnya atau penghancuran `Context`.
6. **`waitEvents(uint32_t timeoutMs = infiniteWaitMs) noexcept`:** Pada backend Win32, memeriksa dulu keberadaan pesan dengan `PeekMessageW(..., PM_NOREMOVE)`. Bila antrean kosong, thread tidur menggunakan `MsgWaitForMultipleObjects(0u, nullptr, FALSE, timeoutMs, QS_ALLINPUT)` (dengan `infiniteWaitMs = 0xFFFFFFFFu` terverifikasi `static_assert` sama dengan `INFINITE`), lalu selalu memanggil `pollEvents()` untuk menguras event dan memperbarui `InputState`. Dipakai oleh editor saat idle (`UiRefreshMode::Auto`, mis. `context.waitEvents(250u)`) agar konsumsi CPU turun drastis.

---

## 7. Kontrak Arsitektural & Detail Backend Win32

### 7.1 Zero Exceptions, Zero Virtualism & Compile/Link-Time Polymorphism
- Seluruh unit dikompilasi dengan `-fno-exceptions -fno-rtti` (GCC/Clang) atau `/EHs-c- /GR-` + `_HAS_EXCEPTIONS=0` (MSVC).
- Tidak ada class di `:windowing.*` yang memiliki `virtual` method, base class polimorfik, maupun member `std::function` (diverifikasi dengan `static_assert(!std::is_polymorphic_v<...>)` di [tests/core_windowing_tests.cpp](../../tests/core_windowing_tests.cpp)).
- Pergantian platform dilakukan melalui **compile/link-time polymorphism**: satu set file `.cppm` konkret untuk seluruh OS, sedangkan file `.cpp` backend (`engine/sources/core/windowing/win32/*.cpp` saat ini, siap diperluas ke `linux/*.cpp` pada Phase 7) dipilih langsung oleh CMake.

### 7.2 Lifetime `Window` & `Context`, `GWLP_USERDATA`, dan `WM_CLOSE`
- **Registrasi kelas window unik:** Setiap `createContext()` menaikkan `std::atomic<uint64_t>` counter untuk menghasilkan nama kelas `ArunimestaWindowClass_<id>`, sehingga beberapa siklus buat/hancur `Context` dapat berjalan aman tanpa bentrok nama kelas.
- **Penautan `Window*` via `GWLP_USERDATA`:**
  - `createWindow()` meneruskan `windowOwner.get()` sebagai parameter penciptaan `CreateWindowExW`.
  - Saat `WM_NCCREATE`, `aruWin32WindowProc` menyimpan pointer `Window*` ke `GWLP_USERDATA` dan menyetel `Window::nativeHandle` melalui `WindowInternal::setNativeHandle()`.
  - Saat `WM_NCDESTROY`, `GWLP_USERDATA` dikosongkan ke `0` dan `nativeHandle` disetel ke `nullptr`.
  - `Window::~Window()` juga mengosongkan `GWLP_USERDATA` ke `0` sebelum memanggil `DestroyWindow(hwnd)` untuk mencegah callback menyentuh objek yang sedang dihancurkan.
- **`WM_CLOSE` tidak memanggil `DestroyWindow`:**
  - Ketika pengguna menekan tombol close, `aruWin32WindowProc` hanya memanggil `WindowInternal::handleClose(*window)` (yang menyetel `closeRequested = true` dan mendorong `EventType::WindowCloseRequested`) lalu mengembalikan `0`.
  - Penghancuran window sesungguhnya hanya terjadi secara eksplisit & deterministik lewat `handle::Context::destroyWindow(windowId)` atau `~Context()` (setelah loop utama dan resource GPU/surface selesai dihancurkan pada Phase 3+). Desain ini mencegah re-entrancy dan *use-after-free* di tengah `DispatchMessageW`.
- **Aktivasi `eventSink` setelah inisialisasi:** Selama `CreateWindowExW`, `GetClientRect`, dan opsional `ShowWindow`/`UpdateWindow`, `windowOwner->eventSink` masih `nullptr` sehingga pesan awal pembentukan window tidak mencemari antrean `frameEvents`. `eventSink` dihubungkan ke `&baseContext.frameEvents` tepat sebelum window dimasukkan ke `baseContext.windows`.
- **Urutan destruksi `Context`:** `~Context()` menghapus seluruh `WindowOwner` satu per satu (`while (!windows.empty()) { windows.pop_back(); }`) terlebih dahulu, baru memanggil `UnregisterClassW`.
- **Catatan batas alokasi:** Karena `pushEvent()` bertanda `noexcept` di atas konfigurasi tanpa exception, kegagalan alokasi internal `std::vector::push_back` (kondisi *out-of-memory* ekstrem) akan mengakhiri proses secara langsung sesuai semantik `noexcept` C++.

### 7.3 Penanganan UTF-8, DPI, Resize/Minimize & Scroll
- **Konversi UTF-8 (`win32::utf8ToWide`):** Menggunakan `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ...)`. String kosong menghasilkan `std::wstring{}`; string yang mengandung `'\0'`, melebihi `INT_MAX`, atau memiliki urutan UTF-8 tidak valid ditolak (`std::nullopt` → `ErrorCode::InvalidArgument`).
- **DPI Awareness:** Ketika `WindowFlag::HighDpi` aktif, `enablePerMonitorDpiAwarenessOnce()` berjalan maksimal satu kali per proses (`std::atomic<bool>`), mengambil `SetProcessDpiAwarenessContext` secara dinamis dari `user32.dll`, dan meminta mode *Per-Monitor Aware v2* (`-4`). Bila API tidak tersedia, panggilan diabaikan tanpa error fatal.
- **Ukuran Client & Minimize:** `WM_SIZE` menganggap window minimized bila `wParam == SIZE_MINIMIZED || width == 0u || height == 0u`. Transisi masuk minimize hanya memancarkan satu `WindowMinimized`; transisi keluar minimize memancarkan `WindowRestored` diikuti `WindowResized` dengan dimensi client terbaru.
- **Scroll Wheel:** `WM_MOUSEWHEEL` dan `WM_MOUSEHWHEEL` mengonversi koordinat layar menjadi koordinat client (`ScreenToClient`) serta menormalkan delta dengan membagi `120.0f`.
- **Tombol Keyboard & Modifier:** `mapVirtualKey` memetakan huruf `A–Z`, angka `0–9`, `F1–F12`, navigasi/kontrol utama (termasuk `VK_DELETE` → `KeyCode::Delete = 64`), serta membedakan `Left`/`Right` untuk `Shift` (melalui `MapVirtualKeyW`), `Control`, dan `Alt` (melalui flag extended key).
- **Input Teks Unicode (`WM_CHAR` → `EventType::TextInput`):** `WindowInternal::handleChar()` menyaring karakter kontrol (`unit < 0x20u` atau `unit == 0x7Fu`, sembari mereset `pendingHighSurrogate`), menyimpan *high surrogate* UTF-16 (`0xD800u..0xDBFFu`) pada `Window::pendingHighSurrogate`, lalu menggabungkannya dengan *low surrogate* (`0xDC00u..0xDFFFu`) menjadi scalar Unicode 21-bit (`0x10000u + (((high - 0xD800u) << 10u) | (low - 0xDC00u))`) di field `Event::codepoint`. Pasangan *low surrogate* yatim tanpa *high surrogate* diabaikan secara aman.

### 7.4 Status Verifikasi

Unit test [tests/core_windowing_tests.cpp](../../tests/core_windowing_tests.cpp) (`aru_core_windowing_tests`) terverifikasi **10/10 PASS** (termasuk `windowing.waitEvents and TextInput event`, `windowing.KeyCode Delete enum value and InputState round-trip`, dan `windowing.Window setIconRgba8 validation and downsampling`).

---

## 8. Contoh Penggunaan C++23

Contoh ringkas berikut mengikuti [docs/coding-style.md](../coding-style.md):

```cpp
#include <cstdint>
#include <string_view>

import aru;

namespace {
    using ProcessIdFn = uint32_t (*)();
}

int main() {
    using namespace aru::base;
    using namespace aru::windowing;

    auto contextResult = createContext();
    if (!contextResult.has_value()) {
        logError("App", "Failed to create context: {}", contextResult.error().format());
        return 1;
    }

    handle::Context context{*contextResult.value()};

    const Flags<WindowFlag> flags = WindowFlag::Resizable | (WindowFlag::Visible | (WindowFlag::Centered | Flags<WindowFlag>{WindowFlag::HighDpi}));
    const WindowDesc        desc{
        .title  = "Arunimesta — Demo Windowing",
        .extent = WindowExtent{.width = 1280u, .height = 720u},
        .flags  = flags
    };

    auto windowResult = context.createWindow(desc);
    if (!windowResult.has_value()) {
        logError("App", "Failed to create window: {}", windowResult.error().format());
        return 1;
    }

    // Copy-construct diperbolehkan; copy/move assignment ter-delete karena member referensi.
    handle::Window window = windowResult.value();

    while (!window.shouldClose()) {
        context.pollEvents();

        for (const Event& event : context.events()) {
            if (event.type == EventType::WindowResized) {
                logInfo("App", "Resized to {}x{}", event.width, event.height);
            }
            else if (event.type == EventType::KeyDown && !event.repeated) {
                const bool hasCtrl = hasFlag(event.modifiers, KeyModifier::Control);
                logDebug("App", "KeyDown id={}, ctrl={}", static_cast<uint32_t>(event.key), hasCtrl);
            }
        }

        if (window.input().isKeyPressed(KeyCode::Escape)) {
            window.requestClose();
        }
    }

    if (auto libResult = loadDynLib("kernel32.dll"); libResult.has_value()) {
        handle::DynLib lib{*libResult.value()};
        if (const auto fnResult = lib.symbol<ProcessIdFn>("GetCurrentProcessId"); fnResult.has_value()) {
            logInfo("App", "PID={}", fnResult.value()());
        }
    }

    const bool destroyed = context.destroyWindow(window.id());
    logInfo("App", "Exit clean (destroyed={}, remaining={})", destroyed, context.windowCount());
    return 0;
}
```

Contoh lengkap yang dikompilasi dan diuji pada repositori tersedia di [apps/sandbox/sources/main.cpp](../../apps/sandbox/sources/main.cpp) dan [tests/core_windowing_tests.cpp](../../tests/core_windowing_tests.cpp).

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul, *hybrid ownership*, Zero Exceptions / Zero Virtualism, & aturan kerja
- [Referensi API Base](base.md) — Dokumentasi lengkap `aru.core:base.*` & facade `aru`
- [Panduan Build](../building.md) — Flag compiler, target `user32`, `aru_core_windowing_tests`, & mode `aru_sandbox.exe --smoke`
- [Arsitektur Besar](../architecture.md) — Desain 5-layer & model *compile/link-time polymorphism*
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, isolasi `.cppm`, & anatomi file
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
