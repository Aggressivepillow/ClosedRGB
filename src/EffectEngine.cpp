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

static Color ApplyBrightness(Color c, float brightness) {
    return Color(
        static_cast<uint8_t>(c.r * brightness),
        static_cast<uint8_t>(c.g * brightness),
        static_cast<uint8_t>(c.b * brightness)
    );
}

Color EffectEngine::Update() {
    float t = GetElapsed() * current_.speed;
    if (current_.reverse) t = -t;

    Color result;

    switch (current_.type) {
        case EffectType::Static:
            result = current_.color;
            break;

        case EffectType::Breathing: {
            float pulse = 0.4f + 0.6f * std::sin(t * 2.0f);
            result = Color(
                static_cast<uint8_t>(current_.color.r * pulse),
                static_cast<uint8_t>(current_.color.g * pulse),
                static_cast<uint8_t>(current_.color.b * pulse)
            );
            break;
        }

        case EffectType::ColorCycle: {
            float hue = std::fmod(t * 0.25f, 1.0f);
            if (hue < 0) hue += 1.0f;
            float r = std::abs(hue * 6.0f - 3.0f) - 1.0f;
            float g = 2.0f - std::abs(hue * 6.0f - 2.0f);
            float b = 2.0f - std::abs(hue * 6.0f - 4.0f);
            result = Color(
                static_cast<uint8_t>(Clamp01(r) * 255),
                static_cast<uint8_t>(Clamp01(g) * 255),
                static_cast<uint8_t>(Clamp01(b) * 255)
            );
            break;
        }

        case EffectType::Starlight: {
            float sparkle = std::fmod(std::sin(t * 12.0f) * std::sin(t * 7.3f), 1.0f);
            sparkle = std::abs(sparkle);
            if (sparkle > 0.85f) {
                result = Color(255, 255, 255);
            } else {
                float dim = 0.15f + 0.3f * sparkle;
                result = Color(
                    static_cast<uint8_t>(current_.color.r * dim),
                    static_cast<uint8_t>(current_.color.g * dim),
                    static_cast<uint8_t>(current_.color.b * dim)
                );
            }
            break;
        }

        case EffectType::Raindrops: {
            float drop = std::fmod(t * 1.5f, 3.0f);
            if (drop < 0) drop += 3.0f;
            float intensity = 0.0f;
            if (drop < 1.0f) intensity = drop;
            else if (drop < 2.0f) intensity = 1.0f - (drop - 1.0f);
            result = Color(
                static_cast<uint8_t>(current_.color.r * intensity),
                static_cast<uint8_t>(current_.color.g * intensity),
                static_cast<uint8_t>(current_.color.b * intensity)
            );
            break;
        }

        case EffectType::Wave: {
            float wave = 0.5f + 0.5f * std::sin(t * 3.0f);
            float shift = 0.5f + 0.5f * std::sin(t * 1.7f);
            result = Color(
                static_cast<uint8_t>(current_.color.r * wave),
                static_cast<uint8_t>(current_.color.g * shift),
                static_cast<uint8_t>(current_.color.b * (1.0f - wave * 0.5f))
            );
            break;
        }

        case EffectType::Spectrum: {
            float phase = std::fmod(t * 0.3f, 1.0f);
            if (phase < 0) phase += 1.0f;
            float r = std::sin(phase * 6.28f) * 0.5f + 0.5f;
            float g = std::sin(phase * 6.28f + 2.09f) * 0.5f + 0.5f;
            float b = std::sin(phase * 6.28f + 4.18f) * 0.5f + 0.5f;
            result = Color(
                static_cast<uint8_t>(r * 255),
                static_cast<uint8_t>(g * 255),
                static_cast<uint8_t>(b * 255)
            );
            break;
        }

        case EffectType::Off:
        default:
            result = Color(0, 0, 0);
            break;
    }

    return ApplyBrightness(result, current_.brightness);
}
