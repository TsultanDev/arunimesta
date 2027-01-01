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
        auto g_min_log_level = std::atomic<LogLevel>{LogLevel::Trace};
#else
        auto g_min_log_level = std::atomic<LogLevel>{LogLevel::Info};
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

    void setLogLevel(LogLevel min_level) noexcept {
        g_min_log_level.store(min_level, std::memory_order_relaxed);
    }

    LogLevel getLogLevel() noexcept {
        return g_min_log_level.load(std::memory_order_relaxed);
    }

    void logMessage(LogLevel level, std::string_view category, std::string_view message) {
        const auto min_level = getLogLevel();
        if (min_level == LogLevel::Off || level == LogLevel::Off || static_cast<uint32_t>(level) < static_cast<uint32_t>(min_level)) {
            return;
        }

        auto* stream = (level == LogLevel::Warn || level == LogLevel::Error) ? stderr : stdout;
        std::println(stream, "[{}] [{}] {}", logLevelName(level), category, message);
    }
}
