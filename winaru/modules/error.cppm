module;
#include <cstdint>

export module winaru:error;

namespace winaru {
	
	struct Error {
		enum class Code : uint32_t {
			None								= 0x00000000,
			WindowSystemInitializationFailed	= 0x00000001,
			WindowCreationFailed				= 0x00000002,
			Unknown								= 0x80000000,
		};

		Code code {};
	};
}