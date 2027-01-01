module;
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

export module aru.core:base.Error;

export namespace aru::base {
    enum class ErrorCode : uint32_t {
        None               = 0,
        Unknown            = 1,
        InvalidArgument    = 2,
        OutOfRange         = 3,
        NotFound           = 4,
        AlreadyExists      = 5,
        OutOfMemory        = 6,
        InvalidHandle      = 7,
        InvalidState       = 8,
        NotSupported       = 9,
        PlatformFailure    = 10,
        LibraryLoadFailed  = 11,
        GraphicsFailure    = 12,
        SwapchainOutOfDate = 13,
        IoFailure          = 14
    };

    [[nodiscard]] std::string_view errorCodeName(ErrorCode code) noexcept;

    struct Error {
        ErrorCode              code{ErrorCode::Unknown};
        std::string            message{};
        std::optional<int64_t> native_code{std::nullopt};

        [[nodiscard]] static Error make(ErrorCode code, std::string message, std::optional<int64_t> native_code = std::nullopt);
        [[nodiscard]] std::string  format() const;
    };

    template <typename T>
    using Result = std::expected<T, Error>;

    [[nodiscard]] std::unexpected<Error> makeUnexpected(ErrorCode code, std::string message, std::optional<int64_t> native_code = std::nullopt);
}
