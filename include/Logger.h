#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <sstream>
#include <iostream>

class LogBuffer {
public:
    static void Add(const std::string& level, const std::string& message);
    static std::vector<std::string> GetRecent(int maxLines = 50);
    static void Clear();

private:
    static std::vector<std::string> lines_;
    static std::mutex mutex_;
};

#define LOG_INFO(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    LogBuffer::Add("INFO", oss.str()); \
    std::cout << "[INFO] " << oss.str() << std::endl; \
} while(0)

#define LOG_WARN(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    LogBuffer::Add("WARN", oss.str()); \
    std::cout << "[WARN] " << oss.str() << std::endl; \
} while(0)

#define LOG_ERROR(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    LogBuffer::Add("ERROR", oss.str()); \
    std::cerr << "[ERROR] " << oss.str() << std::endl; \
} while(0)

#define LOG_DEBUG(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    LogBuffer::Add("DEBUG", oss.str()); \
    std::cout << "[DEBUG] " << oss.str() << std::endl; \
} while(0)
