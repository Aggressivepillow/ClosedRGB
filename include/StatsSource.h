#pragma once

#include "SystemStats.h"
#include <memory>

// Interface for a real system stats source.
// Implementations can use LibreHardwareMonitor, PDH, or other libraries later.
class RealStatsSource : public SystemStatsProvider {
public:
    SystemStats GetStats() override;

    // Optional: set custom names
    void SetCpuName(const std::string& name) { cpuName_ = name; }
    void SetGpuName(const std::string& name) { gpuName_ = name; }

private:
    std::string cpuName_ = "CPU";
    std::string gpuName_ = "GPU";
};
