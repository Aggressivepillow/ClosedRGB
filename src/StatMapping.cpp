#include "StatMapping.h"
#include <algorithm>

void StatColorMapper::SetSource(StatSource source) {
    source_ = source;
}

void StatColorMapper::SetRange(float minVal, float maxVal) {
    minVal_ = minVal;
    maxVal_ = maxVal;
}

Color StatColorMapper::Map(const SystemStats& stats) const {
    float value = 0.0f;
    switch (source_) {
        case StatSource::CpuTemp: value = stats.cpuTempC; break;
        case StatSource::GpuTemp: value = stats.gpuTempC; break;
        case StatSource::CpuUsage: value = stats.cpuUsagePercent; break;
        case StatSource::GpuUsage: value = stats.gpuUsagePercent; break;
        case StatSource::Fps: value = stats.fps; break;
        case StatSource::RamUsage: value = stats.ramUsagePercent; break;
    }

    float t = (value - minVal_) / (maxVal_ - minVal_);
    t = std::max(0.0f, std::min(1.0f, t));

    // Cool (blue) -> Warm (red)
    uint8_t r = static_cast<uint8_t>(t * 255);
    uint8_t b = static_cast<uint8_t>((1.0f - t) * 255);
    uint8_t g = static_cast<uint8_t>(80);

    return Color(r, g, b);
}
