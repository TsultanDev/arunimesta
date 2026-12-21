# renaru API Reference

`renaru` is the project's Vulkan bootstrap, surface, and adapter module. Its facade (`renaru/modules/lib.cppm`) re-exports the `renaru:error`, `renaru:instance`, `renaru:surface`, and `renaru:adapter` partitions. The current public API provides error reporting, Vulkan version packing, instance creation, Win32 surface creation, and priority-based physical-device adapter selection.

An early `renaru:device` partition (`renaru/modules/device.cppm` and `renaru/sources/device.cpp`) is present in the tree for logical device creation, but is currently commented out in `renaru/CMakeLists.txt` and `renaru/modules/lib.cppm`.

## `renaru::Handle<T>`

```cpp
template <typename T> using Handle = std::unique_ptr<T>;
```

Owning smart-pointer alias used for `Instance`, `Surface`, `Adapter`, and `Device` handles.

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
| `AdapterRequestFailed` | `0x00000006` | Physical-device enumeration failed, returned no devices, an invalid surface was provided, or no device supported the requested surface. |
| `DeviceCreateFailed` | `0x00000007` | Logical device creation failed (used by `renaru:device`). |
| `Unknown` | `0xFFFFFFFF` | Reserved unknown error; not currently returned. |

### `Error::code`

The `Code` value describing the error. It is value-initialized to `Code::None`.

## `renaru::AdapterType` and `renaru::AdapterPriority`

Used to build a FIFO priority queue for `Instance::requestAdapter`:

```cpp
enum class AdapterType : uint32_t {
	Discrete	= 0x10000000,
	Integrated	= 0x10000001,
	CPU			= 0x10000002,
	Virtual		= 0x10000003,
};

using AdapterPriority = std::variant<const Handle<Surface>*, AdapterType>;
```

| `AdapterType` value | Numeric value | Vulkan equivalent |
| --- | ---: | --- |
| `Discrete` | `0x10000000` | `vk::PhysicalDeviceType::eDiscreteGpu` |
| `Integrated` | `0x10000001` | `vk::PhysicalDeviceType::eIntegratedGpu` |
| `CPU` | `0x10000002` | `vk::PhysicalDeviceType::eCpu` |
| `Virtual` | `0x10000003` | `vk::PhysicalDeviceType::eVirtualGpu` |

Surface entries are passed as `const Handle<Surface>*` (a non-owning pointer) so requesting an adapter does not take ownership of the caller's `Surface`.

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
[[nodiscard]] std::expected<Handle<Adapter>, Error> requestAdapter(std::queue<AdapterPriority> priorities) const;
```

Enumerates available physical devices via `instance_.enumeratePhysicalDevices(dispatcher_)` and narrows the candidate list using `priorities` in FIFO order:

- If `priorities` is empty, logs a warning to `stderr` and returns `devices.front()` with its queue families populated (`surfaceSupport_ = false`).
- For a `const Handle<Surface>*` priority: validates the surface pointer/handle, records it as `targetSurface`, and filters candidates to devices with at least one queue family supporting presentation (`getSurfaceSupportKHR`). Returns `AdapterRequestFailed` if the surface is invalid or no candidate supports it.
- For an `AdapterType` priority: when more than one candidate remains, narrows candidates to those matching the corresponding `vk::PhysicalDeviceType` if at least one matches (otherwise keeps the current candidates for fallback or later priorities).
- After processing all priorities, selects `devices.front()` (either the single narrowed device or the first remaining candidate if priorities could not narrow to one) and populates `Adapter::queueFamilies_` (including `surfaceSupport_` against `targetSurface` when provided).

Returns `AdapterRequestFailed` if physical-device enumeration fails, no devices are present, an invalid surface is provided, or no device supports a requested surface.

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

A non-copyable, non-movable wrapper around a selected `vk::PhysicalDevice`, its cached metadata, and its enumerated queue families. It holds a `const Instance&` reference to its parent instance, which must outlive the `Adapter`. Instances are created via `Instance::requestAdapter` and returned inside `Handle<Adapter>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `baseInstance_` | `const Instance&` | Parent instance that owns the physical device handle. |
| `physicalDevice_` | `vk::PhysicalDevice` | Selected Vulkan physical device handle. |
| `deviceName_` | `const std::string` | Cached physical device name. |
| `deviceType_` | `vk::PhysicalDeviceType` | Cached physical device type (e.g. discrete, integrated). |
| `queueFamilies_` | `std::vector<QueueFamily>` | Enumerated queue families for the selected physical device. Each `QueueFamily` stores `flags_` (`vk::QueueFlags`), `surfaceSupport_` (`bool`), and `adapterQueues_` (`std::vector<AdapterQueue>` sized to `queueCount`, each tracking `alreadyRequested_`). |

### `~Adapter() noexcept`

Logs adapter teardown (including `deviceName_`) in Debug builds (`!NDEBUG`). Because `vk::PhysicalDevice` is implicitly owned by the parent `vk::Instance`, no explicit Vulkan destroy call is required.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Adapter>`.

### `createDevice` *(work in progress)*

```cpp
std::expected<Handle<Device>, Error> createDevice(std::string_view label) const;
```

Declared on `Adapter` and implemented in `renaru/sources/device.cpp`, which is currently commented out in `renaru/CMakeLists.txt` and `renaru/modules/lib.cppm`.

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
#include <queue>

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

std::queue<renaru::AdapterPriority> adapterPriorities{};
adapterPriorities.emplace(&surface);
adapterPriorities.emplace(renaru::AdapterType::Discrete);
auto adapterResult = instance->requestAdapter(std::move(adapterPriorities));
if (!adapterResult) {
	return 1;
}
auto adapter = std::move(adapterResult.value());
```

## API scope

This reference follows the declarations in `renaru/modules/` and implementations in `renaru/sources/instance.cpp`, `renaru/sources/surface.cpp`, and `renaru/sources/adapter.cpp` (plus the work-in-progress `renaru/sources/device.cpp`). Update it whenever the public interface or behavior changes.
