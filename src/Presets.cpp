#include "Presets.h"
#include "Logger.h"
#include "Config.h"
#include "Platform.h"
#include <system_error>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

namespace {
fs::path PresetDir(const char* kind) {
    return fs::path(Platform::GetConfigDir()) / "presets" / kind;
}

std::string PresetPath(const char* kind, const std::string& name, const char* ext) {
    if (!Config::IsSafeName(name)) {
        LOG_WARN("Invalid preset name '" << name << "'");
        return "";
    }
    return (PresetDir(kind) / (name + ext)).string();
}

// Create the folder that will hold `path` so saving a first preset works.
bool EnsureParentDir(const std::string& path) {
    if (path.empty()) return false;
    std::error_code ec;
    fs::path parent = fs::path(path).parent_path();
    if (parent.empty()) return true;
    fs::create_directories(parent, ec);
    return fs::is_directory(parent, ec);
}

std::vector<std::string> ListStems(const fs::path& dir, const char* ext) {
    std::vector<std::string> names;
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec) return names;
    for (const auto& entry : it) {
        if (entry.path().extension() == ext) names.push_back(entry.path().stem().string());
    }
    return names;
}
}

std::string PresetManager::EffectPresetPath(const std::string& name) {
    return PresetPath("effects", name, ".epreset");
}

std::string PresetManager::ScreenPresetPath(const std::string& name) {
    return PresetPath("screens", name, ".spreset");
}

bool PresetManager::SaveEffectPreset(const std::string& path, const EffectPreset& preset) {
    if (!EnsureParentDir(path)) return false;
    std::ofstream file(path);
    if (!file) return false;
    file << preset.name << "\n"
         << preset.effect.name << "\n"
         << preset.effect.brightness << "\n"
         << preset.effect.hue << "\n"
         << preset.effect.saturation << "\n"
         << preset.effect.speed << "\n"
         << (preset.effect.reverse ? 1 : 0) << "\n"
         << static_cast<int>(preset.effect.color.r) << " "
         << static_cast<int>(preset.effect.color.g) << " "
         << static_cast<int>(preset.effect.color.b) << "\n";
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

    // The effect type is not stored; derive it from the name.
    EffectType type;
    if (EffectManager::TypeFromName(preset.effect.name, type)) {
        preset.effect.type = type;
        preset.effect.name = EffectManager::NameOf(type);
    } else {
        LOG_WARN("Unknown effect '" << preset.effect.name << "' in preset, using Static");
        preset.effect.type = EffectType::Static;
        preset.effect.name = "Static";
    }

    // Effect color was added later; older presets keep the default color.
    int r, g, b;
    if (file >> r >> g >> b && r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
        preset.effect.color = Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    }
    LOG_INFO("Loaded effect preset: " << preset.name);
    return true;
}

std::vector<std::string> PresetManager::ListEffectPresets() {
    return ListStems(PresetDir("effects"), ".epreset");
}

bool PresetManager::SaveScreenPreset(const std::string& path, const ScreenPreset& preset) {
    if (!EnsureParentDir(path)) return false;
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
    return ListStems(PresetDir("screens"), ".spreset");
}
