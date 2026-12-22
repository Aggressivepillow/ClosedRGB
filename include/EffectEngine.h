#pragma once

#include "Effect.h"
#include "Color.h"
#include <chrono>
#include <vector>

// Lightweight effect engine that can advance time and produce a color.
// Devices can call Update() periodically.
class EffectEngine {
public:
    EffectEngine();

    void SetEffect(const Effect& effect);
    Color Update();

    // Per-LED effects (Pattern, Spin with 2+ colours): true if active.
    bool IsPatternEffect() const;
    // The LED pattern now (repeated along each strip by the device), with
    // brightness applied. Empty if the effect is not a per-LED one.
    std::vector<Color> UpdatePattern();
    std::vector<Color> PatternAt(float seconds) const;
    // Single-colour Solid Glitch at `seconds` (before brightness): pal[0],
    // broken by one glitch burst every `interval` seconds to an accent
    // pal[1..] or a black dropout.
    static Color SolidGlitchColorAt(const std::vector<Color>& pal, float seconds, float interval = 15.0f);

    // Breathing's brightness (0..1) at time `t`.
    static float BreathingLevel(float t);

    float GetElapsed() const;

private:
    Effect current_;
    std::chrono::steady_clock::time_point start_;
};
