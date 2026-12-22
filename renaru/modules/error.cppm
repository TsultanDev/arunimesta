module;
#include <cstdint>

export module renaru:error;

export namespace renaru {
	struct Error {
		enum class Code : uint32_t{
			None								= 0x00000000,
			InstanceVersionEnumerationFailed	= 0x00000001,
			InstanceLoadFeaturesFailed			= 0x00000002,
			InstanceCreateFailed				= 0x00000003,
			SurfaceCreateFailed					= 0x00000004,
			MemoryAllocationFailed				= 0x00000005,
			AdapterRequestFailed				= 0x00000006,
			DeviceCreateFailed					= 0x00000007,
			DebugFunctionFailed					= 0x00000008,
			Unknown								= 0xFFFFFFFF,
		};
		Code code{};
	};
}
