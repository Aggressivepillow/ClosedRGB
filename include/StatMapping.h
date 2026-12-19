#pragma once

#include "Color.h"
#include "SystemStats.h"

enum class StatSource {
    CpuTemp,
    GpuTemp,
    CpuUsage,
    GpuUsage,
    Fps,
    RamUsage
};

class StatColorMapper {
public:
    void SetSource(StatSource source);
    void SetRange(float minVal, float maxVal);
    Color Map(const SystemStats& stats) const;

private:
    StatSource source_ = StatSource::CpuTemp;
    float minVal_ = 30.0f;
    float maxVal_ = 90.0f;
};
