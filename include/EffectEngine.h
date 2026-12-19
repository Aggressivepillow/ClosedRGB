#pragma once

#include "Effect.h"
#include "Color.h"
#include <chrono>

// Lightweight effect engine that can advance time and produce a color.
// Devices can call Update() periodically.
class EffectEngine {
public:
    EffectEngine();

    void SetEffect(const Effect& effect);
    Color Update();

    float GetElapsed() const;

private:
    Effect current_;
    std::chrono::steady_clock::time_point start_;
};
