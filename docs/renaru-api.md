# renaru API Reference

`renaru` is the project's Vulkan bootstrap, surface, and adapter module. Its facade (`renaru/modules/lib.cppm`) re-exports the `renaru:error`, `renaru:instance`, `renaru:surface`, and `renaru:adapter` partitions. The current public API provides error reporting, Vulkan version packing, instance creation, Win32 surface creation, and physical-device adapter selection.

## `renaru::Handle<T>`

```cpp
template <typename T> using Handle = std::unique_ptr<T>;
```

Owning smart-pointer alias used for `Instance`, `Surface`, and `Adapter` handles.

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
| `AdapterRequestFailed` | `0x00000006` | Physical-device enumeration failed, returned no devices, or no device matched the requested properties. |
| `Unknown` | `0xFFFFFFFF` | Reserved unknown error; not currently returned. |

### `Error::code`

The `Code` value describing the error. It is value-initialized to `Code::None`.

## `renaru::AdapterRequestProperties`

Filter and selection options passed to `Instance::requestAdapter`:

```cpp
struct AdapterRequestProperties {
	bool					isDiscreteGpu	= false;
	bool					isLatestVersion	= false;
	const Handle<Surface>*	targetSurface	= nullptr;
};
```

| Field | Type | Default | Purpose |
| --- | --- | --- | --- |
| `isDiscreteGpu` | `bool` | `false` | When `true`, only considers devices with `vk::PhysicalDeviceType::eDiscreteGpu`. |
| `isLatestVersion` | `bool` | `false` | When `true`, selects the matching device with the highest `apiVersion`; otherwise picks the first matching device. |
| `targetSurface` | `const Handle<Surface>*` | `nullptr` | Optional non-owning pointer to a surface handle. When non-null (and pointing to a non-null handle), only considers devices with at least one queue family supporting presentation to that surface. |

`targetSurface` is stored as a non-owning pointer rather than `Handle<Surface>` by value both because `Surface` is only forward-declared inside `renaru:instance` and so requesting an adapter does not take ownership of the caller's surface.

## `renaru::Instance`

A non-copyable, non-movable owner of a `vk::Instance` and, when created in Debug builds, its `vk::DebugUtilsMessengerEXT`. Instances are created via `createInstance` and returned inside `Handle<Instance>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `dispatcher_` | `vk::detail::DispatchLoaderDynamic` | Vulkan-Hpp function dispatcher used for instance-level calls and cleanup. |
| `instance_` | `vk::Instance` | Owned Vulkan instance. |
| `debugMessenger_` | `vk::DebugUtilsMessengerEXT` | Owned debug messenger when created in Debug builds. |

### `~Instance() noexcept`

Destroys `debugMessenger_` if valid, then destroys `instance_` if valid.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Instance>`.

### `createSurface`

```cpp
[[nodiscard]] std::expected<Handle<Surface>, Error> createSurface(const Handle<winaru::Window>& window) const;
```

Queries the native Win32 `(hInstance, hwnd)` pair via `window->getPointer()`, fills a `vk::Win32SurfaceCreateInfoKHR`, and creates a `vk::SurfaceKHR` with `instance_.createWin32SurfaceKHR`. Returns `SurfaceCreateFailed` if creation fails.

### `requestAdapter`

```cpp
[[nodiscard]] std::expected<Handle<Adapter>, Error> requestAdapter(const AdapterRequestProperties& props) const;
```

Enumerates available physical devices via `instance_.enumeratePhysicalDevices(dispatcher_)`, filters candidates according to `props` (`isDiscreteGpu` and optional `targetSurface` presentation support via `getSurfaceSupportKHR`), and selects either the first matching device or the one with the highest `apiVersion` when `props.isLatestVersion` is `true`.

Returns `AdapterRequestFailed` if enumeration fails, no physical devices are available, or no device satisfies the requested properties.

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

## `renaru::Adapter`

A non-copyable, non-movable wrapper around a selected `vk::PhysicalDevice` and its cached properties. It holds a `const Instance&` reference to its parent instance, which must outlive the `Adapter`. Instances are created via `Instance::requestAdapter` and returned inside `Handle<Adapter>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `baseInstance_` | `const Instance&` | Parent instance that owns the physical device handle. |
| `physicalDevice_` | `vk::PhysicalDevice` | Selected Vulkan physical device handle. |
| `deviceName_` | `const std::string` | Cached physical device name. |
| `deviceApiVersion_` | `uint32_t` | Cached Vulkan API version supported by the device. |
| `deviceType_` | `vk::PhysicalDeviceType` | Cached physical device type (e.g. discrete, integrated). |

### `~Adapter() noexcept`

Logs adapter teardown (including `deviceName_`) in Debug builds (`!NDEBUG`). Because `vk::PhysicalDevice` is implicitly owned by the parent `vk::Instance`, no explicit Vulkan destroy call is required.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Adapter>`.

## `renaru::makeVersion`

```cpp
uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
```

Packs major, minor, and patch components into the Vulkan version integer format using `VK_MAKE_VERSION`.

## `renaru::createInstance`

```cpp
std::expected<Handle<Instance>, Error> createInstance(std::string_view name, uint32_t version);
```

Loads `vkGetInstanceProcAddr` via a file-scope `static vk::detail::DynamicLoader`, queries the instance version and available extensions/layers, and creates a `vk::Instance` with the supplied application name and version. Available `VK_KHR_win32_surface`, `VK_KHR_surface`, and `VK_EXT_debug_utils` extensions are enabled. In Debug builds (`!NDEBUG`), `VK_LAYER_KHRONOS_validation` is enabled when available and a debug-utils messenger is created.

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

auto adapterRequirements = renaru::AdapterRequestProperties{
	.isDiscreteGpu = true,
	.isLatestVersion = true,
	.targetSurface = &surface
};
auto adapterResult = instance->requestAdapter(adapterRequirements);
if (!adapterResult) {
	return 1;
}
auto adapter = std::move(adapterResult.value());
```

## API scope

This reference follows the declarations in `renaru/modules/` and implementations in `renaru/sources/instance.cpp`, `renaru/sources/surface.cpp`, and `renaru/sources/adapter.cpp`. Update it whenever the public interface or behavior changes.
