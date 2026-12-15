# renaru API Reference

`renaru` is the project's Vulkan instance bootstrap module. Its facade (`renaru/modules/lib.cppm`) re-exports the `renaru:error` and `renaru:instance` partitions. The current public API provides error reporting, Vulkan version packing, and instance creation. It does not yet expose physical-device, surface, or device-management APIs.

## `renaru::Error`

An error value returned by instance setup operations.

### `Error::Code`

A scoped `uint32_t` enum describing the failure:

| Value | Numeric value | Meaning |
| --- | ---: | --- |
| `None` | `0x00000000` | No error; default value of `Error::code`. |
| `InstanceVersionEnumerationFailed` | `0x00000001` | Vulkan reported no usable instance version. |
| `InstanceLoadFeaturesFailed` | `0x00000002` | Vulkan loader, extension, or layer enumeration was unavailable or failed. |
| `InstanceCreateFailed` | `0x00000003` | Vulkan instance creation or debug-messenger creation failed. |
| `Unknown` | `0xFFFFFFFF` | Reserved unknown error; not currently returned by the implementation. |

### `Error::code`

The `Code` value describing the error. It is value-initialized to `Code::None`.

## `renaru::Instance`

A move-only owner of a `vk::Instance` and, when created, its debug-utils messenger. The destructor destroys the messenger before destroying the Vulkan instance. Copy construction and copy assignment are disabled.

### Data members

These members are private implementation details:

| Member | Type | Purpose |
| --- | --- | --- |
| `dispatcher_` | `vk::detail::DispatchLoaderDynamic` | Vulkan-Hpp function dispatcher used for instance-level calls and cleanup. |
| `instance_` | `vk::Instance` | Owned Vulkan instance. |
| `debugMessenger_` | `vk::DebugUtilsMessengerEXT` | Owned debug messenger when debug support was enabled and requested by the build. |

### `Instance(vk::Instance, vk::DebugUtilsMessengerEXT, vk::detail::DispatchLoaderDynamic)`

Initializes the owner from Vulkan handles and their dispatcher. The factory uses this constructor after successful creation.

### `~Instance() noexcept`

Destroys the debug messenger if present, then destroys the Vulkan instance if present.

### `Instance(const Instance&) = delete`

Copy construction is disabled to prevent duplicate ownership of Vulkan handles.

### `Instance& operator=(const Instance&) = delete`

Copy assignment is disabled for the same ownership reason.

### `Instance(Instance&& other) noexcept`

Transfers the dispatcher, instance, and debug messenger from `other`. The moved-from object no longer owns those handles.

### `Instance& operator=(Instance&& other) noexcept`

Destroys this object's currently owned messenger and instance, then takes ownership from `other`. Self-assignment has no effect.

## `renaru::ResultInstance`

Alias for `std::expected<Instance, Error>`. A successful result contains the owning instance; a failed result contains an `Error`.

## `renaru::makeVersion`

```cpp
uint32_t makeVersion(uint32_t major, uint32_t minor, uint32_t patch);
```

Packs major, minor, and patch components into the Vulkan version integer format using `VK_MAKE_VERSION`. The `version` argument to `createInstance` is the application version supplied to Vulkan's `VkApplicationInfo`; it is not the requested Vulkan API version. For example:

```cpp
auto applicationVersion = renaru::makeVersion(0, 1, 0);
```

## `renaru::createInstance`

```cpp
ResultInstance createInstance(std::string_view name, uint32_t version);
```

Loads Vulkan dynamically, queries the loader version and available instance extensions/layers, and attempts to create a Vulkan instance using the supplied application name and version. Available Win32-surface, surface, and debug-utils extensions are enabled. In Debug builds, the implementation also attempts to enable the Khronos validation layer when it is available and creates a debug messenger when debug-utils is available.

Returns `InstanceVersionEnumerationFailed` if the enumerated version is zero; `InstanceLoadFeaturesFailed` if the loader entry point or feature enumeration fails; or `InstanceCreateFailed` if instance or debug-messenger creation fails. The current implementation also asserts that `name` is non-empty and `version` is non-zero in assertion-enabled builds.

Example:

```cpp
import renaru;

const auto applicationVersion = renaru::makeVersion(0, 1, 0);
auto result = renaru::createInstance("My Application", applicationVersion);
if (!result) {
	// Handle result.error().code.
	return 1;
}
```

## API scope

This reference follows the declarations in `renaru/modules/` and implementation in `renaru/sources/instance.cpp`. Update it whenever the public interface or behavior changes.
