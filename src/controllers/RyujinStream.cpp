#include "controllers/RyujinStream.h"
#include "Logger.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>

namespace {

// 5x7 glyphs, one byte per row, bit 4 = leftmost pixel.
struct Glyph {
    char c;
    uint8_t rows[7];
};
constexpr Glyph kFont[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}, {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}}, {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}}, {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}}, {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}}, {'/', {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}}, {'*', {0x0C, 0x12, 0x12, 0x0C, 0x00, 0x00, 0x00}},
    {' ', {0, 0, 0, 0, 0, 0, 0}},
};
constexpr int kAdvance = 6;  // 5 pixels + 1 gap

const Glyph* Find(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto& g : kFont)
        if (g.c == c) return &g;
    return nullptr;
}

}  // namespace

void Canvas::Fill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    for (int yy = y0; yy < y1; ++yy) {
        for (int xx = x0; xx < x1; ++xx) {
            const size_t i = (static_cast<size_t>(yy) * W + xx) * 3;
            px_[i] = r;
            px_[i + 1] = g;
            px_[i + 2] = b;
        }
    }
}

void Canvas::VerticalGradient(uint32_t top, uint32_t bottom) {
    for (int y = 0; y < H; ++y) {
        auto mix = [&](int shift) {
            const int a = (top >> shift) & 0xFF, b = (bottom >> shift) & 0xFF;
            return static_cast<uint8_t>(a + (b - a) * y / (H - 1));
        };
        Fill(0, y, W, 1, mix(16), mix(8), mix(0));
    }
}

int Canvas::TextWidth(const std::string& text, int scale) {
    return text.empty() ? 0 : (static_cast<int>(text.size()) * kAdvance - 1) * scale;
}

void Canvas::Text(int x, int y, const std::string& text, int scale, uint8_t r, uint8_t g, uint8_t b) {
    if (scale < 1) scale = 1;
    int cx = x;
    for (char c : text) {
        const Glyph* gl = Find(c);
        if (gl) {
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (gl->rows[row] & (0x10 >> col)) Fill(cx + col * scale, y + row * scale, scale, scale, r, g, b);
        }
        cx += kAdvance * scale;
    }
}

void Canvas::Blend(int x, int y, int w, int h, uint32_t rgb, int alpha) {
    alpha = std::clamp(alpha, 0, 255);
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    const int c[3] = {static_cast<int>((rgb >> 16) & 0xFF), static_cast<int>((rgb >> 8) & 0xFF),
                      static_cast<int>(rgb & 0xFF)};
    for (int yy = y0; yy < y1; ++yy) {
        for (int xx = x0; xx < x1; ++xx) {
            const size_t i = (static_cast<size_t>(yy) * W + xx) * 3;
            for (int k = 0; k < 3; ++k) px_[i + k] = static_cast<uint8_t>((px_[i + k] * (255 - alpha) + c[k] * alpha) / 255);
        }
    }
}

void Canvas::DimRow(int y, int percent) {
    if (y < 0 || y >= H) return;
    percent = std::clamp(percent, 0, 100);
    for (size_t i = static_cast<size_t>(y) * W * 3, e = i + static_cast<size_t>(W) * 3; i < e; ++i)
        px_[i] = static_cast<uint8_t>(px_[i] * percent / 100);
}

void Canvas::ShiftRows(int y, int h, int dx) {
    dx = ((dx % W) + W) % W;
    if (dx == 0) return;
    std::vector<uint8_t> row(static_cast<size_t>(W) * 3);
    for (int yy = std::max(0, y); yy < std::min(H, y + h); ++yy) {
        uint8_t* p = px_.data() + static_cast<size_t>(yy) * W * 3;
        for (int x = 0; x < W; ++x)
            for (int k = 0; k < 3; ++k) row[static_cast<size_t>((x + dx) % W) * 3 + k] = p[x * 3 + k];
        std::copy(row.begin(), row.end(), p);
    }
}

