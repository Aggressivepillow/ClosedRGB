#include "Presets.h"
#include "Logger.h"
#include <fstream>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

bool PresetManager::SaveEffectPreset(const std::string& path, const EffectPreset& preset) {
    std::ofstream file(path);
    if (!file) return false;
    file << preset.name << "\n"
         << preset.effect.name << "\n"
         << preset.effect.brightness << "\n"
         << preset.effect.hue << "\n"
         << preset.effect.saturation << "\n"
         << preset.effect.speed << "\n"
         << (preset.effect.reverse ? 1 : 0) << "\n";
    LOG_INFO("Saved effect preset: " << preset.name);
    return true;
}

bool PresetManager::LoadEffectPreset(const std::string& path, EffectPreset& preset) {
    std::ifstream file(path);
    if (!file) return false;
    std::getline(file, preset.name);
    std::getline(file, preset.effect.name);
    file >> preset.effect.brightness >> preset.effect.hue >> preset.effect.saturation
         >> preset.effect.speed;
    int rev = 0;
    file >> rev;
    preset.effect.reverse = (rev != 0);
    LOG_INFO("Loaded effect preset: " << preset.name);
    return true;
}

std::vector<std::string> PresetManager::ListEffectPresets() {
    std::vector<std::string> names;
    if (!fs::exists("presets/effects")) return names;
    for (const auto& entry : fs::directory_iterator("presets/effects")) {
        if (entry.path().extension() == ".epreset") {
            names.push_back(entry.path().stem().string());
        }
    }
    return names;
}

bool PresetManager::SaveScreenPreset(const std::string& path, const ScreenPreset& preset) {
    std::ofstream file(path);
    if (!file) return false;
    file << preset.name << "\n"
         << static_cast<int>(preset.layout) << "\n"
         << preset.style.fontScale << "\n"
         << static_cast<int>(preset.style.font) << "\n"
         << static_cast<int>(preset.style.gauge) << "\n"
         << preset.customText << "\n";
    for (Metric m : preset.metrics) {
        file << static_cast<int>(m) << " ";
    }
    file << "\n";
    LOG_INFO("Saved screen preset: " << preset.name);
    return true;
}

bool PresetManager::LoadScreenPreset(const std::string& path, ScreenPreset& preset) {
    std::ifstream file(path);
    if (!file) return false;
    std::getline(file, preset.name);
    int layout = 0, font = 0, gauge = 0;
    file >> layout >> preset.style.fontScale >> font >> gauge;
    preset.layout = static_cast<ScreenLayout>(layout);
    preset.style.font = static_cast<FontStyle>(font);
    preset.style.gauge = static_cast<GaugeStyle>(gauge);
    std::getline(file, preset.customText); // consume newline
    std::getline(file, preset.customText);
    preset.metrics.clear();
    int m;
    while (file >> m) {
        preset.metrics.insert(static_cast<Metric>(m));
    }
    LOG_INFO("Loaded screen preset: " << preset.name);
    return true;
}

std::vector<std::string> PresetManager::ListScreenPresets() {
    std::vector<std::string> names;
    if (!fs::exists("presets/screens")) return names;
    for (const auto& entry : fs::directory_iterator("presets/screens")) {
        if (entry.path().extension() == ".spreset") {
            names.push_back(entry.path().stem().string());
        }
    }
    return names;
}
