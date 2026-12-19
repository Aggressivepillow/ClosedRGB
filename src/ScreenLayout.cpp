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

static void DrawTextScaled(std::vector<uint8_t>& frame, int x, int y,
                           const std::string& text, uint8_t r, uint8_t g, uint8_t b,
                           float scale) {
    int charW = static_cast<int>(4 * scale);
    int charH = static_cast<int>(7 * scale);
    int spacing = static_cast<int>(6 * scale);
    int cx = x;
    for (char c : text) {
        if (c == ' ') { cx += spacing; continue; }
        FillRect(frame, cx, y, charW, charH, r, g, b);
        cx += spacing;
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
        case Metric::Fps: return "Game FPS";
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

static std::vector<uint8_t> RenderCustomMix(const SystemStats& stats, const std::set<Metric>& selected,
                                            const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);

    float scale = style.fontScale;
    int headerH = static_cast<int>(24 * scale);
    FillRect(frame, 0, 0, ScreenRenderer::Width, headerH, 114, 140, 217);
    DrawTextScaled(frame, 12, static_cast<int>(6 * scale), "Custom", 20, 20, 24, scale);

    int y = headerH + static_cast<int>(12 * scale);
    int lineH = static_cast<int>(28 * scale);
    for (Metric m : selected) {
        if (y > ScreenRenderer::Height - lineH) break;
        DrawTextScaled(frame, 16, y, ScreenLayoutManager::GetMetricName(m), 160, 160, 170, scale);
        DrawTextScaled(frame, static_cast<int>(140 * scale), y, FormatMetric(m, stats), 220, 220, 230, scale);
        y += lineH;
    }

    if (selected.empty()) {
        DrawTextScaled(frame, 40, 100, "Select metrics", 140, 140, 150, scale);
    }

    return frame;
}

static std::vector<uint8_t> RenderStats(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 18, 18, 22);
    float scale = style.fontScale;
    int headerH = static_cast<int>(28 * scale);
    FillRect(frame, 0, 0, ScreenRenderer::Width, headerH, 114, 140, 217);
    DrawTextScaled(frame, 12, static_cast<int>(10 * scale), "Stats", 20, 20, 24, scale);

    int y = headerH + static_cast<int>(20 * scale);
    int lineH = static_cast<int>(32 * scale);
    DrawTextScaled(frame, 16, y, "CPU", 180, 180, 190, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, scale);
    DrawTextScaled(frame, static_cast<int>(130 * scale), y, std::to_string(static_cast<int>(stats.cpuClockMHz)) + "MHz", 180, 180, 190, scale);

    y += lineH;
    DrawTextScaled(frame, 16, y, "GPU", 180, 180, 190, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 255, 255, 255, scale);
    DrawTextScaled(frame, static_cast<int>(130 * scale), y, std::to_string(static_cast<int>(stats.gpuClockMHz)) + "MHz", 180, 180, 190, scale);

    y += lineH;
    DrawTextScaled(frame, 16, y, "RAM", 180, 180, 190, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.ramUsagePercent)) + "%", 255, 255, 255, scale);

    y += lineH;
    DrawTextScaled(frame, 16, y, "FPS", 180, 180, 190, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, scale);

    return frame;
}

static std::vector<uint8_t> RenderClock(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 12, 12, 16);
    float scale = style.fontScale;

    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);

    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%H:%M");
    DrawTextScaled(frame, 90, static_cast<int>(70 * scale), timeStr.str(), 220, 220, 230, scale * 1.4f);

    DrawTextScaled(frame, 16, static_cast<int>(140 * scale), "CPU", 160, 160, 170, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), static_cast<int>(140 * scale),
                   std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 200, 200, 210, scale);
    DrawTextScaled(frame, 16, static_cast<int>(170 * scale), "FPS", 160, 160, 170, scale);
    DrawTextScaled(frame, static_cast<int>(70 * scale), static_cast<int>(170 * scale),
                   std::to_string(static_cast<int>(stats.fps)), 200, 200, 210, scale);

    return frame;
}

static std::vector<uint8_t> RenderMinimal(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 8, 8, 10);
    float scale = style.fontScale;
    DrawTextScaled(frame, 30, static_cast<int>(80 * scale),
                   std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 180, 180, 190, scale);
    DrawTextScaled(frame, 150, static_cast<int>(80 * scale),
                   std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 180, 180, 190, scale);
    DrawTextScaled(frame, 90, static_cast<int>(120 * scale),
                   std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, scale);
    return frame;
}

static std::vector<uint8_t> RenderBars(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 16, 16, 20);
    float scale = style.fontScale;

    auto drawBar = [&](int y, float percent, const std::string& label) {
        DrawTextScaled(frame, 16, y, label, 160, 160, 170, scale);
        int barW = static_cast<int>(180 * (percent / 100.0f));
        FillRect(frame, static_cast<int>(80 * scale), y, barW, static_cast<int>(12 * scale), 114, 140, 217);
        DrawTextScaled(frame, 270, y, std::to_string(static_cast<int>(percent)) + "%", 180, 180, 190, scale);
    };

    int base = static_cast<int>(40 * scale);
    int step = static_cast<int>(30 * scale);
    drawBar(base, stats.cpuUsagePercent, "CPU");
    drawBar(base + step, stats.gpuUsagePercent, "GPU");
    drawBar(base + step * 2, stats.ramUsagePercent, "RAM");
    drawBar(base + step * 3, stats.cpuTempC, "CT");
    drawBar(base + step * 4, stats.gpuTempC, "GT");

    return frame;
}

static std::vector<uint8_t> RenderWaveform(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 10, 10, 14);
    float scale = style.fontScale;
    DrawTextScaled(frame, 16, 20, "Usage", 160, 160, 170, scale);
    DrawTextScaled(frame, 16, 200, std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, scale);
    return frame;
}

static std::vector<uint8_t> RenderCustomText(const SystemStats& stats, const std::string& text,
                                             const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    float scale = style.fontScale;
    DrawTextScaled(frame, 20, static_cast<int>(90 * scale),
                   text.empty() ? "ClosedRGB" : text, 200, 200, 210, scale);
    DrawTextScaled(frame, 20, static_cast<int>(130 * scale),
                   std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 140, 140, 150, scale);
    DrawTextScaled(frame, 20, static_cast<int>(160 * scale),
                   std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, scale);
    return frame;
}

std::vector<uint8_t> ScreenLayoutManager::Render(ScreenLayout layout, const SystemStats& stats,
                                                 const std::string& customText,
                                                 const std::set<Metric>& selected,
                                                 const ScreenStyle& style) {
    switch (layout) {
        case ScreenLayout::Stats: return RenderStats(stats, style);
        case ScreenLayout::Clock: return RenderClock(stats, style);
        case ScreenLayout::Minimal: return RenderMinimal(stats, style);
        case ScreenLayout::Bars: return RenderBars(stats, style);
        case ScreenLayout::Waveform: return RenderWaveform(stats, style);
        case ScreenLayout::CustomText: return RenderCustomText(stats, customText, style);
        case ScreenLayout::CustomMix: return RenderCustomMix(stats, selected, style);
    }
    return RenderStats(stats, style);
}
