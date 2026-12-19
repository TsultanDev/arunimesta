# winaru API Reference

`winaru` is the project's native Win32 window module. Its facade (`winaru/modules/lib.cppm`) re-exports `winaru:window` and `winaru:error`. It links against `user32` and `gdi32`.

## `winaru::Handle<T>`

```cpp
template <typename T> using Handle = std::unique_ptr<T>;
```

Owning smart-pointer alias used for `Window` handles.

## `winaru::Error`

A small error value returned when window setup fails.

### `Error::Code`

A scoped `uint32_t` enum identifying the error:

| Value | Numeric value | Meaning |
| --- | ---: | --- |
| `None` | `0x00000000` | No error; default value of `Error::code`. |
| `WindowSystemInitializationFailed` | `0x00000001` | `GetModuleHandle` or `RegisterClassEx` failed. |
| `WindowCreationFailed` | `0x00000002` | `CreateWindowEx` returned `nullptr`. |
| `MemoryAllocationFailed` | `0x00000003` | Reserved memory allocation error; not currently returned. |
| `Unknown` | `0xFFFFFFFF` | Reserved unknown error; not currently returned. |

### `Error::code`

The `Code` identifying this error. It is value-initialized to `Code::None`.

## `winaru::Window`

A non-copyable, non-movable owner of a Win32 `HWND`. Instances are created via `createWindow` and returned inside `Handle<Window>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `hInstance_` | `HINSTANCE` | Module handle associated with the window class. |
| `hwnd_` | `HWND` | Owned Win32 window handle. |
| `title_` | `std::string` | Owned copy of the window title. |
| `width_` | `uint32_t` | Requested window width. |
| `height_` | `uint32_t` | Requested window height. |
| `isOpen_` | `bool` | Whether the event loop should continue; set `false` after `WM_QUIT`. |

### `~Window() noexcept`

Calls `DestroyWindow(hwnd_)` if `hwnd_` is non-null.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Window>`.

### `bool isOpen() const noexcept`

Returns the current open state. Becomes `false` when `pollEvents` processes `WM_QUIT`.

### `void pollEvents()`

Drains pending Win32 messages via `PeekMessage(..., PM_REMOVE)`, forwarding each through `TranslateMessage` and `DispatchMessage`. Sets `isOpen_` to `false` when `WM_QUIT` is received.

### `std::pair<void*, void*> getPointer() const`

Returns `{hInstance_, hwnd_}` as type-erased pointers for platform integration (used by `renaru::Instance::createSurface` to create a `vk::Win32SurfaceCreateInfoKHR`).

## `winaru::createWindow`

```cpp
std::expected<Handle<Window>, Error> createWindow(std::string_view title, uint32_t width, uint32_t height);
```

Obtains the process `HINSTANCE` via `GetModuleHandle(nullptr)`, registers the `Arunimesta` window class with `RegisterClassEx`, creates the window with `CreateWindowEx`, and shows/updates it (`ShowWindow` / `UpdateWindow`).

Asserts that `title` is non-empty and both `width` and `height` are non-zero in assertion-enabled builds. Returns `WindowSystemInitializationFailed` or `WindowCreationFailed` on failure.

Example:

```cpp
import winaru;

int main() {
	auto windowResult = winaru::createWindow("My Window", 800, 600);
	if (!windowResult) {
		return 1;
	}

	const auto window = std::move(windowResult.value());
	while (window->isOpen()) {
		window->pollEvents();
	}
}
```

## API scope

This reference follows the declarations in `winaru/modules/` and implementation in `winaru/sources/window.cpp`. Update it when the public module interface or behavior changes.
