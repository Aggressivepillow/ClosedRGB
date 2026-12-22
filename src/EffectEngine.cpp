#include "EffectEngine.h"
#include <algorithm>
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

static void RGBtoHSV(uint8_t r, uint8_t g, uint8_t b, float& h, float& s, float& v) {
    float rf = r / 255.0f, gf = g / 255.0f, bf = b / 255.0f;
    float maxc = std::max({rf, gf, bf});
    float minc = std::min({rf, gf, bf});
    v = maxc;
    float d = maxc - minc;
    s = (maxc == 0.0f) ? 0.0f : d / maxc;
    if (d == 0.0f) h = 0.0f;
    else if (maxc == rf) h = std::fmod((gf - bf) / d, 6.0f);
    else if (maxc == gf) h = (bf - rf) / d + 2.0f;
    else h = (rf - gf) / d + 4.0f;
    h /= 6.0f;
    if (h < 0) h += 1.0f;
}

static Color HSVtoRGB(float h, float s, float v) {
    float c = v * s;
    float x = c * (1.0f - std::abs(std::fmod(h * 6.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r, g, b;
    if (h < 1.0f/6) { r = c; g = x; b = 0; }
    else if (h < 2.0f/6) { r = x; g = c; b = 0; }
    else if (h < 3.0f/6) { r = 0; g = c; b = x; }
    else if (h < 4.0f/6) { r = 0; g = x; b = c; }
    else if (h < 5.0f/6) { r = x; g = 0; b = c; }
    else { r = c; g = 0; b = x; }
    return Color(
        static_cast<uint8_t>((r + m) * 255),
        static_cast<uint8_t>((g + m) * 255),
        static_cast<uint8_t>((b + m) * 255)
    );
}

static Color ApplyHSV(Color c, float hueShift, float saturation) {
    // No change requested: skip the float round trip, which can be off by one.
    if (hueShift == 0.0f && saturation == 1.0f) return c;
    float h, s, v;
    RGBtoHSV(c.r, c.g, c.b, h, s, v);
    h = std::fmod(h + hueShift, 1.0f);
    if (h < 0) h += 1.0f;
    s *= saturation;
    return HSVtoRGB(h, s, v);
}

static Color ApplyBrightness(Color c, float brightness) {
    return Color(
        static_cast<uint8_t>(c.r * brightness),
        static_cast<uint8_t>(c.g * brightness),
        static_cast<uint8_t>(c.b * brightness)
    );
}

namespace {

uint32_t Mix32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

// Where the Glitch effect is at `seconds`: 100 ms slots, one burst of 3-6
// slots at a random place in every 40-slot (4 s) window. Deterministic, so
// it can be tested and every device on a header agrees.
struct GlitchState {
    bool active = false;
    int mode = 0;       // 0 blackout, 1 jump, 2 sparks, 3 flat flash
    uint32_t bits = 0;  // per-slot randomness
};

GlitchState GlitchAt(float seconds, long long windowSlots = 40) {
    GlitchState g;
    if (!(seconds >= 0.0f)) return g;
    if (windowSlots < 10) windowSlots = 10;
    const long long slot = static_cast<long long>(std::floor(seconds * 10.0f));
    const long long window = slot / windowSlots;
    const uint32_t hw = Mix32(static_cast<uint32_t>(window) * 2654435761u + 0x51u);
    const long long start = hw % (windowSlots - 6), len = 3 + (hw >> 8) % 4;
    const long long pos = slot - window * windowSlots;
    g.active = pos >= start && pos < start + len;
    g.bits = Mix32(static_cast<uint32_t>(slot) ^ 0x9e3779b9u);
    g.mode = static_cast<int>(g.bits % 4);
    return g;
}

// Starry-night twinkle for the Glitch effect: `count` LEDs on a dim sky of
// the palette's last colour; each LED twinkles now and then (about 1 s, every
// 2.5-4.5 s, skipping some) in a palette colour that changes per twinkle.
std::vector<Color> Twinkle(const std::vector<Color>& pal, float t, int count) {
    std::vector<Color> out;
    out.reserve(static_cast<size_t>(count));
    const Color sky = pal.back();
    auto scale = [](const Color& c, float k) {
        return Color(static_cast<uint8_t>(c.r * k), static_cast<uint8_t>(c.g * k), static_cast<uint8_t>(c.b * k));
    };
    const Color base = scale(sky, 0.12f);
    for (int i = 0; i < count; ++i) {
        const uint32_t h = Mix32(static_cast<uint32_t>(i) * 0x9e3779b1u + 0x7u);
        const float period = 2.5f + static_cast<float>(h % 2000) / 1000.0f;
        const float x = t / period + static_cast<float>((h >> 11) % 1000) / 1000.0f;
        const float k = std::floor(x);
        const float u = x - k;
        const uint32_t hk = Mix32(h ^ static_cast<uint32_t>(static_cast<long long>(k)));
        float b = 0.0f;
        if (u < 0.35f && hk % 3 != 0) {
            const float s = std::sin(3.14159265f * u / 0.35f);
            b = s * s;
        }
        const Color star = pal[(hk >> 4) % pal.size()];
        auto mix = [b](uint8_t a, uint8_t c) {
            return static_cast<uint8_t>(std::lround(a + (static_cast<float>(c) - a) * b));
        };
        out.emplace_back(mix(base.r, star.r), mix(base.g, star.g), mix(base.b, star.b));
    }
    return out;
}

constexpr int kTwinkleLeds = 60;  // longer than a GPU strip, so no visible repeat

// Solid Glitch: one burst per kFadeLoopSeconds / speed seconds (so ":12" on
// the command line = one glitch every 12 s), in 100 ms slots.
long long SolidGlitchWindowSlots(float speed) {
    if (!(speed > 0.0f)) speed = 1.0f;
    const double slots = std::round(Effect::kFadeLoopSeconds * 10.0 / speed);
    return static_cast<long long>(std::clamp(slots, 10.0, 6000.0));
}

// Solid Glitch: pal[0] held solid; during a burst the colour (or, on a strip,
// each LED) breaks to one of the accent colours pal[1..]. Mode 0 flickers
// between the base and black, 1 scrambles accents per LED, 2 flickers between
// accents every slot, 3 flashes one accent flat.
Color SolidGlitchAccent(const std::vector<Color>& pal, uint32_t bits) {
    if (pal.size() < 2) return Color(0, 0, 0);
    return pal[1 + bits % (pal.size() - 1)];
}

std::vector<Color> SolidGlitchStrip(const std::vector<Color>& pal, const GlitchState& g, int count) {
    std::vector<Color> out(static_cast<size_t>(count), pal.front());
    if (!g.active) return out;
    for (int i = 0; i < count; ++i) {
        const uint32_t h = Mix32(g.bits + static_cast<uint32_t>(i) * 31u);
        Color& c = out[static_cast<size_t>(i)];
        switch (g.mode) {
            case 0: if ((h & 3u) != 0) c = Color(0, 0, 0); break;   // dropout, a few hang on
            case 1: c = SolidGlitchAccent(pal, h); break;           // scramble
            case 2: if (h % 3 != 0) c = SolidGlitchAccent(pal, g.bits >> 4); break;  // tear
            default: c = SolidGlitchAccent(pal, g.bits >> 4); break;  // flat flash
        }
    }
    return out;
}

}  // namespace

float EffectEngine::BreathingLevel(float t) {
    // Never below 0: a negative level would wrap round to a bright flash.
    return Clamp01(0.5f + 0.5f * std::sin(t * 2.0f));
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
            const float pulse = BreathingLevel(t);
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

        case EffectType::ColorFade:
        case EffectType::Spin: {
            // Smooth loop through the palette (or colour <-> black if it has
            // fewer than two entries). A single colour of Spin is its fade.
            std::vector<Color> pal = current_.palette;
            if (pal.size() < 2) pal = {current_.color, Color(0, 0, 0)};
            result = EffectManager::PaletteAt(pal, t / Effect::kFadeLoopSeconds);
            break;
        }

        case EffectType::Glitch: {
            // Single-LED view: the fade, with the glitch bursts on top.
            std::vector<Color> pal = current_.palette;
            if (pal.size() < 2) pal = {current_.color, Color(0, 0, 0)};
            result = EffectManager::PaletteAt(pal, t / Effect::kFadeLoopSeconds);
            const GlitchState g = GlitchAt(GetElapsed());
            if (g.active) {
                if (g.mode == 0) result = Color(0, 0, 0);
                else if (g.mode == 2) result = Color(255, 255, 255);
                else result = pal[(g.bits >> 4) % pal.size()];
            }
            break;
        }

        case EffectType::SolidGlitch: {
            // Single colour: pal[0] solid; bursts flash an accent (or black).
            std::vector<Color> pal = current_.palette;
            if (pal.empty()) pal = {current_.color};
            result = SolidGlitchColorAt(pal, GetElapsed(), Effect::kFadeLoopSeconds / current_.speed);
            break;
        }

        case EffectType::Pattern:  // single-colour view of a pattern: its first colour
            result = current_.palette.empty() ? current_.color : current_.palette[0];
            break;

        case EffectType::Off:
        default:
            result = Color(0, 0, 0);
            break;
    }

    result = ApplyHSV(result, current_.hue, current_.saturation);
    return ApplyBrightness(result, current_.brightness);
}

Color EffectEngine::SolidGlitchColorAt(const std::vector<Color>& pal, float seconds, float interval) {
    if (pal.empty()) return Color(0, 0, 0);
    const GlitchState g = GlitchAt(seconds, SolidGlitchWindowSlots(Effect::kFadeLoopSeconds / interval));
    if (!g.active) return pal.front();
    if (g.mode == 0) return ((g.bits >> 2) & 1u) ? Color(0, 0, 0) : pal.front();  // dropout flicker (bits % 4 == 0 here)
    if (pal.size() < 2) return pal.front();
    return SolidGlitchAccent(pal, g.mode == 3 ? g.bits >> 4 : g.bits);
}

bool EffectEngine::IsPatternEffect() const {
    return (current_.type == EffectType::Pattern || current_.type == EffectType::Spin ||
            current_.type == EffectType::Glitch || current_.type == EffectType::SolidGlitch) &&
           current_.palette.size() > 1;
}

std::vector<Color> EffectEngine::UpdatePattern() {
    return PatternAt(GetElapsed());
}

std::vector<Color> EffectEngine::PatternAt(float seconds) const {
    std::vector<Color> out;
    if (!IsPatternEffect()) return out;
    const auto& pal = current_.palette;
    if (current_.type == EffectType::Pattern) {
        out = pal;
    } else if (current_.type == EffectType::SolidGlitch) {
        out = SolidGlitchStrip(pal, GlitchAt(seconds, SolidGlitchWindowSlots(current_.speed)), kTwinkleLeds);
    } else {
        // Spin: a gradient of kSpinLedsPerColor LEDs per colour, shifted
        // along the strip so the colours travel round a fan ring.
        float t = seconds * current_.speed / Effect::kFadeLoopSeconds;
        if (current_.reverse) t = -t;
        const bool glitch = current_.type == EffectType::Glitch;
        const GlitchState g = glitch ? GlitchAt(seconds) : GlitchState{};
        int len = static_cast<int>(pal.size()) * Effect::kSpinLedsPerColor;
        if (glitch) {
            // Starry-night twinkle (owner: "a star night twinkle then glitch").
            len = kTwinkleLeds;
            out = Twinkle(pal, std::abs(seconds * current_.speed), len);
            if (g.active && g.mode == 1) {
                // Scramble: every LED jumps to a random palette colour.
                for (int i = 0; i < len; ++i)
                    out[static_cast<size_t>(i)] = pal[Mix32(g.bits + static_cast<uint32_t>(i) * 31u) % pal.size()];
            }
        } else {
            for (int i = 0; i < len; ++i) {
                out.push_back(EffectManager::PaletteAt(pal, static_cast<float>(i) / len - t));
            }
        }
        if (g.active) {
            if (g.mode == 0) {
                // Blackout flicker; a few LEDs hang on.
                for (int i = 0; i < len; ++i)
                    if ((Mix32(g.bits + static_cast<uint32_t>(i)) & 3u) != 0) out[static_cast<size_t>(i)] = Color(0, 0, 0);
            } else if (g.mode == 2) {
                // White sparks on about a third of the LEDs.
                for (int i = 0; i < len; ++i)
                    if (Mix32(g.bits ^ (static_cast<uint32_t>(i) * 0x27d4eb2du)) % 3 == 0)
                        out[static_cast<size_t>(i)] = Color(255, 255, 255);
            } else if (g.mode == 3) {
                // Flat flash of one palette colour.
                const Color flash = pal[(g.bits >> 4) % pal.size()];
                for (auto& c : out) c = flash;
            }
        }
    }
    for (auto& c : out) c = ApplyBrightness(ApplyHSV(c, current_.hue, current_.saturation), current_.brightness);
    return out;
}
