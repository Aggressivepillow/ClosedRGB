#include "ScreenLayout.h"
#include "ScreenRenderer.h"
#include <sstream>
#include <iomanip>
#include <chrono>
#include <cmath>

static void SetPixel(std::vector<uint8_t>& frame, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if (x < 0 || x >= ScreenRenderer::Width || y < 0 || y >= ScreenRenderer::Height) return;
    size_t idx = (y * ScreenRenderer::Width + x) * 3;
    frame[idx] = r;
    frame[idx + 1] = g;
    frame[idx + 2] = b;
}

static void FillRect(std::vector<uint8_t>& frame, int x, int y, int w, int h,
                     uint8_t r, uint8_t g, uint8_t b) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            SetPixel(frame, xx, yy, r, g, b);
}

static void DrawText(std::vector<uint8_t>& frame, int x, int y,
                     const std::string& text, uint8_t r, uint8_t g, uint8_t b) {
    int cx = x;
    for (char c : text) {
        if (c == ' ') { cx += 6; continue; }
        FillRect(frame, cx, y, 4, 7, r, g, b);
        cx += 6;
    }
}

std::vector<ScreenLayout> ScreenLayoutManager::GetAvailable() {
    return {
        ScreenLayout::Stats,
        ScreenLayout::Clock,
        ScreenLayout::Minimal,
        ScreenLayout::Bars,
        ScreenLayout::Waveform,
        ScreenLayout::CustomText
    };
}

std::string ScreenLayoutManager::GetName(ScreenLayout layout) {
    switch (layout) {
        case ScreenLayout::Stats: return "Stats";
        case ScreenLayout::Clock: return "Clock";
        case ScreenLayout::Minimal: return "Minimal";
        case ScreenLayout::Bars: return "Bars";
        case ScreenLayout::Waveform: return "Waveform";
        case ScreenLayout::CustomText: return "Custom Text";
    }
    return "Unknown";
}

static std::vector<uint8_t> RenderStats(const SystemStats& stats) {
    return ScreenRenderer::RenderStats(stats);
}

static std::vector<uint8_t> RenderClock(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 12, 12, 16);

    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);

    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%H:%M");
    DrawText(frame, 90, 80, timeStr.str(), 220, 220, 230);

    std::ostringstream dateStr;
    dateStr << std::put_time(&tm, "%Y-%m-%d");
    DrawText(frame, 70, 110, dateStr.str(), 140, 140, 150);

    DrawText(frame, 16, 180, "CPU", 160, 160, 170);
    DrawText(frame, 80, 180, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 200, 200, 210);

    return frame;
}

static std::vector<uint8_t> RenderMinimal(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 8, 8, 10);

    DrawText(frame, 40, 90, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 180, 180, 190);
    DrawText(frame, 160, 90, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 180, 180, 190);
    DrawText(frame, 100, 140, std::to_string(stats.pumpRpm), 140, 140, 150);

    return frame;
}

static std::vector<uint8_t> RenderBars(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 16, 16, 20);

    auto drawBar = [&](int y, float percent, const std::string& label) {
        DrawText(frame, 16, y, label, 160, 160, 170);
        int barW = static_cast<int>(180 * (percent / 100.0f));
        FillRect(frame, 80, y, barW, 12, 114, 140, 217);
        DrawText(frame, 270, y, std::to_string(static_cast<int>(percent)) + "%", 180, 180, 190);
    };

    drawBar(40, stats.cpuUsagePercent, "CPU");
    drawBar(80, stats.gpuUsagePercent, "GPU");
    drawBar(120, stats.cpuTempC, "CTMP");
    drawBar(160, stats.gpuTempC, "GTMP");

    return frame;
}

static std::vector<uint8_t> RenderWaveform(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 10, 10, 14);

    static float phase = 0.0f;
    phase += 0.1f;

    for (int x = 0; x < ScreenRenderer::Width; ++x) {
        float cpu = std::sin(phase + x * 0.05f) * (stats.cpuUsagePercent / 100.0f);
        float gpu = std::sin(phase * 0.8f + x * 0.04f) * (stats.gpuUsagePercent / 100.0f);
        int yCpu = 120 + static_cast<int>(cpu * 40);
        int yGpu = 120 + static_cast<int>(gpu * 40);
        SetPixel(frame, x, yCpu, 114, 140, 217);
        SetPixel(frame, x, yGpu, 180, 120, 200);
    }

    DrawText(frame, 16, 20, "CPU/GPU", 160, 160, 170);
    return frame;
}

static std::vector<uint8_t> RenderCustomText(const SystemStats& stats, const std::string& text) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);

    DrawText(frame, 20, 100, text.empty() ? "ClosedRGB" : text, 200, 200, 210);
    DrawText(frame, 20, 140, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 140, 140, 150);

    return frame;
}

std::vector<uint8_t> ScreenLayoutManager::Render(ScreenLayout layout, const SystemStats& stats,
                                                 const std::string& customText) {
    switch (layout) {
        case ScreenLayout::Stats: return RenderStats(stats);
        case ScreenLayout::Clock: return RenderClock(stats);
        case ScreenLayout::Minimal: return RenderMinimal(stats);
        case ScreenLayout::Bars: return RenderBars(stats);
        case ScreenLayout::Waveform: return RenderWaveform(stats);
        case ScreenLayout::CustomText: return RenderCustomText(stats, customText);
    }
    return RenderStats(stats);
}
