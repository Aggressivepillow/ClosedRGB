#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <sstream>

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3 };

// Thread-safe ring buffer of recent log lines (shown in the GUI log viewer).
// Add() also prints each line once: errors to stderr, everything else to stdout.
class LogBuffer {
public:
    static void Add(LogLevel level, const std::string& message);
    static std::vector<std::string> GetRecent(int maxLines = 50);
    static void Clear();

    // Lines below this level are dropped. Default: Info (Debug is hidden,
    // because devices log every effect tick at Debug level).
    static void SetMinLevel(LogLevel level);
    static bool IsEnabled(LogLevel level);

private:
    static std::vector<std::string> lines_;
    static std::mutex mutex_;
    static LogLevel minLevel_;
};

#define CLOSEDRGB_LOG(level, msg) do { \
    if (LogBuffer::IsEnabled(level)) { \
        std::ostringstream closedrgb_log_oss_; \
        closedrgb_log_oss_ << msg; \
        LogBuffer::Add(level, closedrgb_log_oss_.str()); \
    } \
} while (0)

#define LOG_DEBUG(msg) CLOSEDRGB_LOG(LogLevel::Debug, msg)
#define LOG_INFO(msg)  CLOSEDRGB_LOG(LogLevel::Info, msg)
#define LOG_WARN(msg)  CLOSEDRGB_LOG(LogLevel::Warn, msg)
#define LOG_ERROR(msg) CLOSEDRGB_LOG(LogLevel::Error, msg)
