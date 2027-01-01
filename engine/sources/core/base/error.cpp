module;
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

module aru.core;

import :base.Error;

namespace aru::base {
    std::string_view errorCodeName(ErrorCode code) noexcept {
        switch (code) {
            case ErrorCode::None:
                return "None";
            case ErrorCode::Unknown:
                return "Unknown";
            case ErrorCode::InvalidArgument:
                return "InvalidArgument";
            case ErrorCode::OutOfRange:
                return "OutOfRange";
            case ErrorCode::NotFound:
                return "NotFound";
            case ErrorCode::AlreadyExists:
                return "AlreadyExists";
            case ErrorCode::OutOfMemory:
                return "OutOfMemory";
            case ErrorCode::InvalidHandle:
                return "InvalidHandle";
            case ErrorCode::InvalidState:
                return "InvalidState";
            case ErrorCode::NotSupported:
                return "NotSupported";
            case ErrorCode::PlatformFailure:
                return "PlatformFailure";
            case ErrorCode::LibraryLoadFailed:
                return "LibraryLoadFailed";
            case ErrorCode::GraphicsFailure:
                return "GraphicsFailure";
            case ErrorCode::SwapchainOutOfDate:
                return "SwapchainOutOfDate";
            case ErrorCode::IoFailure:
                return "IoFailure";
            default:
                return "Unknown";
        }
    }

    Error Error::make(ErrorCode code, std::string message, std::optional<int64_t> native_code) {
        return Error{
            .code        = code,
            .message     = std::move(message),
            .native_code = native_code
        };
    }

    std::string Error::format() const {
        if (native_code.has_value()) {
            return std::format("[{}] {} (native={})", errorCodeName(code), message, *native_code);
        }
        return std::format("[{}] {}", errorCodeName(code), message);
    }

    std::unexpected<Error> makeUnexpected(ErrorCode code, std::string message, std::optional<int64_t> native_code) {
        return std::unexpected<Error>(Error::make(code, std::move(message), native_code));
    }
}
