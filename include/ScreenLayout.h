#pragma once

#include "SystemStats.h"
#include <vector>
#include <cstdint>
#include <string>
#include <set>

enum class ScreenLayout {
    Stats,
    Clock,
    Minimal,
    Bars,
    Waveform,
    CustomText,
    CustomMix
};

enum class Metric {
    CpuTemp,
    CpuUsage,
    CpuClock,
    GpuTemp,
    GpuUsage,
    GpuClock,
    RamUsage,
    RamTemp,
    RamClock,
    LiquidTemp,
    PumpRpm,
    Fps
};

enum class FontStyle {
    Block,
    Thin,
    Bold,
    Pixel,
    Wide,
    Tall
};

struct ScreenStyle {
    float fontScale = 1.0f;   // 0.5 – 2.0
    FontStyle font = FontStyle::Block;
};

class ScreenLayoutManager {
public:
    static std::vector<ScreenLayout> GetAvailable();
    static std::string GetName(ScreenLayout layout);
    static std::string GetMetricName(Metric m);
    static std::string GetFontName(FontStyle font);
    static std::vector<FontStyle> GetFonts();
    static std::vector<uint8_t> Render(ScreenLayout layout, const SystemStats& stats,
                                       const std::string& customText = "",
                                       const std::set<Metric>& selected = {},
                                       const ScreenStyle& style = {});
};
