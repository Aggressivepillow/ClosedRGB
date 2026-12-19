#pragma once

#include "Color.h"
#include <string>
#include <vector>

// Simple effect descriptions. Real timing/update logic can be added later.
enum class EffectType {
    Static,
    Breathing,
    ColorCycle,
    Off
};

struct Effect {
    EffectType type = EffectType::Static;
    Color color{114, 140, 217};
    float speed = 1.0f;
    std::string name = "Static";

    static Effect StaticColor(Color c) {
        Effect e;
        e.type = EffectType::Static;
        e.color = c;
        e.name = "Static";
        return e;
    }
};

class EffectManager {
public:
    static std::vector<Effect> GetBuiltInEffects();
    static Effect GetDefault();
};
