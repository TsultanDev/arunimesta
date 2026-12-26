module;
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>

export module aru.core:base.Log;

export namespace aru::base {
    enum class LogLevel : uint32_t {
        Trace = 0,
        Debug = 1,
        Info  = 2,
        Warn  = 3,
        Error = 4,
        Off   = 5
    };

    [[nodiscard]] std::string_view logLevelName(LogLevel level) noexcept;
    void                           setLogLevel(LogLevel minLevel) noexcept;
    [[nodiscard]] LogLevel         getLogLevel() noexcept;
    void                           logMessage(LogLevel level, std::string_view category, std::string_view message);

    template <typename... Args>
    void log(LogLevel level, std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        const LogLevel minLevel = getLogLevel();
        if (minLevel == LogLevel::Off || level == LogLevel::Off || static_cast<uint32_t>(level) < static_cast<uint32_t>(minLevel)) {
            return;
        }
        logMessage(level, category, std::format(fmt, std::forward<Args>(args)...));
    }

    template <typename... Args>
    void logTrace(std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        log(LogLevel::Trace, category, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void logDebug(std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        log(LogLevel::Debug, category, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void logInfo(std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        log(LogLevel::Info, category, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void logWarn(std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        log(LogLevel::Warn, category, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void logError(std::string_view category, std::format_string<Args...> fmt, Args&&... args) {
        log(LogLevel::Error, category, fmt, std::forward<Args>(args)...);
    }
}
