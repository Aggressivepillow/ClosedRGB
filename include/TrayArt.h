#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// The tray and program icon's picture and the tray's wording, kept apart from Windows so they can be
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

// The contents of a Windows .ico file holding the icon at each size (1..256),
// built into the exes so Explorer, shortcuts and the taskbar show it.
inline std::vector<uint8_t> IconFile(const std::vector<int>& sizes) {
    std::vector<uint8_t> file;
    auto le = [](std::vector<uint8_t>& out, uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    le(file, 0, 2);
    le(file, 1, 2);  // type: icon
    le(file, static_cast<uint32_t>(sizes.size()), 2);
    std::vector<uint8_t> images;
    const size_t firstImage = 6 + 16 * sizes.size();
    for (const int size : sizes) {
        const size_t start = images.size();
        // BITMAPINFOHEADER; the height counts the colour rows and the mask rows.
        le(images, 40, 4);
        le(images, size, 4);
        le(images, size * 2, 4);
        le(images, 1, 2);
        le(images, 32, 2);
        for (int i = 0; i < 6; ++i) le(images, 0, 4);
        const auto px = DrawTrayIcon(size, false);
        for (int y = size - 1; y >= 0; --y)  // bottom row first
            for (int x = 0; x < size; ++x) le(images, px[static_cast<size_t>(y) * size + x], 4);
        // 1-bit mask, rows padded to 4 bytes. All clear: the alpha channel rules.
        images.resize(images.size() + static_cast<size_t>((size + 31) / 32 * 4) * size, 0);

        le(file, size & 0xFF, 1);  // 0 means 256
        le(file, size & 0xFF, 1);
        le(file, 0, 2);
        le(file, 1, 2);
        le(file, 32, 2);
        le(file, static_cast<uint32_t>(images.size() - start), 4);
        le(file, static_cast<uint32_t>(firstImage + start), 4);
    }
    file.insert(file.end(), images.begin(), images.end());
    return file;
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
