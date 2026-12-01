module;

#include <cstdint>
#include <string>
#include <Windows.h>

export module winaru:error;

export namespace winaru {
    struct Error
    {
        enum class Code : std::uint32_t
        {
            eNone                                   = 0x00000000,
            eSystemInitializeFailed                 = 0x00000001,
            eMaxEnum                                = 0xFFFFFFFF,
        };
        Code        code        = Code::eNone   ;
        std::string message     = {}            ;
    };
}
