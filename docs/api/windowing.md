# Referensi API Windowing — `aru.core:windowing.*`

Dokumen ini adalah referensi API resmi untuk seluruh partisi Layer 2 (*Platform & Windowing*) pada primary module **`aru.core`** (partisi `:windowing.*`). Seluruh deklarasi, tipe, konstanta, enum, struct, dan signature di bawah mengacu langsung pada implementasi aktual **C++26 GCC** pasca-refaktor *single pinned `class T` + caller-owned RAII `Handle<T>`*.

> **Konvensi Utama:**
> - Primary module inti adalah **`aru.core`**, dengan partisi `aru.core:windowing.<Name>`.
> - Namespace C++ yang diekspor adalah **`aru::windowing`** (**tanpa** prefiks `core::`).
> - Seluruh tipe numerik dasar memakai standar C++ (`<cstdint>` / `<cstddef>`: `uint32_t`, `int32_t`, `int64_t`, `float`, `size_t`) tanpa alias pendek Rust-style.
> - Penamaan: `PascalCase` (tipe/alias/partisi), `camelCase` (fungsi/method), `snake_case` (seluruh variabel, konstanta, parameter, member privat, & field struct publik seperti `Event::window_id` dan `NativeSurfaceHandle::display_or_instance`).
> - **Zero Exceptions & Zero Virtualism:** Tidak ada `throw`/`try`/`catch`, `virtual`, vtable, RTTI (`dynamic_cast`), maupun `std::function`. Kegagalan yang dapat dipulihkan dikembalikan lewat `aru::base::Result<T>` (`std::expected<T, Error>`).
> - **Isolasi Backend Penuh:** Seluruh file `.cppm` bebas dari header, tipe, maupun simbol OS/backend (`HWND`, `HINSTANCE`, `HMODULE`, `DWORD`, `Vk*`, `vk*`). Handle native disimpan secara opaque sebagai `void*`.

---

## 1. Ringkasan Modul & Pemetaan File

### Partisi `aru.core:windowing.*`

Seluruh lima partisi di bawah diekspor ulang oleh [engine/modules/core/lib.cppm](../../engine/modules/core/lib.cppm) (`export module aru.core;`), yang pada gilirannya diekspor ulang oleh facade publik [engine/modules/aru.cppm](../../engine/modules/aru.cppm) (`export module aru;`).

| Partisi | Namespace | File Interface (`.cppm`) | File Implementasi (`.cpp`) | Isi Utama |
| :--- | :--- | :--- | :--- | :--- |
| `aru.core:windowing.Event` | `aru::windowing` | [event.cppm](../../engine/modules/core/windowing/event.cppm) | — (*interface-only*) | `KeyCode` (termasuk `Delete = 64`), `MouseButton`, `KeyModifier`, `KeyModifierFlagBits`, `EventType` (termasuk `TextInput`), `infinite_wait_ms`, `Event` |
| `aru.core:windowing.Input` | `aru::windowing` | [input.cppm](../../engine/modules/core/windowing/input.cppm) | [input.cpp](../../engine/sources/core/windowing/input.cpp) | `InputState` (*OS-agnostic*) |
| `aru.core:windowing.DynLib` | `aru::windowing` | [dynlib.cppm](../../engine/modules/core/windowing/dynlib.cppm) | [dynlib_win32.cpp](../../engine/sources/core/windowing/win32/dynlib_win32.cpp) | `DynLib`, `DynLibHandle`, `loadDynLib()` |
| `aru.core:windowing.Window` | `aru::windowing` | [window.cppm](../../engine/modules/core/windowing/window.cppm) | [window_win32.cpp](../../engine/sources/core/windowing/win32/window_win32.cpp) | `WindowExtent`, `WindowFlag`, `WindowFlagBits`, `WindowDesc`, `NativeSurfaceHandle`, `Window`, `WindowHandle` |
| `aru.core:windowing.Context` | `aru::windowing` | [context.cppm](../../engine/modules/core/windowing/context.cppm) | [context_win32.cpp](../../engine/sources/core/windowing/win32/context_win32.cpp) | `Context`, `ContextHandle`, `createContext()` |

