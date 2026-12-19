#include "StatsSource.h"
#include "Logger.h"

SystemStats RealStatsSource::GetStats() {
    // Placeholder. Replace with real sensor reads (LibreHardwareMonitor, PDH, etc.).
    SystemStats s;
    s.cpuName = cpuName_;
    s.gpuName = gpuName_;
    s.cpuTempC = 0.0f;
    s.gpuTempC = 0.0f;
    s.liquidTempC = 0.0f;
    s.cpuUsagePercent = 0.0f;
    s.gpuUsagePercent = 0.0f;
    s.pumpRpm = 0;
    LOG_WARN("RealStatsSource not implemented yet — returning zeros");
    return s;
}
