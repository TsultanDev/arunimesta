module;
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <print>
#include <string_view>

module aru.core;

import :base.Log;

namespace aru::base {
    namespace {
#if defined(ARU_DEBUG) && ARU_DEBUG
        std::atomic<LogLevel> gMinLogLevel{LogLevel::Trace};
#else
        std::atomic<LogLevel> gMinLogLevel{LogLevel::Info};
#endif
    }

    std::string_view logLevelName(LogLevel level) noexcept {
        switch (level) {
            case LogLevel::Trace:
                return "TRACE";
            case LogLevel::Debug:
                return "DEBUG";
            case LogLevel::Info:
                return "INFO";
            case LogLevel::Warn:
                return "WARN";
            case LogLevel::Error:
                return "ERROR";
            case LogLevel::Off:
                return "OFF";
            default:
                return "UNKNOWN";
        }
    }

    void setLogLevel(LogLevel minLevel) noexcept {
        gMinLogLevel.store(minLevel, std::memory_order_relaxed);
    }

    LogLevel getLogLevel() noexcept {
        return gMinLogLevel.load(std::memory_order_relaxed);
    }

    void logMessage(LogLevel level, std::string_view category, std::string_view message) {
        const LogLevel minLevel = getLogLevel();
        if (minLevel == LogLevel::Off || level == LogLevel::Off || static_cast<uint32_t>(level) < static_cast<uint32_t>(minLevel)) {
            return;
        }

        FILE* stream = (level == LogLevel::Warn || level == LogLevel::Error) ? stderr : stdout;
        std::println(stream, "[{}] [{}] {}", logLevelName(level), category, message);
    }
}
