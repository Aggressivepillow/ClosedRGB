#include "SystemStats.h"
#include <chrono>
#include <cmath>

SystemStats StubSystemStatsProvider::GetStats() {
    static auto start = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    float t = std::chrono::duration<float>(now - start).count();

    SystemStats s;
    s.cpuTempC = 45.0f + 8.0f * std::sin(t * 0.5f);
    s.cpuUsagePercent = 25.0f + 20.0f * std::sin(t * 0.3f);
    s.cpuClockMHz = 4200.0f + 200.0f * std::sin(t * 0.2f);
    s.cpuName = "Ryzen";

    s.gpuTempC = 55.0f + 6.0f * std::sin(t * 0.4f);
    s.gpuUsagePercent = 30.0f + 25.0f * std::sin(t * 0.2f);
    s.gpuClockMHz = 2400.0f + 150.0f * std::sin(t * 0.15f);
    s.gpuName = "GPU";

    s.ramUsagePercent = 40.0f + 10.0f * std::sin(t * 0.1f);
    s.ramTempC = 38.0f + 3.0f * std::sin(t * 0.08f);
    s.ramClockMHz = 5600.0f;
    s.ramUsedMB = 12000 + static_cast<int>(2000 * std::sin(t * 0.05f));
    s.ramTotalMB = 32768;

    s.liquidTempC = 32.0f + 2.0f * std::sin(t * 0.1f);
    s.pumpRpm = 1800 + static_cast<int>(200 * std::sin(t * 0.15f));
    s.fps = 120.0f + 30.0f * std::sin(t * 0.25f);

    return s;
}
