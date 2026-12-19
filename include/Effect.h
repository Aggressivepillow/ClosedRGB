#pragma once

#include "Color.h"
#include <string>
#include <vector>

enum class EffectType {
    Static,
    Breathing,
    ColorCycle,
    Starlight,
    Raindrops,
    Wave,
    Spectrum,
    Off
};

struct Effect {
    EffectType type = EffectType::Static;
    Color color{114, 140, 217};
    float speed = 1.0f;
    float brightness = 1.0f;   // 0.0 – 1.0
    float hue = 0.0f;          // 0.0 – 1.0 (shift)
    float saturation = 1.0f;   // 0.0 – 1.0
    bool reverse = false;      // reverse animation direction
    std::string name = "Static";

    static Effect StaticColor(Color c) {
        Effect e;
        e.type = EffectType::Static;
        e.color = c;
        e.name = "Static";
        e.speed = 1.0f;
        e.brightness = 1.0f;
        e.hue = 0.0f;
        e.saturation = 1.0f;
        e.reverse = false;
        return e;
    }
};

class EffectManager {
public:
    static std::vector<Effect> GetBuiltInEffects();
    static Effect GetDefault();
    static Effect Create(EffectType type, Color color = Color(114, 140, 217),
                         float speed = 1.0f, float brightness = 1.0f,
                         float hue = 0.0f, float saturation = 1.0f, bool reverse = false);
};
