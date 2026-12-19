#pragma once

#include <string>
#include <cstdint>

// Lightweight system statistics provider.
// Real implementation can use LibreHardwareMonitor, PDH, or similar later.
struct SystemStats {
    float cpuTempC = 0.0f;
    float cpuUsagePercent = 0.0f;
    float gpuTempC = 0.0f;
    float gpuUsagePercent = 0.0f;
    float liquidTempC = 0.0f;
    int pumpRpm = 0;
    std::string cpuName = "CPU";
    std::string gpuName = "GPU";
};

class SystemStatsProvider {
public:
    virtual ~SystemStatsProvider() = default;
    virtual SystemStats GetStats() = 0;
};

// Stub that returns fake but plausible numbers for testing the screen.
class StubSystemStatsProvider : public SystemStatsProvider {
public:
    SystemStats GetStats() override;
};
