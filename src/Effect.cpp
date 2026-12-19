#include "Effect.h"

std::vector<Effect> EffectManager::GetBuiltInEffects() {
    return {
        Effect::StaticColor(Color(114, 140, 217)),
        {EffectType::Breathing, Color(255, 255, 255), 1.0f, "Breathing"},
        {EffectType::ColorCycle, Color(255, 0, 0), 0.5f, "Color Cycle"},
        {EffectType::Starlight, Color(255, 255, 255), 1.5f, "Starlight"},
        {EffectType::Raindrops, Color(100, 180, 255), 1.2f, "Raindrops"},
        {EffectType::Wave, Color(114, 140, 217), 0.8f, "Wave"},
        {EffectType::Spectrum, Color(255, 255, 255), 0.6f, "Spectrum"},
        {EffectType::Off, Color(0, 0, 0), 0.0f, "Off"}
    };
}

Effect EffectManager::GetDefault() {
    return Effect::StaticColor(Color(114, 140, 217));
}

Effect EffectManager::Create(EffectType type, Color color, float speed) {
    Effect e;
    e.type = type;
    e.color = color;
    e.speed = speed;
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