uint32_t Canvas::At(int x, int y) const {
    if (x < 0 || y < 0 || x >= W || y >= H) return 0;
    const size_t i = (static_cast<size_t>(y) * W + x) * 3;
    return (static_cast<uint32_t>(px_[i]) << 16) | (static_cast<uint32_t>(px_[i + 1]) << 8) | px_[i + 2];
}

void Canvas::GlowText(int x, int y, const std::string& text, int scale, uint32_t colour, uint32_t glow) {
    auto ch = [](uint32_t v, int s) { return static_cast<uint8_t>((v >> s) & 0xFF); };
    // Outer halo (dim), inner halo, then the core.
    const int r1 = std::max(1, scale / 2 + 1), r2 = std::max(1, scale / 3);
    const uint32_t dim = ((((glow >> 16) & 0xFF) * 35 / 100) << 16) | ((((glow >> 8) & 0xFF) * 35 / 100) << 8) |
                         ((glow & 0xFF) * 35 / 100);
    for (int dy = -r1; dy <= r1; dy += r1)
        for (int dx = -r1; dx <= r1; dx += r1)
            if (dx || dy) Text(x + dx, y + dy, text, scale, ch(dim, 16), ch(dim, 8), ch(dim, 0));
    for (int dy = -r2; dy <= r2; dy += r2)
        for (int dx = -r2; dx <= r2; dx += r2)
            if (dx || dy) Text(x + dx, y + dy, text, scale, ch(glow, 16), ch(glow, 8), ch(glow, 0));
    Text(x, y, text, scale, ch(colour, 16), ch(colour, 8), ch(colour, 0));
}

std::vector<uint8_t> Canvas::Bgr() const {
    std::vector<uint8_t> out(px_.size());
    for (size_t i = 0; i + 2 < px_.size(); i += 3) {
        out[i] = px_[i + 2];
        out[i + 1] = px_[i + 1];
        out[i + 2] = px_[i];
    }
    return out;
}

Canvas TestCard(std::optional<float> cpuC, std::optional<float> gpuC, int frame) {
    Canvas c;
    c.VerticalGradient(0x8000FF, 0x40E0D0);  // owner's theme: purple to turquoise
    auto centered = [&](int y, const std::string& t, int scale) {
        c.Text((Canvas::W - Canvas::TextWidth(t, scale)) / 2, y, t, scale, 255, 255, 255);
    };
    auto temp = [](const char* name, std::optional<float> v) {
        char buf[32];
        if (v) std::snprintf(buf, sizeof(buf), "%s %.0f*C", name, static_cast<double>(*v));
        else std::snprintf(buf, sizeof(buf), "%s --", name);
        return std::string(buf);
    };
    centered(12, "CLOSEDRGB", 4);
    centered(62, temp("CPU", cpuC), 5);
    centered(112, temp("GPU", gpuC), 5);
    // Colour-order check: these must look red, green and blue.
    const int bw = Canvas::W / 3;
    c.Fill(0, 170, bw, 44, 255, 0, 0);
    c.Fill(bw, 170, bw, 44, 0, 255, 0);
    c.Fill(2 * bw, 170, Canvas::W - 2 * bw, 44, 0, 0, 255);
    c.Text(bw / 2 - 9, 185, "R", 2, 255, 255, 255);
    c.Text(bw + bw / 2 - 9, 185, "G", 2, 0, 0, 0);
    c.Text(2 * bw + bw / 2 - 9, 185, "B", 2, 255, 255, 255);
    c.Fill(0, 214, Canvas::W, 26, 0, 0, 0);
    centered(220, "FRAME " + std::to_string(frame), 2);
    return c;
}

namespace {

std::string Num(std::optional<float> v, const char* fmt, const char* none = "--") {
    if (!v) return none;
    char buf[24];
    std::snprintf(buf, sizeof(buf), fmt, static_cast<double>(*v));
    return buf;
}

}  // namespace

