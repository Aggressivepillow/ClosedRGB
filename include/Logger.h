#pragma once

#include <iostream>
#include <string>

// Minimal logging. Can be replaced later with a real logger if needed.
#define LOG_INFO(msg)  std::cout << "[INFO] "  << msg << std::endl
#define LOG_WARN(msg)  std::cout << "[WARN] "  << msg << std::endl
#define LOG_ERROR(msg) std::cerr << "[ERROR] " << msg << std::endl
#define LOG_DEBUG(msg) std::cout << "[DEBUG] " << msg << std::endl
