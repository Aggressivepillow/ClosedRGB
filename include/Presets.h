#pragma once

#include "Effect.h"
#include "ScreenLayout.h"
#include <string>
#include <vector>
#include <set>

struct EffectPreset {
    std::string name;
    Effect effect;
};

struct ScreenPreset {
    std::string name;
    ScreenLayout layout;
    ScreenStyle style;
    std::set<Metric> metrics;
    std::string customText;
};

class PresetManager {
public:
    static bool SaveEffectPreset(const std::string& path, const EffectPreset& preset);
    static bool LoadEffectPreset(const std::string& path, EffectPreset& preset);
    static std::vector<std::string> ListEffectPresets();

    static bool SaveScreenPreset(const std::string& path, const ScreenPreset& preset);
    static bool LoadScreenPreset(const std::string& path, ScreenPreset& preset);
    static std::vector<std::string> ListScreenPresets();

    // Paths in the settings folder (presets/effects, presets/screens).
    // Return "" if the name is not a safe file name (see Config::IsSafeName).
    static std::string EffectPresetPath(const std::string& name);
    static std::string ScreenPresetPath(const std::string& name);
};
