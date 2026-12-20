#include "Effect.h"
#include <cmath>
#include <cctype>

std::vector<Effect> EffectManager::GetBuiltInEffects() {
    return {
        Effect::StaticColor(Color(114, 140, 217)),
        {EffectType::Breathing, Color(255, 255, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Breathing", {}},
        {EffectType::ColorCycle, Color(255, 0, 0), 0.5f, 1.0f, 0.0f, 1.0f, false, "Color Cycle", {}},
        {EffectType::Starlight, Color(255, 255, 255), 1.5f, 1.0f, 0.0f, 1.0f, false, "Starlight", {}},
        {EffectType::Raindrops, Color(100, 180, 255), 1.2f, 1.0f, 0.0f, 1.0f, false, "Raindrops", {}},
        {EffectType::Wave, Color(114, 140, 217), 0.8f, 1.0f, 0.0f, 1.0f, false, "Wave", {}},
        {EffectType::Spectrum, Color(255, 255, 255), 0.6f, 1.0f, 0.0f, 1.0f, false, "Spectrum", {}},
        {EffectType::Off, Color(0, 0, 0), 0.0f, 0.0f, 0.0f, 0.0f, false, "Off", {}},
        {EffectType::ColorFade, Color(255, 255, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Color Fade",
         {Color(255, 255, 255), Color(128, 0, 255), Color(64, 224, 208)}},
        {EffectType::Pattern, Color(128, 0, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Pattern",
         {Color(128, 0, 255), Color(255, 255, 255), Color(64, 224, 208)}},
        {EffectType::Spin, Color(128, 0, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Spin",
         {Color(128, 0, 255), Color(255, 255, 255), Color(64, 224, 208)}},
        // Matches the cooler screen: cyan, hot pink, purple.
        {EffectType::Glitch, Color(0, 240, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Glitch",
         {Color(0, 240, 255), Color(255, 43, 214), Color(128, 0, 255)}},
        // Owner's pump: solid white that glitches to purple and cyan.
        {EffectType::SolidGlitch, Color(255, 255, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Solid Glitch",
         {Color(255, 255, 255), Color(128, 0, 255), Color(0, 240, 255)}}
    };
}

Effect EffectManager::GetDefault() {
    return Effect::StaticColor(Color(114, 140, 217));
}

Effect EffectManager::Create(EffectType type, Color color, float speed, float brightness,
                             float hue, float saturation, bool reverse) {
    Effect e;
    e.type = type;
    e.color = color;
    e.speed = speed;
    e.brightness = brightness;
    e.hue = hue;
    e.saturation = saturation;
    e.reverse = reverse;
    e.name = NameOf(type);
    return e;
}

std::string EffectManager::NameOf(EffectType type) {
    switch (type) {
        case EffectType::Static: return "Static";
        case EffectType::Breathing: return "Breathing";
        case EffectType::ColorCycle: return "Color Cycle";
        case EffectType::Starlight: return "Starlight";
        case EffectType::Raindrops: return "Raindrops";
        case EffectType::Wave: return "Wave";
        case EffectType::Spectrum: return "Spectrum";
        case EffectType::Off: return "Off";
        case EffectType::ColorFade: return "Color Fade";
        case EffectType::Pattern: return "Pattern";
        case EffectType::Spin: return "Spin";
        case EffectType::Glitch: return "Glitch";
        case EffectType::SolidGlitch: return "Solid Glitch";
    }
    return "Static";
}

static bool EqualsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool EffectManager::TypeFromName(const std::string& name, EffectType& out) {
    static const EffectType all[] = {
        EffectType::Static, EffectType::Breathing, EffectType::ColorCycle,
        EffectType::Starlight, EffectType::Raindrops, EffectType::Wave,
        EffectType::Spectrum, EffectType::Off, EffectType::ColorFade,
        EffectType::Pattern, EffectType::Spin, EffectType::Glitch, EffectType::SolidGlitch
    };
    for (EffectType t : all) {
        if (EqualsIgnoreCase(name, NameOf(t))) {
            out = t;
            return true;
        }
    }
    return false;
}

bool EffectManager::FindBuiltIn(const std::string& name, Effect& out) {
    for (const auto& e : GetBuiltInEffects()) {
        if (EqualsIgnoreCase(name, e.name)) {
            out = e;
            return true;
        }
    }
    return false;
}

Color EffectManager::PaletteAt(const std::vector<Color>& palette, float phase) {
    if (palette.empty()) return Color(0, 0, 0);
    if (palette.size() == 1) return palette[0];
    phase = std::fmod(phase, 1.0f);
    if (phase < 0) phase += 1.0f;
    const float seg = phase * static_cast<float>(palette.size());
    size_t i = static_cast<size_t>(seg);
    if (i >= palette.size()) i = palette.size() - 1;
    const float f = seg - static_cast<float>(i);
    const float k = 0.5f - 0.5f * std::cos(f * 3.14159265f);  // ease in and out
    const Color& a = palette[i];
    const Color& b = palette[(i + 1) % palette.size()];
    auto mix = [k](uint8_t x, uint8_t y) {
        const long v = std::lround(x + (static_cast<float>(y) - x) * k);
        return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
    };
    return Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b));
}
