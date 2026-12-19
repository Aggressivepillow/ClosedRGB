#pragma once

#include "SystemStats.h"
#include "FontLoader.h"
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
    CustomMix,
    Gauges,
    Dials,
    ROGGrid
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
    Tall,
    FreeFontMode
};

enum class GaugeStyle {
    Arc,
    Circle,
    Bar,
    Radial,
    Needle
};

enum class ROGVariant {
    Classic,
    Minimal,
    Neon,
    DarkGrid,
    Soft,
    Cyberpunk,
    NightCity,
    Glitch
};

struct ScreenStyle {
    float fontScale = 1.0f;
    FontStyle font = FontStyle::Block;
    FreeFont freeFont = FreeFont::Roboto;
    GaugeStyle gauge = GaugeStyle::Arc;
    ROGVariant rogVariant = ROGVariant::Classic;
    std::string logoText = "ROG";
    uint8_t bgR = 8;
    uint8_t bgG = 8;
    uint8_t bgB = 16;
};

class ScreenLayoutManager {
public:
    static std::vector<ScreenLayout> GetAvailable();
    static std::string GetName(ScreenLayout layout);
    static std::string GetMetricName(Metric m);
    static std::string GetFontName(FontStyle font);
    static std::vector<FontStyle> GetFonts();
    static std::vector<GaugeStyle> GetGauges();
    static std::string GetGaugeName(GaugeStyle g);
    static std::vector<ROGVariant> GetROGVariants();
    static std::string GetROGVariantName(ROGVariant v);
    static std::vector<uint8_t> Render(ScreenLayout layout, const SystemStats& stats,
                                       const std::string& customText = "",
                                       const std::set<Metric>& selected = {},
                                       const ScreenStyle& style = {});
};
