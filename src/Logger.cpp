#include "Logger.h"
#include <iostream>

std::vector<std::string> LogBuffer::lines_;
std::mutex LogBuffer::mutex_;
LogLevel LogBuffer::minLevel_ = LogLevel::Info;

namespace {
const char* LevelName(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}
constexpr size_t kMaxLines = 200;
}

void LogBuffer::Add(LogLevel level, const std::string& message) {
    std::string line = std::string("[") + LevelName(level) + "] " + message;
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.push_back(line);
    if (lines_.size() > kMaxLines) {
        lines_.erase(lines_.begin());
    }
    // Flush every line so nothing is lost if the process is killed.
    (level == LogLevel::Error ? std::cerr : std::cout) << line << std::endl;
}

std::vector<std::string> LogBuffer::GetRecent(int maxLines) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (maxLines <= 0) return {};
    if (static_cast<int>(lines_.size()) <= maxLines) return lines_;
    return std::vector<std::string>(lines_.end() - maxLines, lines_.end());
}

void LogBuffer::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.clear();
}

void LogBuffer::SetMinLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    minLevel_ = level;
}

bool LogBuffer::IsEnabled(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    return level >= minLevel_;
}
