# renaru API Reference

`renaru` is the project's Vulkan bootstrap, surface, adapter, device, and queue module. Its facade (`renaru/modules/lib.cppm`) re-exports the `renaru:error`, `renaru:instance`, `renaru:surface`, `renaru:adapter`, `renaru:device`, and `renaru:queue` partitions.

## `renaru::Handle<T>`

```cpp
template <typename T> using Handle = std::unique_ptr<T>;
```

Owning smart-pointer alias used for `Instance`, `Surface`, `Adapter`, `Device`, and `Queue` handles.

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
| `DeviceCreateFailed` | `0x00000007` | Logical device creation failed. |
| `DebugFunctionFailed` | `0x00000008` | Setting a Vulkan debug utils object name failed. |
| `Unknown` | `0xFFFFFFFF` | Reserved/general unknown error. |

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

Enumerates available physical devices and narrows candidates using `priorities` in FIFO order (surface presentation support and `AdapterType` preference), selecting `devices.front()` if priorities do not narrow to a single device, and caching the selected device's queue-family metadata on the returned `Adapter`.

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
| `queueFamilies_` | `std::vector<QueueFamily>` | Enumerated queue families for the selected physical device. Each `QueueFamily` stores `index_` (`uint32_t`), `flags_` (`vk::QueueFlags`), `queueCount_` (`uint32_t`), and `surfaceSupport_` (`bool`). |

### `~Adapter() noexcept`

Destructor for the adapter wrapper. Because `vk::PhysicalDevice` is implicitly owned by the parent `vk::Instance`, no explicit Vulkan destroy call is required.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Adapter>`.

### `createDevice`

```cpp
[[nodiscard]] std::expected<Handle<Device>, Error> createDevice(std::string_view label) const;
```

Creates a logical `vk::Device` for this adapter and assigns `label` as its debug label. Returns `DeviceCreateFailed` or `DebugFunctionFailed` on failure.

## `renaru::Device`

A non-copyable, non-movable owner of a `vk::Device` and its device-level `vk::detail::DispatchLoaderDynamic`. It holds a `const Adapter&` reference to its parent adapter, which must outlive the `Device`. Instances are created via `Adapter::createDevice` and returned inside `Handle<Device>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `baseAdapter_` | `const Adapter&` | Parent adapter from which the logical device was created. |
| `device_` | `vk::Device` | Owned Vulkan logical device. |
| `label_` | `std::string` | Debug label associated with the device. |
| `dispatcher_` | `vk::detail::DispatchLoaderDynamic` | Device-level Vulkan-Hpp dynamic dispatcher. |

### `~Device() noexcept`

Destroys `device_` if valid.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Device>`.

### `requestQueues`

```cpp
[[nodiscard]] std::expected<std::vector<Handle<Queue>>, Error> requestQueues(const std::vector<std::string_view>& labels) const;
```

Retrieves `vk::Queue` handles from the logical device, associates them with debug labels from `labels`, and returns them wrapped in `Handle<Queue>`.

## `renaru::Queue`

A non-copyable, non-movable wrapper around a `vk::Queue` along with its debug label, queue family flags, and surface presentation support. It holds a `const Device&` reference to its parent device, which must outlive the `Queue`. Instances are created via `Device::requestQueues` and returned inside `Handle<Queue>`.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `baseDevice_` | `const Device&` | Parent logical device owning the queue. |
| `queue_` | `vk::Queue` | Underlying Vulkan queue handle. |
| `label_` | `std::string` | Debug label associated with the queue. |
| `flags_` | `vk::QueueFlags` | Queue family capability flags (`vk::QueueFlagBits`). |
| `surfaceSupport_` | `bool` | Whether the queue's family supports presenting to the target surface. |

### `~Queue() noexcept`

Destructor for the queue wrapper. Vulkan queues are implicitly owned by the logical device and do not require explicit destruction.

### Copy and move operations

Copy construction, copy assignment, move construction, and move assignment are all deleted. Transfer ownership by moving the enclosing `Handle<Queue>`.

### Capability queries

```cpp
[[nodiscard]] bool isGraphics() const;
[[nodiscard]] bool isCompute() const;
[[nodiscard]] bool isTransfer() const;
[[nodiscard]] bool isPresentSupported() const;
```

- `isGraphics()` — returns whether the queue family supports graphics operations.
- `isCompute()` — returns whether the queue family supports compute operations.
- `isTransfer()` — returns whether the queue family supports transfer operations.
- `isPresentSupported()` — returns whether the queue family supports presenting to the target surface.

## `renaru::makeVersion`

```cpp
uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
```

Packs major, minor, and patch components into the Vulkan version integer format using `VK_MAKE_VERSION`.

## `renaru::createInstance`

```cpp
std::expected<Handle<Instance>, Error> createInstance(std::string_view name, uint32_t version);
```

Creates a Vulkan instance with the supplied application name and version.

Example:

```cpp
#include <queue>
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

std::queue<renaru::AdapterPriority> adapterPriorities{};
adapterPriorities.emplace(&surface);
adapterPriorities.emplace(renaru::AdapterType::Discrete);
auto adapterResult = instance->requestAdapter(std::move(adapterPriorities));
if (!adapterResult) {
	return 1;
}
const auto adapter = std::move(adapterResult.value());

auto deviceResult = adapter->createDevice("Main Device");
if (!deviceResult) {
	return 1;
}
const auto device = std::move(deviceResult.value());

auto queuesResult = device->requestQueues({"Queue 1", "Queue 2"});
if (!queuesResult) {
	return 1;
}
const auto queues = std::move(queuesResult.value());
```

## API scope

This reference follows the module interface declarations in `renaru/modules/`. Update it whenever the public interface changes.