Canvas StatsScreen(const HostReadings& host, const std::tm& now, int frame) {
    // Owner's screen (2026-12-20): CPU temperature, clock speed and usage,
    // restyled as a neon HUD ("more cyberpunk/flashy").
    constexpr uint32_t kCyan = 0x00F0FF, kPink = 0xFF2BD6, kPurple = 0x8000FF, kWhite = 0xFFFFFF;
    constexpr uint32_t kGrid = 0x160726, kDimCyan = 0x0A5060;
    auto rgb = [](uint32_t v) { return std::array<uint8_t, 3>{static_cast<uint8_t>(v >> 16),
                                                              static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v)}; };
    auto fill = [&](Canvas& c, int x, int y, int w, int h, uint32_t v) {
        const auto k = rgb(v);
        c.Fill(x, y, w, h, k[0], k[1], k[2]);
    };
    auto text = [&](Canvas& c, int x, int y, const std::string& t, int scale, uint32_t v) {
        const auto k = rgb(v);
        c.Text(x, y, t, scale, k[0], k[1], k[2]);
    };
    const int W = Canvas::W, H = Canvas::H;
    // Dark outline so readings stay crisp over the skull.
    auto outline = [](Canvas& cv, int x, int y, const std::string& t, int scale, int r) {
        for (int dy = -r; dy <= r; dy += r)
            for (int dx = -r; dx <= r; dx += r)
                if (dx || dy) cv.Text(x + dx, y + dy, t, scale, 8, 2, 14);
    };

    Canvas c;
    fill(c, 0, 0, W, H, 0x05010A);  // black with a hint of violet
    // Faint grid, denser towards the bottom like a floor.
    for (int x = 0; x < W; x += 20) fill(c, x, 0, 1, H, kGrid);
    for (int y = 0; y < H; y += 20) fill(c, 0, y, W, 1, kGrid);

    // Glitching skull (owner's request). Original 20x19 pixel art, 9 px per
    // cell, pink with a cyan/pink split. Normally it sits behind the readings;
    // on some frames bands of rows jump sideways and the eye sockets flicker.
    // Every 15 s it flickers in front of the readings for 3 s (6 frames).
    static const char* kSkull[] = {
        "......########......",
        "....############....",
        "...##############...",
        "..################..",
        ".##################.",
        ".##################.",
        "####################",
        "###....######....###",
        "##......####......##",
        "##......####......##",
        "##......####......##",
        "###....######....###",
        ".########..########.",
        "..######....######..",
        "...######..######...",
        "....############....",
        "....#.##.##.##.#....",
        "....############....",
        ".....##########.....",
    };
    constexpr int kRows = sizeof(kSkull) / sizeof(kSkull[0]), kCols = 20, kCell = 9;
    // strength: 0 = background look; 1..6 = in front (takeover), flickering.
    auto drawSkull = [&](int strength) {
        const int sx0 = (W - kCols * kCell) / 2, sy0 = (H - kRows * kCell) / 2 + 4;
        const bool front = strength > 0;
        const bool glitching = front || frame % 5 == 2 || frame % 13 == 0;
        static const int kFrontFill[] = {0, 200, 130, 235, 180, 120, 230};
        const int fillA = front ? kFrontFill[strength] : 95;
        const int edgeA = front ? std::min(255, fillA + 30) : 150;
        const int splitA = front ? 70 : 40;
        auto hole = [&](int rr, int cc) {
            return rr < 0 || rr >= kRows || cc < 0 || cc >= kCols || kSkull[rr][cc] != '#';
        };
        for (int r = 0; r < kRows; ++r) {
            int dx = 0;
            if (glitching) {
                const uint32_t h = (static_cast<uint32_t>(frame) * 73856093u) ^ (static_cast<uint32_t>(r / 2) * 19349663u);
                if ((h >> 3) % 3 == 0) dx = static_cast<int>((h >> 7) % 25) - 12;
            }
            const char* row = kSkull[r];
            int first = kCols, last = -1;
            for (int col = 0; col < kCols; ++col)
                if (row[col] == '#') { first = std::min(first, col); last = col; }
            for (int col = 0; col < kCols; ++col) {
                const int x = sx0 + col * kCell + dx, y = sy0 + r * kCell;
                const bool eye = r >= 7 && r <= 11 && (col < 7 || col > 12) && col > 1 && col < 18;
                if (row[col] == '#') {
                    // Outline cells are brighter so the shape reads clearly.
                    const bool edge = hole(r - 1, col) || hole(r + 1, col) || hole(r, col - 1) || hole(r, col + 1);
                    c.Blend(x - 3, y, kCell, kCell, kCyan, splitA);  // colour split
                    c.Blend(x + 3, y, kCell, kCell, kPink, splitA);
                    c.Blend(x, y, kCell, kCell, kPink, edge ? edgeA : fillA);
                } else if (front && col > first && col < last) {
                    // In front, the eye sockets, nose and tooth gaps are dark
                    // too, so the skull hides the numbers; the eyes glow.
                    c.Blend(x, y, kCell, kCell, 0x05010A, fillA);
                    if (eye && fillA >= 180) c.Blend(x, y, kCell, kCell, kCyan, 150);
                } else if (!front && eye && frame % 7 == 3) {
                    c.Blend(x, y, kCell, kCell, kCyan, 110);  // eyes flicker
                }
            }
        }
    };
    const int takeover = frame % 30 - 24;  // 0..5 on frames 24-29 of every 30 (owner: "last 3 seconds")
    drawSkull(0);

    // HUD corner brackets.
    const int L = 18, T = 3;
    for (int cx : {4, W - 4 - L})
        for (int cy : {4, H - 4 - T}) fill(c, cx, cy, L, T, kCyan);
    for (int cx : {4, W - 4 - T})
        for (int cy : {4, H - 4 - L}) fill(c, cx, cy, T, L, kCyan);

    // Header: CPU tag, clock with blinking colon, divider.
    c.GlowText(16, 12, "CPU", 2, kWhite, kPink);
    text(c, 16 + Canvas::TextWidth("CPU", 2) + 8, 19, "// CORE", 1, kDimCyan + 0x206060);
    {
        const int hour = now.tm_hour % 12;
        char timeText[9];
        std::snprintf(timeText, sizeof(timeText), "%d%c%02d %s", hour == 0 ? 12 : hour,
                      frame % 2 == 0 ? ':' : ' ', now.tm_min, now.tm_hour < 12 ? "AM" : "PM");
        const std::string t = timeText;
        text(c, W - 16 - Canvas::TextWidth(t, 2), 12, t, 2, kCyan);
    }
    fill(c, 16, 32, W - 32, 1, kPink);
    fill(c, 16, 31, 60, 3, kPink);
    fill(c, W - 16 - 30, 31, 30, 3, kCyan);

    // Temperature: big white digits with a pink/cyan split (chromatic
    // aberration). No underline (owner asked to remove it).
    const std::string temp = Num(host.cpuC, "%.0f");
    const int ts = 9, tw = Canvas::TextWidth(temp, ts), unitW = Canvas::TextWidth("*C", 3);
    const int tx = (W - tw - 6 - unitW) / 2, ty = 44;
    outline(c, tx, ty, temp, ts, 5);
    outline(c, tx + tw + 6, ty, "*C", 3, 3);
    text(c, tx - 3, ty, temp, ts, kPink);
    text(c, tx + 3, ty, temp, ts, kCyan);
    text(c, tx, ty, temp, ts, kWhite);
    c.GlowText(tx + tw + 6, ty, "*C", 3, kWhite, kPink);
    if (frame % 11 == 5) c.ShiftRows(ty + 18, 9, 7);  // occasional glitch slice

    // Clock speed in neon cyan.
    const std::string ghz = host.cpuMHz ? Num(*host.cpuMHz / 1000.0f, "%.2f") : std::string("--");
    const int gs = 4, gw = Canvas::TextWidth(ghz + " GHZ", gs);
    outline(c, (W - gw) / 2, 128, ghz + " GHZ", gs, 3);
    c.GlowText((W - gw) / 2, 128, ghz + " GHZ", gs, 0xB8FBFF, kCyan);

    // Usage: segmented bar, cyan to pink to purple.
    // 12 big segments (owner: "make the load bars a bit bigger and not so many").
    const int segs = 12, bx = 16, by = 164, bw = W - 32, bh = 22, gap = 4;
    const int segW = (bw - (segs - 1) * gap) / segs;
    const float load = host.cpuLoad ? std::clamp(*host.cpuLoad, 0.0f, 100.0f) : 0.0f;
    const int lit = host.cpuLoad ? static_cast<int>(load / 100.0f * segs + 0.5f) : 0;
    for (int i = 0; i < segs; ++i) {
        const float f = static_cast<float>(i) / (segs - 1);
        auto lerp = [](uint32_t a, uint32_t b, float t) {
            auto ch = [&](int s) {
                const int x = (a >> s) & 0xFF, y = (b >> s) & 0xFF;
                return static_cast<uint32_t>(x + (y - x) * t) << s;
            };
            return ch(16) | ch(8) | ch(0);
        };
        const uint32_t on = f < 0.5f ? lerp(kCyan, kPink, f * 2) : lerp(kPink, kPurple, (f - 0.5f) * 2);
        const int sx = bx + i * (segW + gap);
        if (i < lit) {
            fill(c, sx, by, segW, bh, on);
            c.Blend(sx, by - 2, segW, 2, on, 90);  // glow above and below
            c.Blend(sx, by + bh, segW, 2, on, 90);
        } else {
            fill(c, sx, by, segW, bh, 0x1A1024);
        }
    }
    // Load label and percentage, large (owner: "make the load and % larger").
    const int ly = by + bh + 8;
    // Centred under the bar (owner: "make load and % centered").
    const std::string loadText = "LOAD " + Num(host.cpuLoad, "%.0f%%");
    const int lx = (W - Canvas::TextWidth(loadText, 3)) / 2;
    outline(c, lx, ly, loadText, 3, 3);
    c.GlowText(lx, ly, "LOAD", 3, kPink, 0x5A0A4A);
    c.GlowText(lx + Canvas::TextWidth("LOAD ", 3), ly, Num(host.cpuLoad, "%.0f%%"), 3, kWhite, kPink);
    {
        const std::string tag = (frame % 2 == 0) ? "SYS OK -" : "SYS OK  ";
        text(c, (W - Canvas::TextWidth(tag, 1)) / 2, H - 12, tag, 1, kCyan);  // bottom centre, clear of the load line
    }

    if (takeover >= 0 && takeover < 6) drawSkull(takeover + 1);  // skull over the readings

    // CRT feel: a soft sweep band moving down the screen, then scanlines.
    const int sweepY = (frame * 9) % (H + 40) - 20;
    c.Blend(0, sweepY, W, 14, kCyan, 18);
    for (int y = 1; y < H; y += 3) c.DimRow(y, 72);
    return c;
}

