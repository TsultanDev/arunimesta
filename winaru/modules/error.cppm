module;
#include <cstdint>

export module winaru:error;

export namespace winaru {
	struct Error {
		enum class Code : uint32_t {
			None								= 0x00000000,
			WindowSystemInitializationFailed	= 0x00000001,
			WindowCreationFailed				= 0x00000002,
			MemoryAllocationFailed				= 0x00000003,
			Unknown								= 0xFFFFFFFF,
		};

		Code code {};
	};
}
