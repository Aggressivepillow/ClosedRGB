#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// The tray icon's picture and wording, kept apart from Windows so they can be
// tested anywhere.

// size x size pixels, top row first, 0xAARRGGBB with straight alpha: a ring
// shading from light to deep lilac round a lilac centre dot (all of it
// readable on light and dark taskbars), with an
// amber badge in the corner when something needs attention.
inline std::vector<uint32_t> DrawTrayIcon(int size, bool attention) {
    constexpr int kSamples = 4;  // per pixel and axis, for smooth edges
    std::vector<uint32_t> px(static_cast<size_t>(size) * size, 0);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float r = 0, g = 0, b = 0;
            int hits = 0;
            auto add = [&](float cr, float cg, float cb) { r += cr; g += cg; b += cb; ++hits; };
            for (int sy = 0; sy < kSamples; ++sy) {
                for (int sx = 0; sx < kSamples; ++sx) {
                    // -1..1 across the icon
                    const float u = 2.0f * (x + (sx + 0.5f) / kSamples) / size - 1.0f;
                    const float v = 2.0f * (y + (sy + 0.5f) / kSamples) / size - 1.0f;
                    if (attention) {
                        const float badge = std::hypot(u - 0.55f, v - 0.55f);
                        if (badge <= 0.43f) { add(0xFF, 0xB3, 0x47); continue; }
                        if (badge <= 0.60f) continue;  // gap round the badge
                    }
                    const float d = std::hypot(u, v);
                    if (d <= 0.28f) {
                        add(0xB7, 0x9C, 0xED);
                    } else if (d >= 0.55f && d <= 0.96f) {
                        float t = 0.5f + (u + v) * 0.5f;  // 0 top left, 1 bottom right
                        t = t < 0 ? 0 : t > 1 ? 1 : t;
                        add(0xC4 + t * (0x7E - 0xC4), 0xAD + t * (0x57 - 0xAD), 0xF5 + t * (0xD6 - 0xF5));
                    }
                }
            }
            if (!hits) continue;
            const uint32_t a = static_cast<uint32_t>(255.0f * hits / (kSamples * kSamples) + 0.5f);
            px[static_cast<size_t>(y) * size + x] =
                (a << 24) | (static_cast<uint32_t>(r / hits + 0.5f) << 16) |
                (static_cast<uint32_t>(g / hits + 0.5f) << 8) | static_cast<uint32_t>(b / hits + 0.5f);
        }
    }
    return px;
}

// One line for the tooltip and the top of the menu. `missing` names the
// devices that were not found.
inline std::string TrayStatusText(bool haveLighting, const std::vector<std::string>& missing) {
    if (!missing.empty()) {
        std::string out = "Not found: ";
        for (size_t i = 0; i < missing.size(); ++i) out += (i ? ", " : "") + missing[i];
        return out;
    }
    return haveLighting ? "All devices connected" : "No startup lighting saved";
}