RyujinStream::RyujinStream(std::unique_ptr<HidTransport> hid, std::unique_ptr<BulkOut> bulk)
    : hid_(std::move(hid)), bulk_(std::move(bulk)) {}

bool RyujinStream::SendHid(const std::vector<uint8_t>& frame, std::string* log, int replyMs) {
    if (!hid_ || !RyujinII::AllowedFrame(frame)) return false;
    if (!hid_->Write(frame)) {
        if (log) *log += RyujinII::Hex(frame, 8) + " -> HID write failed\n";
        return false;
    }
    if (log) {
        // Note any reply (the cooler may stop answering once streaming).
        std::vector<uint8_t> reply;
        const int n = hid_->Read(reply, RyujinII::kReportSize, replyMs);
        *log += RyujinII::Hex(frame, 8) + " -> " + (n > 0 ? RyujinII::Hex(reply, 12) : std::string("(no reply)")) +
                "\n";
    }
    return true;
}

std::string RyujinStream::Drain(int ms, int maxReports) {
    std::string out;
    std::vector<uint8_t> r;
    for (int i = 0; i < maxReports; ++i) {
        const int n = hid_ ? hid_->Read(r, RyujinII::kReportSize, i == 0 ? ms : 0) : -1;
        if (n <= 0) break;
        out += (out.empty() ? "" : " | ") + RyujinII::Hex(r, 8);
    }
    return out;
}

