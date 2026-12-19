# renaru API Reference

`renaru` is the project's Vulkan bootstrap and surface module. Its facade (`renaru/modules/lib.cppm`) re-exports the `renaru:error`, `renaru:instance`, and `renaru:surface` partitions. The current public API provides error reporting, Vulkan version packing, instance creation, and Win32 surface creation.

A `renaru:adapter` partition exists in `renaru/modules/adapter.cppm` and is registered in `renaru/CMakeLists.txt`, but it is currently empty and not re-exported by the facade.

## `renaru::Handle<T>`

```cpp
template <typename T> using Handle = std::unique_ptr<T>;
```

Owning smart-pointer alias used for `Instance` and `Surface` handles.

## `renaru::Error`

An error value returned by Vulkan setup operations.

### `Error::Code`

A scoped `uint32_t` enum describing the failure:

| Value | Numeric value | Meaning |
| --- | ---: | --- |
| `None` | `0x00000000` | No error; default value of `Error::code`. |
| `InstanceVersionEnumerationFailed` | `0x00000001` | Instance extension or layer enumeration failed. |
| `InstanceLoadFeaturesFailed` | `0x00000002` | Loading `vkGetInstanceProcAddr` from the Vulkan loader failed. |
| `InstanceCreateFailed` | `0x00000003` | Vulkan instance creation or debug-messenger creation failed. |
| `SurfaceCreateFailed` | `0x00000004` | Win32 Vulkan surface creation failed. |
| `MemoryAllocationFailed` | `0x00000005` | Reserved memory allocation error; not currently returned. |
| `Unknown` | `0xFFFFFFFF` | Reserved unknown error; not currently returned. |

### `Error::code`

The `Code` value describing the error. It is value-initialized to `Code::None`.

## `renaru::Instance`

A non-copyable, non-movable owner of a `vk::Instance` and, when created in Debug builds, its `vk::DebugUtilsMessengerEXT`. Instances are created via `createInstance` and returned inside `Handle<Instance>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `loader_` | `vk::detail::DynamicLoader` | Vulkan dynamic loader member. |
| `dispatcher_` | `vk::detail::DispatchLoaderDynamic` | Vulkan-Hpp function dispatcher used for instance-level calls and cleanup. |
| `instance_` | `vk::Instance` | Owned Vulkan instance. |
| `debugMessenger_` | `vk::DebugUtilsMessengerEXT` | Owned debug messenger when created in Debug builds. |

### `~Instance() noexcept`

Destroys `debugMessenger_` if valid, then destroys `instance_` if valid.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Instance>`.

### `createSurface`

```cpp
std::expected<Handle<Surface>, Error> createSurface(const Handle<winaru::Window>& window) const;
```

Queries the native Win32 `(hInstance, hwnd)` pair via `window->getPointer()`, fills a `vk::Win32SurfaceCreateInfoKHR`, and creates a `vk::SurfaceKHR` with `instance_.createWin32SurfaceKHR`. Returns `SurfaceCreateFailed` if creation fails.

## `renaru::Surface`

A non-copyable, non-movable owner of a `vk::SurfaceKHR`. It holds a `const Instance&` reference to its parent instance, which must outlive the `Surface`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `baseInstance_` | `const Instance&` | Parent instance used to destroy the surface. |
| `surface_` | `vk::SurfaceKHR` | Owned Vulkan surface handle. |

### `~Surface() noexcept`

Destroys `surface_` via `baseInstance_.instance_.destroySurfaceKHR` if valid.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Surface>`.

## `renaru::makeVersion`

```cpp
uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
```

Packs major, minor, and patch components into the Vulkan version integer format using `VK_MAKE_VERSION`.

## `renaru::createInstance`

```cpp
std::expected<Handle<Instance>, Error> createInstance(std::string_view name, uint32_t version);
```

Loads `vkGetInstanceProcAddr` dynamically, queries the instance version and available extensions/layers, and creates a `vk::Instance` with the supplied application name and version. Available `VK_KHR_win32_surface`, `VK_KHR_surface`, and `VK_EXT_debug_utils` extensions are enabled. In Debug builds (`!NDEBUG`), `VK_LAYER_KHRONOS_validation` is enabled when available and a debug-utils messenger is created.

Asserts that `name` is non-empty and `version` is non-zero in assertion-enabled builds.

Example:

```cpp
import aru;

auto windowResult = winaru::createWindow("My Window", 800, 600);
if (!windowResult) {
	return 1;
}
const auto window = std::move(windowResult.value());

auto instanceResult = renaru::createInstance("My Vulkan Instance", renaru::makeVersion(1, 0, 0));
if (!instanceResult) {
	return 1;
}
auto instance = std::move(instanceResult.value());

auto surfaceResult = instance->createSurface(window);
if (!surfaceResult) {
	return 1;
}
const auto surface = std::move(surfaceResult.value());
```

## API scope

This reference follows the declarations in `renaru/modules/` and implementations in `renaru/sources/instance.cpp` and `renaru/sources/surface.cpp`. Update it whenever the public interface or behavior changes.
