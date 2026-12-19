#include "EffectEngine.h"
#include <cmath>
#include <cstdlib>

EffectEngine::EffectEngine() : start_(std::chrono::steady_clock::now()) {}

void EffectEngine::SetEffect(const Effect& effect) {
    current_ = effect;
    start_ = std::chrono::steady_clock::now();
}

float EffectEngine::GetElapsed() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<float>(now - start_).count();
}

static float Clamp01(float v) {
    return std::max(0.0f, std::min(1.0f, v));
}

Color EffectEngine::Update() {
    float t = GetElapsed() * current_.speed;

    switch (current_.type) {
        case EffectType::Static:
            return current_.color;

        case EffectType::Breathing: {
            float pulse = 0.4f + 0.6f * std::sin(t * 2.0f);
            return Color(
                static_cast<uint8_t>(current_.color.r * pulse),
                static_cast<uint8_t>(current_.color.g * pulse),
                static_cast<uint8_t>(current_.color.b * pulse)
            );
        }

        case EffectType::ColorCycle: {
            float hue = std::fmod(t * 0.25f, 1.0f);
            float r = std::abs(hue * 6.0f - 3.0f) - 1.0f;
            float g = 2.0f - std::abs(hue * 6.0f - 2.0f);
            float b = 2.0f - std::abs(hue * 6.0f - 4.0f);
            return Color(
                static_cast<uint8_t>(Clamp01(r) * 255),
                static_cast<uint8_t>(Clamp01(g) * 255),
                static_cast<uint8_t>(Clamp01(b) * 255)
            );
        }

        case EffectType::Starlight: {
            // Random twinkling based on time
            float sparkle = std::fmod(std::sin(t * 12.0f) * std::sin(t * 7.3f), 1.0f);
            sparkle = std::abs(sparkle);
            if (sparkle > 0.85f) {
                return Color(255, 255, 255);
            }
            float dim = 0.15f + 0.3f * sparkle;
            return Color(
                static_cast<uint8_t>(current_.color.r * dim),
                static_cast<uint8_t>(current_.color.g * dim),
                static_cast<uint8_t>(current_.color.b * dim)
            );
        }

        case EffectType::Raindrops: {
            float drop = std::fmod(t * 1.5f, 3.0f);
            float intensity = 0.0f;
            if (drop < 1.0f) intensity = drop;
            else if (drop < 2.0f) intensity = 1.0f - (drop - 1.0f);
            return Color(
                static_cast<uint8_t>(current_.color.r * intensity),
                static_cast<uint8_t>(current_.color.g * intensity),
                static_cast<uint8_t>(current_.color.b * intensity)
            );
        }

        case EffectType::Wave: {
            float wave = 0.5f + 0.5f * std::sin(t * 3.0f);
            float shift = 0.5f + 0.5f * std::sin(t * 1.7f);
            return Color(
                static_cast<uint8_t>(current_.color.r * wave),
                static_cast<uint8_t>(current_.color.g * shift),
                static_cast<uint8_t>(current_.color.b * (1.0f - wave * 0.5f))
            );
        }

        case EffectType::Spectrum: {
            float phase = std::fmod(t * 0.3f, 1.0f);
            float r = std::sin(phase * 6.28f) * 0.5f + 0.5f;
            float g = std::sin(phase * 6.28f + 2.09f) * 0.5f + 0.5f;
            float b = std::sin(phase * 6.28f + 4.18f) * 0.5f + 0.5f;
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
