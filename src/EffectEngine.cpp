#include "EffectEngine.h"
#include <cmath>

EffectEngine::EffectEngine() : start_(std::chrono::steady_clock::now()) {}

void EffectEngine::SetEffect(const Effect& effect) {
    current_ = effect;
    start_ = std::chrono::steady_clock::now();
}

float EffectEngine::GetElapsed() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(now - start_).count();
}

Color EffectEngine::Update() {
    float t = GetElapsed() * current_.speed;

    switch (current_.type) {
        case EffectType::Static:
            return current_.color;

        case EffectType::Breathing: {
            float pulse = 0.5f + 0.5f * std::sin(t * 2.0f);
            return Color(
                static_cast<uint8_t>(current_.color.r * pulse),
                static_cast<uint8_t>(current_.color.g * pulse),
                static_cast<uint8_t>(current_.color.b * pulse)
            );
        }

        case EffectType::ColorCycle: {
            float hue = std::fmod(t * 0.2f, 1.0f);
            // Simple HSV to RGB (approx)
            float r = std::abs(hue * 6.0f - 3.0f) - 1.0f;
            float g = 2.0f - std::abs(hue * 6.0f - 2.0f);
            float b = 2.0f - std::abs(hue * 6.0f - 4.0f);
            r = std::max(0.0f, std::min(1.0f, r));
            g = std::max(0.0f, std::min(1.0f, g));
            b = std::max(0.0f, std::min(1.0f, b));
            return Color(
                static_cast<uint8_t>(r * 255),
                static_cast<uint8_t>(g * 255),
                static_cast<uint8_t>(b * 255)
            );
        }

        case EffectType::Off:
        default:
            return Color(0, 0, 0);
    }
}
