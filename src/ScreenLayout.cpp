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
        ScreenLayout::CustomText,
        ScreenLayout::CustomMix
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
        case ScreenLayout::CustomMix: return "Custom Mix";
    }
    return "Unknown";
}

std::string ScreenLayoutManager::GetMetricName(Metric m) {
    switch (m) {
        case Metric::CpuTemp: return "CPU Temp";
        case Metric::CpuUsage: return "CPU Usage";
        case Metric::CpuClock: return "CPU Clock";
        case Metric::GpuTemp: return "GPU Temp";
        case Metric::GpuUsage: return "GPU Usage";
        case Metric::GpuClock: return "GPU Clock";
        case Metric::RamUsage: return "RAM Usage";
        case Metric::RamTemp: return "RAM Temp";
        case Metric::RamClock: return "RAM Clock";
        case Metric::LiquidTemp: return "Liquid Temp";
        case Metric::PumpRpm: return "Pump RPM";
        case Metric::Fps: return "FPS";
    }
    return "?";
}

static std::string FormatMetric(Metric m, const SystemStats& s) {
    std::ostringstream oss;
    switch (m) {
        case Metric::CpuTemp: oss << static_cast<int>(s.cpuTempC) << "C"; break;
        case Metric::CpuUsage: oss << static_cast<int>(s.cpuUsagePercent) << "%"; break;
        case Metric::CpuClock: oss << static_cast<int>(s.cpuClockMHz) << "MHz"; break;
        case Metric::GpuTemp: oss << static_cast<int>(s.gpuTempC) << "C"; break;
        case Metric::GpuUsage: oss << static_cast<int>(s.gpuUsagePercent) << "%"; break;
        case Metric::GpuClock: oss << static_cast<int>(s.gpuClockMHz) << "MHz"; break;
        case Metric::RamUsage: oss << static_cast<int>(s.ramUsagePercent) << "%"; break;
        case Metric::RamTemp: oss << static_cast<int>(s.ramTempC) << "C"; break;
        case Metric::RamClock: oss << static_cast<int>(s.ramClockMHz) << "MHz"; break;
        case Metric::LiquidTemp: oss << static_cast<int>(s.liquidTempC) << "C"; break;
        case Metric::PumpRpm: oss << s.pumpRpm << "rpm"; break;
        case Metric::Fps: oss << static_cast<int>(s.fps) << "fps"; break;
    }
    return oss.str();
}

static std::vector<uint8_t> RenderCustomMix(const SystemStats& stats, const std::set<Metric>& selected) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);

    FillRect(frame, 0, 0, ScreenRenderer::Width, 24, 114, 140, 217);
    DrawText(frame, 12, 8, "Custom", 20, 20, 24);

    int y = 40;
    for (Metric m : selected) {
        if (y > ScreenRenderer::Height - 20) break;
        DrawText(frame, 16, y, ScreenLayoutManager::GetMetricName(m), 160, 160, 170);
        DrawText(frame, 140, y, FormatMetric(m, stats), 220, 220, 230);
        y += 28;
    }

    if (selected.empty()) {
        DrawText(frame, 40, 100, "Select metrics", 140, 140, 150);
    }

    return frame;
}

// Keep the existing layout renders (simplified for brevity in this update)
static std::vector<uint8_t> RenderStats(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 18, 18, 22);
    FillRect(frame, 0, 0, ScreenRenderer::Width, 28, 114, 140, 217);
    DrawText(frame, 12, 10, "Stats", 20, 20, 24);

    int y = 50;
    DrawText(frame, 16, y, "CPU", 180, 180, 190);
    DrawText(frame, 70, y, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255);
    DrawText(frame, 130, y, std::to_string(static_cast<int>(stats.cpuClockMHz)) + "MHz", 180, 180, 190);

    y += 32;
    DrawText(frame, 16, y, "GPU", 180, 180, 190);
    DrawText(frame, 70, y, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 255, 255, 255);
    DrawText(frame, 130, y, std::to_string(static_cast<int>(stats.gpuClockMHz)) + "MHz", 180, 180, 190);

    y += 32;
    DrawText(frame, 16, y, "RAM", 180, 180, 190);
    DrawText(frame, 70, y, std::to_string(static_cast<int>(stats.ramUsagePercent)) + "%", 255, 255, 255);
    DrawText(frame, 130, y, std::to_string(static_cast<int>(stats.ramTempC)) + "C", 180, 180, 190);

    y += 32;
    DrawText(frame, 16, y, "FPS", 180, 180, 190);
    DrawText(frame, 70, y, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255);

    return frame;
}

static std::vector<uint8_t> RenderClock(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 12, 12, 16);

    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);

    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%H:%M");
    DrawText(frame, 90, 70, timeStr.str(), 220, 220, 230);

    DrawText(frame, 16, 140, "CPU", 160, 160, 170);
    DrawText(frame, 70, 140, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 200, 200, 210);
    DrawText(frame, 16, 170, "FPS", 160, 160, 170);
    DrawText(frame, 70, 170, std::to_string(static_cast<int>(stats.fps)), 200, 200, 210);

    return frame;
}

static std::vector<uint8_t> RenderMinimal(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 8, 8, 10);
    DrawText(frame, 30, 80, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 180, 180, 190);
    DrawText(frame, 150, 80, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 180, 180, 190);
    DrawText(frame, 90, 120, std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150);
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
    drawBar(70, stats.gpuUsagePercent, "GPU");
    drawBar(100, stats.ramUsagePercent, "RAM");
    drawBar(130, stats.cpuTempC, "CT");
    drawBar(160, stats.gpuTempC, "GT");

    return frame;
}

static std::vector<uint8_t> RenderWaveform(const SystemStats& stats) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 10, 10, 14);
    DrawText(frame, 16, 20, "Usage", 160, 160, 170);
    DrawText(frame, 16, 200, std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150);
    return frame;
}

static std::vector<uint8_t> RenderCustomText(const SystemStats& stats, const std::string& text) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    DrawText(frame, 20, 90, text.empty() ? "ClosedRGB" : text, 200, 200, 210);
    DrawText(frame, 20, 130, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 140, 140, 150);
    DrawText(frame, 20, 160, std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150);
    return frame;
}

std::vector<uint8_t> ScreenLayoutManager::Render(ScreenLayout layout, const SystemStats& stats,
                                                 const std::string& customText,
                                                 const std::set<Metric>& selected) {
    switch (layout) {
        case ScreenLayout::Stats: return RenderStats(stats);
        case ScreenLayout::Clock: return RenderClock(stats);
        case ScreenLayout::Minimal: return RenderMinimal(stats);
        case ScreenLayout::Bars: return RenderBars(stats);
        case ScreenLayout::Waveform: return RenderWaveform(stats);
        case ScreenLayout::CustomText: return RenderCustomText(stats, customText);
        case ScreenLayout::CustomMix: return RenderCustomMix(stats, selected);
    }
    return RenderStats(stats);
}
