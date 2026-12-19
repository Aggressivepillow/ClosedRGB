#include "Logger.h"
#include <iostream>

std::vector<std::string> LogBuffer::lines_;
std::mutex LogBuffer::mutex_;

void LogBuffer::Add(const std::string& level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string line = "[" + level + "] " + message;
    lines_.push_back(line);
    if (lines_.size() > 200) {
        lines_.erase(lines_.begin());
    }
    std::cout << line << std::endl;
}

std::vector<std::string> LogBuffer::GetRecent(int maxLines) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (static_cast<int>(lines_.size()) <= maxLines) return lines_;
    return std::vector<std::string>(lines_.end() - maxLines, lines_.end());
}

void LogBuffer::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.clear();
}
