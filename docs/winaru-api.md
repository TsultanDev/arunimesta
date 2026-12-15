# winaru API Reference

`winaru` is the project's SDL3-backed window module. Its public API is exported by the `winaru` module facade (`winaru/modules/lib.cppm`) and currently consists of `Error`, `Window`, the `ResultWindow` alias, and `createWindow`.

## `winaru::Error`

A small error value returned when window setup fails.

### `Error::Code`

A scoped `uint32_t` enum identifying the error:

| Value | Numeric value | Meaning |
| --- | ---: | --- |
| `None` | `0x00000000` | No error; this is the default value of `Error::code`. |
| `WindowSystemInitializationFailed` | `0x00000001` | SDL video subsystem initialization failed while creating a window. |
| `WindowCreationFailed` | `0x00000002` | SDL could not create the requested window after video initialization. |
| `Unknown` | `0x80000000` | Reserved/general unknown error value; the current implementation does not return it. |

### `Error::code`

The `Code` identifying this error. It is value-initialized to `Code::None`.

## `winaru::Window`

A move-only owner of an `SDL_Window`. The implementation destroys the owned SDL window when the `Window` is destroyed. Copy construction and copy assignment are disabled.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `window_` | `SDL_Window*` | The SDL window handle owned by this object. |
| `title_` | `std::string` | An owned copy of the window title. |
| `width_` | `uint32_t` | Requested window width. |
| `height_` | `uint32_t` | Requested window height. |
| `isOpen_` | `bool` | Whether the event loop should continue; set false after an SDL quit event and on a moved-from object. |

### `Window(SDL_Window* window, std::string_view title, uint32_t width, uint32_t height)`

Constructs a `Window` around the supplied SDL handle, copies the title, records the dimensions, and marks the window open. The object takes ownership of `window`; do not pass a handle that another owner will also destroy.

### `~Window() noexcept`

Destroys the owned SDL window when the handle is non-null. It does not call `SDL_Quit`.

### `Window(const Window&) = delete`

Copy construction is disabled because the class uniquely owns its SDL window.

### `Window& operator=(const Window&) = delete`

Copy assignment is disabled for the same single-ownership reason.

### `Window(Window&& other) noexcept`

Transfers the SDL handle and window state from `other`. The source handle becomes null and its open state becomes false.

### `Window& operator=(Window&& other) noexcept`

Releases this object's current SDL window, if any, then takes ownership and state from `other`. Self-assignment has no effect. The source handle becomes null and its open state becomes false.

### `bool isOpen() const noexcept`

Returns the current open state. The state becomes false when `pollEvents` receives an SDL quit event.

### `void pollEvents()`

Drains pending SDL events. When it sees `SDL_EVENT_QUIT`, it marks this window closed. Call regularly from the application's event loop. Other event types are currently ignored.

## `winaru::ResultWindow`

Alias for `std::expected<Window, Error>`. A successful result contains a `Window`; a failed result contains an `Error`.

## `winaru::createWindow`

```cpp
ResultWindow createWindow(std::string_view title, uint32_t width, uint32_t height);
```

Initializes SDL's video subsystem and creates a window with the requested title and dimensions. On success, returns an owning `Window`. On failure, returns `WindowSystemInitializationFailed` or `WindowCreationFailed` as appropriate. If SDL window creation fails after successful initialization, the implementation calls `SDL_Quit` before returning the error. Successful window destruction currently destroys the window handle but does not deinitialize SDL.

Example:

```cpp
import winaru;

int main() {
	auto result = winaru::createWindow("My Window", 800, 600);
	if (!result) {
		return 1;
	}

	auto& window = *result;
	while (window.isOpen()) {
		window.pollEvents();
	}
}
```

## API scope

This reference follows the declarations and implementation currently in `winaru/modules/` and `winaru/sources/window.cpp`. Update it when the public module interface or behavior changes.
