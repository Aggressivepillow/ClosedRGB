#pragma once

#include <string>
#include <cstdint>

struct SystemStats {
    // CPU
    float cpuTempC = 0.0f;
    float cpuUsagePercent = 0.0f;
    float cpuClockMHz = 0.0f;
    std::string cpuName = "CPU";

    // GPU
    float gpuTempC = 0.0f;
    float gpuUsagePercent = 0.0f;
    float gpuClockMHz = 0.0f;
    std::string gpuName = "GPU";

    // RAM
    float ramUsagePercent = 0.0f;
    float ramTempC = 0.0f;
    float ramClockMHz = 0.0f;
    int ramUsedMB = 0;
    int ramTotalMB = 0;

    // Other
    float liquidTempC = 0.0f;
    int pumpRpm = 0;
    float fps = 0.0f;
};

class SystemStatsProvider {
public:
    virtual ~SystemStatsProvider() = default;
    virtual SystemStats GetStats() = 0;
};

class StubSystemStatsProvider : public SystemStatsProvider {
public:
    SystemStats GetStats() override;
};
