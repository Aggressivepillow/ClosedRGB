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
                     const std::string& text, uint8_t r, uint8_t g, uint8_t b,
                     float scale = 1.0f) {
    int spacing = static_cast<int>(6 * scale);
    int cx = x;
    for (char c : text) {
        if (c == ' ') { cx += spacing; continue; }
        int w = static_cast<int>(5 * scale);
        int h = static_cast<int>(8 * scale);
        FillRect(frame, cx, y, w, h, r, g, b);
        cx += spacing;
    }
}

static std::string MetricValue(Metric m, const SystemStats& s) {
    auto i = [](float v) { return std::to_string(static_cast<int>(v)); };
    switch (m) {
        case Metric::CpuTemp: return i(s.cpuTempC) + "C";
        case Metric::CpuUsage: return i(s.cpuUsagePercent) + "%";
        case Metric::CpuClock: return i(s.cpuClockMHz) + "MHz";
        case Metric::GpuTemp: return i(s.gpuTempC) + "C";
        case Metric::GpuUsage: return i(s.gpuUsagePercent) + "%";
        case Metric::GpuClock: return i(s.gpuClockMHz) + "MHz";
        case Metric::RamUsage: return i(s.ramUsagePercent) + "%";
        case Metric::RamTemp: return i(s.ramTempC) + "C";
        case Metric::RamClock: return i(s.ramClockMHz) + "MHz";
        case Metric::LiquidTemp: return i(s.liquidTempC) + "C";
        case Metric::PumpRpm: return std::to_string(s.pumpRpm) + "rpm";
        case Metric::Fps: return i(s.fps);
    }
    return "";
}

static void ApplyVariantStyle(ScreenStyle& style, ROGVariant variant) {
    switch (variant) {
        case ROGVariant::Classic:
            style.logoText = "ROG";
            style.bgR = 8; style.bgG = 8; style.bgB = 16;
            break;
        case ROGVariant::Minimal:
            style.logoText = "";
            style.bgR = 12; style.bgG = 12; style.bgB = 18;
            break;
        case ROGVariant::Neon:
            style.logoText = "NEON";
            style.bgR = 4; style.bgG = 2; style.bgB = 12;
            break;
        case ROGVariant::DarkGrid:
            style.logoText = "GRID";
            style.bgR = 2; style.bgG = 2; style.bgB = 6;
            break;
        case ROGVariant::Soft:
            style.logoText = "SOFT";
            style.bgR = 18; style.bgG = 16; style.bgB = 28;
            break;
        case ROGVariant::Cyberpunk:
            style.logoText = "CYBER";
            style.bgR = 12; style.bgG = 2; style.bgB = 20;
            break;
        case ROGVariant::NightCity:
            style.logoText = "NIGHT";
            style.bgR = 6; style.bgG = 0; style.bgB = 16;
            break;
        case ROGVariant::Glitch:
            style.logoText = "GLITCH";
            style.bgR = 16; style.bgG = 0; style.bgB = 24;
            break;
    }
}

static std::vector<uint8_t> RenderROGGrid(const SystemStats& stats, const ScreenStyle& style) {
    ScreenStyle s = style;
    ApplyVariantStyle(s, s.rogVariant);

    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, s.bgR, s.bgG, s.bgB);

    // Grid lines
    uint8_t gridR = static_cast<uint8_t>(s.bgR + 40);
    uint8_t gridG = static_cast<uint8_t>(s.bgG + 20);
    uint8_t gridB = static_cast<uint8_t>(s.bgB + 60);
    if (s.rogVariant == ROGVariant::Cyberpunk || s.rogVariant == ROGVariant::NightCity || s.rogVariant == ROGVariant::Glitch) {
        gridR = 255; gridG = 0; gridB = 180;  // hot pink grid
    }
    for (int x = 0; x < ScreenRenderer::Width; x += 80) {
        FillRect(frame, x, 0, 1, ScreenRenderer::Height, gridR, gridG, gridB);
    }
    for (int y = 0; y < ScreenRenderer::Height; y += 60) {
        FillRect(frame, 0, y, ScreenRenderer::Width, 1, gridR, gridG, gridB);
    }

    // Accent colors for cyberpunk
    uint8_t accentR = 0, accentG = 255, accentB = 255;  // cyan
    uint8_t textR = 255, textG = 0, textB = 180;        // magenta
    if (s.rogVariant == ROGVariant::NightCity) {
        accentR = 255; accentG = 40; accentB = 120;
        textR = 0; textG = 255; textB = 200;
    }
    if (s.rogVariant == ROGVariant::Glitch) {
        accentR = 255; accentG = 0; accentB = 80;
        textR = 0; textG = 255; textB = 255;
    }

    // Top-left: CPU temp
    FillRect(frame, 8, 8, 140, 18, accentR / 2, accentG / 2, accentB / 2);
    DrawText(frame, 16, 10, "CPU", accentR, accentG, accentB, 0.9f);
    DrawText(frame, 16, 32, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, 1.6f);

    // Date/time
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);
    std::ostringstream dateStr;
    dateStr << std::put_time(&tm, "%m/%d/%Y");
    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%I:%M:%S %p");
    DrawText(frame, 16, 70, dateStr.str(), 180, 180, 220, 0.7f);
    DrawText(frame, 16, 82, timeStr.str(), 180, 180, 220, 0.7f);

    // Top-right: GPU clock
    DrawText(frame, 170, 16, "GPU", textR, textG, textB, 0.9f);
    DrawText(frame, 170, 40, std::to_string(static_cast<int>(stats.gpuClockMHz)) + " MHz", 255, 255, 255, 1.3f);

    // Middle-right: Memory clock
    DrawText(frame, 170, 90, "Memory", textR, textG, textB, 0.9f);
    DrawText(frame, 170, 114, std::to_string(static_cast<int>(stats.ramClockMHz)) + " MHz", 255, 255, 255, 1.3f);

    // Bottom-left: CPU clock
    FillRect(frame, 8, 150, 140, 18, accentR / 2, accentG / 2, accentB / 2);
    DrawText(frame, 16, 152, "CPU", accentR, accentG, accentB, 0.9f);
    DrawText(frame, 16, 176, std::to_string(static_cast<int>(stats.cpuClockMHz)) + " MHz", 255, 255, 255, 1.4f);

    // Bottom-right: FPS
    DrawText(frame, 170, 156, "FPS", textR, textG, textB, 0.9f);
    DrawText(frame, 170, 180, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, 1.5f);

    // Logo
    if (!s.logoText.empty()) {
        DrawText(frame, 16, 120, s.logoText, accentR, accentG, accentB, 1.0f);
    }

    return frame;
}