Helper privat khusus backend Win32 (hanya di-`#include` pada Global Module Fragment di `win32/*.cpp`):
- [engine/headers/core/windowing/win32/win32_internal.hpp](../../engine/headers/core/windowing/win32/win32_internal.hpp) — mendefinisikan `UNICODE`, `_UNICODE`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX`, meng-include `<windows.h>`, menyediakan `aru::windowing::win32::utf8ToWide(std::string_view)`, serta mendeklarasikan prosedur jendela `extern "C" aruWin32WindowProc`.

Pada [engine/CMakeLists.txt](../../engine/CMakeLists.txt), seluruh `win32/*.cpp` dipilih secara *compile/link-time* di dalam blok `if(WIN32)` dan ditautkan ke pustaka sistem `PRIVATE user32 gdi32`.

### Grafik Impor Internal

```mermaid
flowchart LR
    BaseTypes[":base.Types"]
    BaseHandle[":base.Handle"]
    BaseError[":base.Error"]
    BaseFlags[":base.Flags"]

    Event[":windowing.Event"]
    Input[":windowing.Input"]
    DynLib[":windowing.DynLib"]
    Window[":windowing.Window"]
    Context[":windowing.Context"]

    Input --> Event
    DynLib --> BaseHandle
    DynLib --> BaseError
    Window --> BaseTypes
    Window --> BaseHandle
    Window --> BaseError
    Window --> BaseFlags
    Window --> Event
    Window --> Input
    Context --> BaseHandle
    Context --> BaseError
    Context --> Event
    Context --> Window
```

### Cara Mengimpor

```cpp
import aru;      // aplikasi / unit test (target CMake: aru)
import aru.core; // konsumen internal inti (target CMake: aru_core)
```

---

## 2. `aru.core:windowing.Event`

Sumber: [engine/modules/core/windowing/event.cppm](../../engine/modules/core/windowing/event.cppm) · Namespace: `aru::windowing`

### Enum `KeyCode`, `MouseButton`, `KeyModifier`, & `EventType`

```cpp
enum class KeyCode : uint32_t {
    Unknown      = 0,  Escape       = 1,  Enter        = 2,  Space        = 3,
    Tab          = 4,  Backspace    = 5,  Left         = 6,  Right        = 7,
    Up           = 8,  Down         = 9,  A            = 10, B            = 11,
    C            = 12, D            = 13, E            = 14, F            = 15,
    G            = 16, H            = 17, I            = 18, J            = 19,
    K            = 20, L            = 21, M            = 22, N            = 23,
    O            = 24, P            = 25, Q            = 26, R            = 27,
    S            = 28, T            = 29, U            = 30, V            = 31,
    W            = 32, X            = 33, Y            = 34, Z            = 35,
    Num0         = 36, Num1         = 37, Num2         = 38, Num3         = 39,
    Num4         = 40, Num5         = 41, Num6         = 42, Num7         = 43,
    Num8         = 44, Num9         = 45, F1           = 46, F2           = 47,
    F3           = 48, F4           = 49, F5           = 50, F6           = 51,
    F7           = 52, F8           = 53, F9           = 54, F10          = 55,
    F11          = 56, F12          = 57, LeftShift    = 58, RightShift   = 59,
    LeftControl  = 60, RightControl = 61, LeftAlt      = 62, RightAlt     = 63,
    Delete       = 64, Count        = 65
};

enum class MouseButton : uint32_t {
    Left   = 0,
    Right  = 1,
    Middle = 2,
    Extra1 = 3,
    Extra2 = 4,
    Count  = 5
};

enum class KeyModifier : uint32_t {
    None    = 0x00000000,
    Shift   = 0x00000001,
    Control = 0x00000002,
    Alt     = 0x00000004,
    Super   = 0x00000008,
    FlagMax = 0xFFFFFFFF
};

using KeyModifierFlagBits = uint32_t;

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

inline constexpr auto infinite_wait_ms = uint32_t{0xFFFFFFFFu};
```

### Struct `Event`

```cpp
struct Event {
    EventType           type{EventType::None};
    uint32_t            window_id{0u};
    uint32_t            width{0u};
    uint32_t            height{0u};
    KeyCode             key{KeyCode::Unknown};
    KeyModifierFlagBits modifiers{0u};
    MouseButton         mouse_button{MouseButton::Left};
    int32_t             mouse_x{0};
    int32_t             mouse_y{0};
    float               scroll_delta_x{0.0f};
    float               scroll_delta_y{0.0f};
    uint32_t            codepoint{0u};
    bool                repeated{false};
};
```

| `EventType` | Field yang Diisi |
| :--- | :--- |
| `WindowCloseRequested`, `WindowFocused`, `WindowUnfocused` | `type`, `window_id` |
| `WindowResized`, `WindowMinimized`, `WindowRestored` | `type`, `window_id`, `width`, `height` |
| `KeyDown` | `type`, `window_id`, `key`, `modifiers`, `repeated` |
| `KeyUp` | `type`, `window_id`, `key`, `modifiers` |
| `MouseMoved` | `type`, `window_id`, `modifiers`, `mouse_x`, `mouse_y` |
| `MouseButtonDown`, `MouseButtonUp` | `type`, `window_id`, `modifiers`, `mouse_button`, `mouse_x`, `mouse_y` |
| `MouseScrolled` | `type`, `window_id`, `modifiers`, `mouse_x`, `mouse_y`, `scroll_delta_x`, `scroll_delta_y` |
| `TextInput` | `type`, `window_id`, `modifiers`, `codepoint` (scalar Unicode UTF-32) |

---

## 3. `aru.core:windowing.Input`

Sumber: [engine/modules/core/windowing/input.cppm](../../engine/modules/core/windowing/input.cppm) · Implementasi: [engine/sources/core/windowing/input.cpp](../../engine/sources/core/windowing/input.cpp) · Namespace: `aru::windowing`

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

- **State per frame (dikelola otomatis oleh `Context::pollEvents()`):** `beginFrame()` mereset *edge flags*, delta kursor, dan scroll; mempertahankan tombol yang sedang ditahan dan posisi kursor.
- **Penyaringan auto-repeat:** `keys_pressed` hanya di-set `true` bila `!event.repeated && !keys_down[idx]`.
- **Anti *delta spike*:** Event `MouseMoved` pertama hanya menginisialisasi posisi kursor tanpa menambah delta; `EventType::WindowUnfocused` otomatis memanggil `clearAll()`.

---

## 4. `aru.core:windowing.DynLib`

Sumber: [engine/modules/core/windowing/dynlib.cppm](../../engine/modules/core/windowing/dynlib.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/dynlib_win32.cpp](../../engine/sources/core/windowing/win32/dynlib_win32.cpp) · Namespace: `aru::windowing`

```cpp
class DynLib;
using DynLibHandle = aru::base::Handle<DynLib>;

[[nodiscard]] aru::base::Result<DynLibHandle> loadDynLib(std::string_view library_name);

class DynLib {
    void*       native_handle{};
    std::string library_path{};

    DynLib(void* raw_handle, std::string path) noexcept;

    friend aru::base::Result<DynLibHandle> loadDynLib(std::string_view library_name);

    public:
    ~DynLib() noexcept;

    DynLib(const DynLib&)            = delete("Pinned engine object; manage via Handle<T>");
    DynLib& operator=(const DynLib&) = delete("Pinned engine object; manage via Handle<T>");

    DynLib(DynLib&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
    DynLib& operator=(DynLib&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

    [[nodiscard]] bool                     isLoaded() const noexcept;
    [[nodiscard]] std::string_view         path() const noexcept;
    [[nodiscard]] aru::base::Result<void*> symbolRaw(std::string_view symbol_name) const;

    template <typename FnPtr>
    [[nodiscard]] aru::base::Result<FnPtr> symbol(std::string_view symbol_name) const;
};
```

| Operasi | Kode Error (`aru::base::ErrorCode`) | Penyebab |
| :--- | :--- | :--- |
| `loadDynLib(library_name)` | `InvalidArgument` | `library_name` kosong, mengandung `'\0'`, atau bukan UTF-8 valid |
| `loadDynLib(library_name)` | `LibraryLoadFailed` | Pemanggilan loader OS gagal (menyertakan `native_code`) |
| `DynLib::symbolRaw(symbol_name)` | `InvalidState` | Handle native pustaka belum termuat |
| `DynLib::symbolRaw(symbol_name)` | `InvalidArgument` | `symbol_name` kosong atau mengandung `'\0'` |
| `DynLib::symbolRaw(symbol_name)` | `NotFound` | Simbol tidak ditemukan (menyertakan `native_code`) |

`DynLib` adalah *single pinned class* (`aru::base::PinnedObject<DynLib>`) — seluruh method berada langsung di `class DynLib` dan kepemilikan dipegang caller melalui `DynLibHandle`.

---

## 5. `aru.core:windowing.Window`

Sumber: [engine/modules/core/windowing/window.cppm](../../engine/modules/core/windowing/window.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/window_win32.cpp](../../engine/sources/core/windowing/win32/window_win32.cpp) · Namespace: `aru::windowing`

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
    void*               display_or_instance{};
    void*               window_or_surface{};

    [[nodiscard]] constexpr bool isValid() const noexcept {
        return display_or_instance != nullptr && window_or_surface != nullptr;
    }
};
```

### Pinned Class `Window` & `WindowHandle`

```cpp
class Context;

class Window {
    // ... private state (termasuk Context* owner_context) ...

    public:
    ~Window() noexcept;

    Window(const Window&)            = delete("Pinned engine object; manage via Handle<T>");
    Window& operator=(const Window&) = delete("Pinned engine object; manage via Handle<T>");

    Window(Window&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
    Window& operator=(Window&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

    [[nodiscard]] uint32_t                id() const noexcept;
    [[nodiscard]] std::string_view        title() const noexcept;
    [[nodiscard]] aru::base::Result<void> setTitle(std::string_view new_title);
    [[nodiscard]] aru::base::Result<void> setIconRgba8(uint32_t width, uint32_t height, std::span<const std::byte> rgba8_pixels);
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

using WindowHandle = aru::base::Handle<Window>;
```

- **Kepemilikan Caller-Owned RAII:** `Context::createWindow()` mengembalikan `Result<WindowHandle>`. Window dihancurkan secara deterministik saat `WindowHandle` keluar dari scope atau di-`reset()` (method `destroyWindow()` pada `Context` **telah dihapus**).
- **Keamanan *Out-of-Order Teardown*:** Saat `~Window()` berjalan dan `owner_context != nullptr`, ia memanggil `ContextInternal::detachWindow(*owner_context, this)`. Sebaliknya, bila `Context` dihancurkan terlebih dahulu sebelum `WindowHandle`, `~Context()` melepaskan relasi sehingga tidak terjadi *use-after-free* (diverifikasi oleh `windowing.Context out-of-order destruction detaches window safely`).
- **`setTitle(new_title)`:** `InvalidState` jika native handle kosong, `InvalidArgument` untuk UTF-8 invalid / `'\0'`, `PlatformFailure` jika `SetWindowTextW` gagal.
- **`setIconRgba8(width, height, rgba8_pixels)`:** Validasi dimensi dan panjang byte *overflow-safe*, *alpha-premultiplied box-downsample* bila > `64×64`, dan pembuatan ikon Win32 (`CreateIconIndirect` + cleanup GDI di `gdi32`).

---

## 6. `aru.core:windowing.Context`

Sumber: [engine/modules/core/windowing/context.cppm](../../engine/modules/core/windowing/context.cppm) · Implementasi Win32: [engine/sources/core/windowing/win32/context_win32.cpp](../../engine/sources/core/windowing/win32/context_win32.cpp) · Namespace: `aru::windowing`

```cpp
class Context;
using ContextHandle = aru::base::Handle<Context>;

[[nodiscard]] aru::base::Result<ContextHandle> createContext();

class Context {
    void*                native_instance{};
    std::string          window_class_name{};
    uint32_t             next_window_id{1u};
    std::vector<Window*> windows{};
    std::vector<Event>   frame_events{};

    Context(void* instance_handle, std::string class_name) noexcept;

    friend struct ContextInternal;
    friend aru::base::Result<ContextHandle> createContext();

    public:
    ~Context() noexcept;

    Context(const Context&)            = delete("Pinned engine object; manage via Handle<T>");
    Context& operator=(const Context&) = delete("Pinned engine object; manage via Handle<T>");

    Context(Context&&) noexcept            = delete("Pinned engine object; manage via Handle<T>");
    Context& operator=(Context&&) noexcept = delete("Pinned engine object; manage via Handle<T>");

    [[nodiscard]] aru::base::Result<WindowHandle> createWindow(const WindowDesc& desc);
    void                                          pollEvents() noexcept;
    void                                          waitEvents(uint32_t timeout_ms = infinite_wait_ms) noexcept;
    [[nodiscard]] std::span<const Event>          events() const noexcept;
    [[nodiscard]] size_t                          windowCount() const noexcept;
};
```

| Operasi | Kode Error (`aru::base::ErrorCode`) | Penyebab |
| :--- | :--- | :--- |
| `createContext()` | `PlatformFailure` | Gagal `GetModuleHandleW`, gagal encode nama kelas, atau `RegisterClassExW` gagal |
| `Context::createWindow(desc)` | `InvalidArgument` | Dimensi `0` / melebihi `INT_MAX`, atau `desc.title` bukan UTF-8 valid / mengandung `'\0'` |
| `Context::createWindow(desc)` | `InvalidState` | `window_class_name` tidak valid atau `native_instance == nullptr` |
| `Context::createWindow(desc)` | `PlatformFailure` | `AdjustWindowRectEx` atau `CreateWindowExW` gagal |

- **`pollEvents()`:** Memanggil `beginFrame()` pada setiap window aktif, mengosongkan `frame_events`, menguras pesan OS (`PeekMessageW` → `TranslateMessage` → `DispatchMessageW`), lalu meneruskan event ke `InputState::applyEvent()`.
- **`waitEvents(timeout_ms = infinite_wait_ms)`:** Bila antrean pesan kosong, menunggu via `MsgWaitForMultipleObjects` lalu memanggil `pollEvents()`.
- **`events()`:** Mengembalikan `std::span<const Event>` read-only yang berlaku hingga `pollEvents()`/`waitEvents()` berikutnya atau penghancuran `Context`.

---

## 7. Detail Backend Win32 & Status Verifikasi

- **Zero Exceptions, Zero Virtualism:** Seluruh unit dikompilasi dengan `-fno-exceptions -fno-rtti` (GCC).
- **Registrasi kelas window unik:** Setiap `createContext()` menaikkan counter atomik untuk menghasilkan nama kelas `ArunimestaWindowClass_<id>`.
- **`WM_CLOSE` tidak memanggil `DestroyWindow`:** Hanya menyetel `close_requested = true` dan mendorong `EventType::WindowCloseRequested`; destruksi window terjadi saat `WindowHandle` di-reset/keluar dari scope.
- **Input Teks Unicode (`WM_CHAR`):** Menggabungkan pasangan *surrogate* UTF-16 menjadi scalar Unicode UTF-32 pada `Event::codepoint`.
- **Unit test ([tests/core_windowing_tests.cpp](../../tests/core_windowing_tests.cpp), `aru_core_windowing_tests`) — 11 test:**
  1. `windowing.InputState key transitions and repeat filtering`
  2. `windowing.InputState mouse button transitions across frames`
  3. `windowing.InputState cursor deltas and scroll accumulation`
  4. `windowing.InputState WindowUnfocused clears state and prevents delta spike`
  5. `windowing.DynLib load, symbol resolution, and error handling`
  6. `windowing.Context validation and hidden window lifecycle`
  7. `windowing.Context out-of-order destruction detaches window safely`
  8. `windowing.Context repeated create and destroy cycles`
  9. `windowing.waitEvents and TextInput event`
  10. `windowing.KeyCode Delete enum value and InputState round-trip`
  11. `windowing.Window setIconRgba8 validation and downsampling`

---

## 8. Contoh Penggunaan C++26

```cpp
#include <cstdint>

import aru;

namespace {
    using ProcessIdFn = uint32_t (*)();
}

int main() {
    using namespace aru::base;
    using namespace aru::windowing;

    auto context_result = createContext();
    if (!context_result.has_value()) {
        logError("App", "Failed to create context: {}", context_result.error().format());
        return 1;
    }
    auto context = std::move(context_result.value());

    const auto flags = WindowFlag::Resizable | (WindowFlag::Visible | (WindowFlag::Centered | Flags<WindowFlag>{WindowFlag::HighDpi}));
    const auto desc  = WindowDesc{
        .title  = "Arunimesta — Demo Windowing",
        .extent = WindowExtent{.width = 1280u, .height = 720u},
        .flags  = flags
    };

    auto window_result = context->createWindow(desc);
    if (!window_result.has_value()) {
        logError("App", "Failed to create window: {}", window_result.error().format());
        return 1;
    }
    auto window = std::move(window_result.value());

    while (!window->shouldClose()) {
        context->pollEvents();

        for (const auto& event : context->events()) {
            if (event.type == EventType::WindowResized) {
                logInfo("App", "Resized to {}x{}", event.width, event.height);
            }
            else if (event.type == EventType::KeyDown && !event.repeated) {
                const auto has_ctrl = hasFlag(event.modifiers, KeyModifier::Control);
                logDebug("App", "KeyDown id={}, ctrl={}", static_cast<uint32_t>(event.key), has_ctrl);
            }
        }

        if (window->input().isKeyPressed(KeyCode::Escape)) {
            window->requestClose();
        }
    }

    if (auto lib_result = loadDynLib("kernel32.dll"); lib_result.has_value()) {
        const auto& lib = *lib_result.value();
        if (const auto fn_result = lib.symbol<ProcessIdFn>("GetCurrentProcessId"); fn_result.has_value()) {
            logInfo("App", "PID={}", fn_result.value()());
        }
    }

    window.reset(); // destruksi window secara deterministik sebelum context
    return 0;
}
```

---

## 9. Referensi Terkait

- [AGENTS.md](../../AGENTS.md) — Konvensi modul C++26, hybrid ownership, Zero Exceptions / Zero Virtualism
- [Referensi API Base](base.md) — `Handle<T>`, `PinnedObject<T>`, `Result<T>`, & `Flags<Enum>`
- [Referensi API Graphics](graphics.md) — `NativeSurfaceHandle` untuk pembuatan `Surface`
- [Panduan Build](../building.md) — Flag compiler, `user32`/`gdi32`, `aru_core_windowing_tests`, & mode `--smoke`
- [Arsitektur Besar](../architecture.md) — Desain layer & model *compile/link-time polymorphism*
- [Coding Style](../coding-style.md) — Aturan penamaan, formatting, & isolasi `.cppm`
- [Roadmap Phase 0–7](../roadmap.md) — Status pengembangan lintas fase
