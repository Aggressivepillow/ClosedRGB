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

static void DrawChar(std::vector<uint8_t>& frame, int x, int y, char c,
                     uint8_t r, uint8_t g, uint8_t b, FontStyle font, float scale) {
    int w = static_cast<int>(4 * scale);
    int h = static_cast<int>(7 * scale);

    switch (font) {
        case FontStyle::Thin:
            w = static_cast<int>(2 * scale);
            h = static_cast<int>(8 * scale);
            break;
        case FontStyle::Bold:
            w = static_cast<int>(6 * scale);
            h = static_cast<int>(8 * scale);
            break;
        case FontStyle::Pixel:
            w = static_cast<int>(5 * scale);
            h = static_cast<int>(5 * scale);
            break;
        case FontStyle::Wide:
            w = static_cast<int>(7 * scale);
            h = static_cast<int>(6 * scale);
            break;
        case FontStyle::Tall:
            w = static_cast<int>(3 * scale);
            h = static_cast<int>(10 * scale);
            break;
        case FontStyle::FreeFontMode:
            w = static_cast<int>(5 * scale);
            h = static_cast<int>(7 * scale);
            break;
        case FontStyle::Block:
        default:
            break;
    }

    if (c == ' ') return;
    FillRect(frame, x, y, w, h, r, g, b);
}

static void DrawText(std::vector<uint8_t>& frame, int x, int y,
                     const std::string& text, uint8_t r, uint8_t g, uint8_t b,
                     const ScreenStyle& style) {
    int spacing = static_cast<int>(6 * style.fontScale);
    switch (style.font) {
        case FontStyle::Thin: spacing = static_cast<int>(4 * style.fontScale); break;
        case FontStyle::Bold: spacing = static_cast<int>(8 * style.fontScale); break;
        case FontStyle::Pixel: spacing = static_cast<int>(6 * style.fontScale); break;
        case FontStyle::Wide: spacing = static_cast<int>(9 * style.fontScale); break;
        case FontStyle::Tall: spacing = static_cast<int>(5 * style.fontScale); break;
        case FontStyle::FreeFontMode: spacing = static_cast<int>(7 * style.fontScale); break;
        default: break;
    }

    int cx = x;
    for (char c : text) {
        DrawChar(frame, cx, y, c, r, g, b, style.font, style.fontScale);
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

std::vector<FontStyle> ScreenLayoutManager::GetFonts() {
    return {
        FontStyle::Block,
        FontStyle::Thin,
        FontStyle::Bold,
        FontStyle::Pixel,
        FontStyle::Wide,
        FontStyle::Tall,
        FontStyle::FreeFontMode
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

std::string ScreenLayoutManager::GetFontName(FontStyle font) {
    switch (font) {
        case FontStyle::Block: return "Block";
        case FontStyle::Thin: return "Thin";
        case FontStyle::Bold: return "Bold";
        case FontStyle::Pixel: return "Pixel";
        case FontStyle::Wide: return "Wide";
        case FontStyle::Tall: return "Tall";
        case FontStyle::FreeFontMode: return "Free Font";
    }
    return "Block";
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
    DrawText(frame, 12, static_cast<int>(6 * scale), "Custom", 20, 20, 24, style);

    int y = headerH + static_cast<int>(12 * scale);
    int lineH = static_cast<int>(28 * scale);
    for (Metric m : selected) {
        if (y > ScreenRenderer::Height - lineH) break;
        DrawText(frame, 16, y, ScreenLayoutManager::GetMetricName(m), 160, 160, 170, style);
        DrawText(frame, static_cast<int>(140 * scale), y, FormatMetric(m, stats), 220, 220, 230, style);
        y += lineH;
    }

    if (selected.empty()) {
        DrawText(frame, 40, 100, "Select metrics", 140, 140, 150, style);
    }

    return frame;
}

static std::vector<uint8_t> RenderStats(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 18, 18, 22);
    float scale = style.fontScale;
    int headerH = static_cast<int>(28 * scale);
    FillRect(frame, 0, 0, ScreenRenderer::Width, headerH, 114, 140, 217);
    DrawText(frame, 12, static_cast<int>(10 * scale), "Stats", 20, 20, 24, style);

    int y = headerH + static_cast<int>(20 * scale);
    int lineH = static_cast<int>(32 * scale);
    DrawText(frame, 16, y, "CPU", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, style);
    DrawText(frame, static_cast<int>(130 * scale), y, std::to_string(static_cast<int>(stats.cpuClockMHz)) + "MHz", 180, 180, 190, style);

    y += lineH;
    DrawText(frame, 16, y, "GPU", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 255, 255, 255, style);
    DrawText(frame, static_cast<int>(130 * scale), y, std::to_string(static_cast<int>(stats.gpuClockMHz)) + "MHz", 180, 180, 190, style);

    y += lineH;
    DrawText(frame, 16, y, "RAM", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.ramUsagePercent)) + "%", 255, 255, 255, style);

    y += lineH;
    DrawText(frame, 16, y, "FPS", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, style);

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
    ScreenStyle big = style;
    big.fontScale *= 1.4f;
    DrawText(frame, 90, static_cast<int>(70 * scale), timeStr.str(), 220, 220, 230, big);

    DrawText(frame, 16, static_cast<int>(140 * scale), "CPU", 160, 160, 170, style);
    DrawText(frame, static_cast<int>(70 * scale), static_cast<int>(140 * scale),
             std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 200, 200, 210, style);
    DrawText(frame, 16, static_cast<int>(170 * scale), "FPS", 160, 160, 170, style);
    DrawText(frame, static_cast<int>(70 * scale), static_cast<int>(170 * scale),
             std::to_string(static_cast<int>(stats.fps)), 200, 200, 210, style);

    return frame;
}

static std::vector<uint8_t> RenderMinimal(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 8, 8, 10);
    float scale = style.fontScale;
    DrawText(frame, 30, static_cast<int>(80 * scale),
             std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 180, 180, 190, style);
    DrawText(frame, 150, static_cast<int>(80 * scale),
             std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 180, 180, 190, style);
    DrawText(frame, 90, static_cast<int>(120 * scale),
             std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, style);
    return frame;
}

static std::vector<uint8_t> RenderBars(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 16, 16, 20);
    float scale = style.fontScale;

    auto drawBar = [&](int y, float percent, const std::string& label) {
        DrawText(frame, 16, y, label, 160, 160, 170, style);
        int barW = static_cast<int>(180 * (percent / 100.0f));
        FillRect(frame, static_cast<int>(80 * scale), y, barW, static_cast<int>(12 * scale), 114, 140, 217);
        DrawText(frame, 270, y, std::to_string(static_cast<int>(percent)) + "%", 180, 180, 190, style);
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
    DrawText(frame, 16, 20, "Usage", 160, 160, 170, style);
    DrawText(frame, 16, 200, std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, style);
    return frame;
}

static std::vector<uint8_t> RenderCustomText(const SystemStats& stats, const std::string& text,
                                             const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    float scale = style.fontScale;
    DrawText(frame, 20, static_cast<int>(90 * scale),
             text.empty() ? "ClosedRGB" : text, 200, 200, 210, style);
    DrawText(frame, 20, static_cast<int>(130 * scale),
             std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 140, 140, 150, style);
    DrawText(frame, 20, static_cast<int>(160 * scale),
             std::to_string(static_cast<int>(stats.fps)) + "fps", 140, 140, 150, style);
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
