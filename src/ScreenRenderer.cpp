#include "ScreenRenderer.h"
#include <sstream>
#include <iomanip>
#include <algorithm>

static void SetPixel(std::vector<uint8_t>& frame, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if (x < 0 || x >= ScreenRenderer::Width || y < 0 || y >= ScreenRenderer::Height) return;
    size_t idx = (y * ScreenRenderer::Width + x) * 3;
    frame[idx] = r;
    frame[idx + 1] = g;
    frame[idx + 2] = b;
}

void ScreenRenderer::FillRect(std::vector<uint8_t>& frame, int x, int y, int w, int h,
                              uint8_t r, uint8_t g, uint8_t b) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            SetPixel(frame, xx, yy, r, g, b);
}

void ScreenRenderer::DrawText(std::vector<uint8_t>& frame, int x, int y,
                              const std::string& text, uint8_t r, uint8_t g, uint8_t b) {
    // Extremely simple 5x7-ish block text (placeholder font)
    int cx = x;
    for (char c : text) {
        if (c == ' ') { cx += 6; continue; }
        // Draw a small filled block for non-space
        FillRect(frame, cx, y, 4, 7, r, g, b);
        cx += 6;
    }
}

std::vector<uint8_t> ScreenRenderer::RenderStats(const SystemStats& stats) {
    std::vector<uint8_t> frame(Width * Height * 3, 0);

    // Dark background
    FillRect(frame, 0, 0, Width, Height, 18, 18, 22);

    // Header bar (lilac)
    FillRect(frame, 0, 0, Width, 28, 114, 140, 217);
    DrawText(frame, 12, 10, "ClosedRGB", 20, 20, 24);

    auto formatTemp = [](float t) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << t << "C";
        return oss.str();
    };

    int y = 50;
    DrawText(frame, 16, y, "CPU", 180, 180, 190);
    DrawText(frame, 80, y, formatTemp(stats.cpuTempC), 255, 255, 255);
    DrawText(frame, 160, y, std::to_string(static_cast<int>(stats.cpuUsagePercent)) + "%", 200, 200, 210);

    y += 40;
    DrawText(frame, 16, y, "GPU", 180, 180, 190);
    DrawText(frame, 80, y, formatTemp(stats.gpuTempC), 255, 255, 255);
    DrawText(frame, 160, y, std::to_string(static_cast<int>(stats.gpuUsagePercent)) + "%", 200, 200, 210);

    y += 40;
    DrawText(frame, 16, y, "LIQ", 180, 180, 190);
    DrawText(frame, 80, y, formatTemp(stats.liquidTempC), 255, 255, 255);

    y += 40;
    DrawText(frame, 16, y, "PUMP", 180, 180, 190);
    DrawText(frame, 80, y, std::to_string(stats.pumpRpm) + "rpm", 255, 255, 255);

    return frame;
}