bool RyujinStream::Start(std::string& log) { return SendHid(RyujinII::BuildLiveStreamMode(), &log); }

bool RyujinStream::SendFrame(const std::vector<uint8_t>& bgr, const Options& opt, std::string* trace) {
    if (!bulk_ || bgr.size() != RyujinII::kStreamFrameBytes) return false;
    if (opt.announce) {
        // The cooler must answer the announcement (EC 7F ...) before it takes
        // the frame: without waiting, it refused the bulk data after 6 chunks.
        const auto announce = RyujinII::BuildStreamStart();
        if (!RyujinII::AllowedFrame(announce) || !hid_->Write(announce)) {
            if (trace) *trace += "  announce: HID write failed\n";
            return false;
        }
        std::vector<uint8_t> r;
        bool answered = false;
        std::string other;
        for (int i = 0; i < 8 && !answered; ++i) {
            const int n = hid_->Read(r, RyujinII::kReportSize, 500);
            if (n <= 0) break;
            if (r.size() >= 2 && r[0] == RyujinII::kReportId && r[1] == RyujinII::kStreamTransfer) answered = true;
            else other += (other.empty() ? "" : " | ") + RyujinII::Hex(r, 8);
        }
        if (trace) {
            *trace += "  announce -> " + (answered ? RyujinII::Hex(r, 10) : std::string("(no answer)"));
            if (!other.empty()) *trace += "; other: " + other;
            *trace += "\n";
        }
        if (!answered) return false;
    }
    // 4096-byte writes, the last one of exact length (230400 = 56 x 4096 + 1024).
    int events = 0;
    std::string firstEvents;
    for (size_t off = 0, chunk = 0; off < bgr.size(); off += RyujinII::kBulkChunk, ++chunk) {
        const size_t n = std::min(RyujinII::kBulkChunk, bgr.size() - off);
        if (!bulk_->Write(bgr.data() + off, n)) {
            if (trace) {
                *trace += "  chunk " + std::to_string(chunk) + " failed: " + bulk_->LastError();
                const std::string ev = Drain(100, 6);
                *trace += ev.empty() ? "\n" : "; events: " + ev + "\n";
            }
            bulk_->Reset();
            return false;
        }
        ++chunks_;
        if (opt.eventWaitMs > 0) {
            const std::string ev = Drain(opt.eventWaitMs, 1);
            if (!ev.empty()) {
                ++events;
                if (firstEvents.size() < 120) firstEvents += (firstEvents.empty() ? "" : " | ") + ev;
            }
        }
    }
    // Collect the cooler's end-of-frame event (EE 20 ...) so input reports
    // don't pile up.
    const std::string after = Drain(trace ? 50 : 0, 4);
    if (trace) {
        *trace += "  frame complete";
        if (opt.eventWaitMs > 0) *trace += ", " + std::to_string(events) + " events: " + firstEvents;
        if (!after.empty()) *trace += "; after: " + after;
        *trace += "\n";
    }
    return true;
}

bool RyujinStream::Stop(std::string& log) {
    if (SendHid(RyujinII::BuildDefaultAnimation(), &log)) return true;
    // A half-sent frame can leave the cooler waiting for bulk data: clear the
    // endpoint and try once more.
    if (bulk_) bulk_->Reset();
    return SendHid(RyujinII::BuildDefaultAnimation(), &log);
}
