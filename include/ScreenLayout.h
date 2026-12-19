#pragma once

#include "SystemStats.h"
#include <vector>
#include <cstdint>
#include <string>

enum class ScreenLayout {
    Stats,
    Clock,
    Minimal,
    Bars,
    Waveform,
    CustomText
};

class ScreenLayoutManager {
public:
    static std::vector<ScreenLayout> GetAvailable();
    static std::string GetName(ScreenLayout layout);
    static std::vector<uint8_t> Render(ScreenLayout layout, const SystemStats& stats,
                                       const std::string& customText = "");
};
