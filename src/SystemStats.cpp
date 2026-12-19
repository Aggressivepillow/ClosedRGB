#include "SystemStats.h"
#include <chrono>

SystemStats StubSystemStatsProvider::GetStats() {
    // Simple animated fake data so the screen preview moves
    static auto start = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    float t = std::chrono::duration<float>(now - start).count();

    SystemStats s;
    s.cpuTempC = 45.0f + 8.0f * std::sin(t * 0.5f);
    s.cpuUsagePercent = 25.0f + 20.0f * std::sin(t * 0.3f);
    s.gpuTempC = 55.0f + 6.0f * std::sin(t * 0.4f);
    s.gpuUsagePercent = 30.0f + 25.0f * std::sin(t * 0.2f);
    s.liquidTempC = 32.0f + 2.0f * std::sin(t * 0.1f);
    s.pumpRpm = 1800 + static_cast<int>(200 * std::sin(t * 0.15f));
    s.cpuName = "Ryzen";
    s.gpuName = "GPU";
    return s;
}