std::vector<ScreenLayout> ScreenLayoutManager::GetAvailable() {
    return {
        ScreenLayout::Stats, ScreenLayout::Clock, ScreenLayout::Minimal,
        ScreenLayout::Bars, ScreenLayout::Waveform, ScreenLayout::CustomText,
        ScreenLayout::CustomMix, ScreenLayout::Gauges, ScreenLayout::Dials,
        ScreenLayout::ROGGrid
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
        case ScreenLayout::Gauges: return "Gauges";
        case ScreenLayout::Dials: return "Dials";
        case ScreenLayout::ROGGrid: return "ROG Grid";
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

std::vector<FontStyle> ScreenLayoutManager::GetFonts() {
    return {FontStyle::Block, FontStyle::Thin, FontStyle::Bold, FontStyle::Pixel, FontStyle::Wide, FontStyle::Tall, FontStyle::FreeFontMode};
}

std::vector<GaugeStyle> ScreenLayoutManager::GetGauges() {
    return {GaugeStyle::Arc, GaugeStyle::Circle, GaugeStyle::Bar, GaugeStyle::Radial, GaugeStyle::Needle};
}

std::string ScreenLayoutManager::GetGaugeName(GaugeStyle g) {
    switch (g) {
        case GaugeStyle::Arc: return "Arc";
        case GaugeStyle::Circle: return "Circle";
        case GaugeStyle::Bar: return "Bar";
        case GaugeStyle::Radial: return "Radial";
        case GaugeStyle::Needle: return "Needle";
    }
    return "Arc";
}

std::vector<ROGVariant> ScreenLayoutManager::GetROGVariants() {
    return {
        ROGVariant::Classic, ROGVariant::Minimal, ROGVariant::Neon,
        ROGVariant::DarkGrid, ROGVariant::Soft,
        ROGVariant::Cyberpunk, ROGVariant::NightCity, ROGVariant::Glitch
    };
}

std::string ScreenLayoutManager::GetROGVariantName(ROGVariant v) {
    switch (v) {
        case ROGVariant::Classic: return "Classic";
        case ROGVariant::Minimal: return "Minimal";
        case ROGVariant::Neon: return "Neon";
        case ROGVariant::DarkGrid: return "Dark Grid";
        case ROGVariant::Soft: return "Soft";
        case ROGVariant::Cyberpunk: return "Cyberpunk";
        case ROGVariant::NightCity: return "Night City";
        case ROGVariant::Glitch: return "Glitch";
    }
    return "Classic";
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

std::vector<uint8_t> ScreenLayoutManager::Render(ScreenLayout layout, const SystemStats& stats,
                                                 const std::string& customText,
                                                 const std::set<Metric>& selected,
                                                 const ScreenStyle& style) {
    if (layout == ScreenLayout::ROGGrid) {
        return RenderROGGrid(stats, style);
    }

    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    const float scale = style.fontScale > 0.0f ? style.fontScale : 1.0f;
    DrawText(frame, 20, 40, ScreenLayoutManager::GetName(layout), 180, 180, 190, 1.2f * scale);

    if (layout == ScreenLayout::CustomText) {
        DrawText(frame, 20, 90, customText.empty() ? "ClosedRGB" : customText,
                 255, 255, 255, 1.5f * scale);
        return frame;
    }

    if (layout == ScreenLayout::CustomMix && !selected.empty()) {
        int y = 80;
        const int step = static_cast<int>(26 * scale);
        for (Metric m : selected) {
            if (y > ScreenRenderer::Height - 20) break;
            DrawText(frame, 20, y, ScreenLayoutManager::GetMetricName(m) + " " + MetricValue(m, stats),
                     255, 255, 255, scale);
            y += step;
        }
        return frame;
    }

    // Other layouts are not designed yet; show the two headline numbers.
    DrawText(frame, 20, 80, "CPU " + std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, scale);
    DrawText(frame, 20, 110, "FPS " + std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, scale);
    return frame;
}
