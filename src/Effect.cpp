#include "Effect.h"
#include <cctype>

std::vector<Effect> EffectManager::GetBuiltInEffects() {
    return {
        Effect::StaticColor(Color(114, 140, 217)),
        {EffectType::Breathing, Color(255, 255, 255), 1.0f, 1.0f, 0.0f, 1.0f, false, "Breathing"},
        {EffectType::ColorCycle, Color(255, 0, 0), 0.5f, 1.0f, 0.0f, 1.0f, false, "Color Cycle"},
        {EffectType::Starlight, Color(255, 255, 255), 1.5f, 1.0f, 0.0f, 1.0f, false, "Starlight"},
        {EffectType::Raindrops, Color(100, 180, 255), 1.2f, 1.0f, 0.0f, 1.0f, false, "Raindrops"},
        {EffectType::Wave, Color(114, 140, 217), 0.8f, 1.0f, 0.0f, 1.0f, false, "Wave"},
        {EffectType::Spectrum, Color(255, 255, 255), 0.6f, 1.0f, 0.0f, 1.0f, false, "Spectrum"},
        {EffectType::Off, Color(0, 0, 0), 0.0f, 0.0f, 0.0f, 0.0f, false, "Off"}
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
        EffectType::Spectrum, EffectType::Off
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
