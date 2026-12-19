#include "Effect.h"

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
    switch (type) {
        case EffectType::Static: e.name = "Static"; break;
        case EffectType::Breathing: e.name = "Breathing"; break;
        case EffectType::ColorCycle: e.name = "Color Cycle"; break;
        case EffectType::Starlight: e.name = "Starlight"; break;
        case EffectType::Raindrops: e.name = "Raindrops"; break;
        case EffectType::Wave: e.name = "Wave"; break;
        case EffectType::Spectrum: e.name = "Spectrum"; break;
        case EffectType::Off: e.name = "Off"; break;
    }
    return e;
}
