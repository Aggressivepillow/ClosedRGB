#include "AudioReactive.h"
#include <cmath>
#include <chrono>

AudioBands StubAudioSource::GetBands() {
    static auto start = std::chrono::steady_clock::now();
    float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();

    AudioBands b;
    b.bass = 0.4f + 0.3f * std::sin(t * 2.0f);
    b.mid = 0.3f + 0.2f * std::sin(t * 1.5f);
    b.treble = 0.2f + 0.15f * std::sin(t * 3.0f);
    b.beat = (std::fmod(t, 0.5f) < 0.05f);  // fake beat every 0.5s
    return b;
}

void AudioReactiveEffect::SetSource(AudioReactiveSource* source) {
    source_ = source;
}

Color AudioReactiveEffect::Update(float deltaTime) {
    if (!source_) return Color(114, 140, 217);

    AudioBands b = source_->GetBands();
    hue_ += deltaTime * (0.1f + b.bass * 0.4f);
    if (hue_ > 1.0f) hue_ -= 1.0f;

    float brightness = 0.3f + b.mid * 0.4f + (b.beat ? 0.3f : 0.0f);
    brightness = std::min(1.0f, brightness);

    // Simple HSV to RGB
    float h = hue_ * 6.0f;
    int i = static_cast<int>(h);
    float f = h - i;
    float p = 1.0f - brightness;
    float q = 1.0f - brightness * f;
    float t = 1.0f - brightness * (1.0f - f);

    float r, g, bl;
    switch (i % 6) {
        case 0: r = brightness; g = t; bl = p; break;
        case 1: r = q; g = brightness; bl = p; break;
        case 2: r = p; g = brightness; bl = t; break;
        case 3: r = p; g = q; bl = brightness; break;
        case 4: r = t; g = p; bl = brightness; break;
        default: r = brightness; g = p; bl = q; break;
    }

    return Color(
        static_cast<uint8_t>(r * 255),
        static_cast<uint8_t>(g * 255),
        static_cast<uint8_t>(bl * 255)
    );
}
