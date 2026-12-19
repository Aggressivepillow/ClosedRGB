#include "Effect.h"

std::vector<Effect> EffectManager::GetBuiltInEffects() {
    return {
        Effect::StaticColor(Color(114, 140, 217)),
        {EffectType::Breathing, Color(255, 255, 255), 1.0f, "Breathing"},
        {EffectType::ColorCycle, Color(255, 0, 0), 0.5f, "Color Cycle"},
        {EffectType::Off, Color(0, 0, 0), 0.0f, "Off"}
    };
}

Effect EffectManager::GetDefault() {
    return Effect::StaticColor(Color(114, 140, 217));
}
