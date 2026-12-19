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
    }
}

static std::vector<uint8_t> RenderROGGrid(const SystemStats& stats, const ScreenStyle& style) {
    ScreenStyle s = style;
    ApplyVariantStyle(s, s.rogVariant);

    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, s.bgR, s.bgG, s.bgB);

    // Grid lines
    uint8_t gridR = static_cast<uint8_t>(s.bgR + 30);
    uint8_t gridG = static_cast<uint8_t>(s.bgG + 30);
    uint8_t gridB = static_cast<uint8_t>(s.bgB + 40);
    for (int x = 0; x < ScreenRenderer::Width; x += 80) {
        FillRect(frame, x, 0, 1, ScreenRenderer::Height, gridR, gridG, gridB);
    }
    for (int y = 0; y < ScreenRenderer::Height; y += 60) {
        FillRect(frame, 0, y, ScreenRenderer::Width, 1, gridR, gridG, gridB);
    }

    // Top-left: CPU temp
    FillRect(frame, 8, 8, 140, 18, 40, 80, 160);
    DrawText(frame, 16, 10, "CPU", 200, 220, 255, 0.9f);
    DrawText(frame, 16, 32, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, 1.6f);

    // Date/time
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);
    std::ostringstream dateStr;
    dateStr << std::put_time(&tm, "%m/%d/%Y");
    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%I:%M:%S %p");
    DrawText(frame, 16, 70, dateStr.str(), 140, 160, 200, 0.7f);
    DrawText(frame, 16, 82, timeStr.str(), 140, 160, 200, 0.7f);

    // Top-right: GPU clock
    DrawText(frame, 170, 16, "GPU", 180, 180, 200, 0.9f);
    DrawText(frame, 170, 40, std::to_string(static_cast<int>(stats.gpuClockMHz)) + " MHz", 255, 255, 255, 1.3f);

    // Middle-right: Memory clock
    DrawText(frame, 170, 90, "Memory", 180, 180, 200, 0.9f);
    DrawText(frame, 170, 114, std::to_string(static_cast<int>(stats.ramClockMHz)) + " MHz", 255, 255, 255, 1.3f);

    // Bottom-left: CPU clock
    FillRect(frame, 8, 150, 140, 18, 40, 80, 160);
    DrawText(frame, 16, 152, "CPU", 200, 220, 255, 0.9f);
    DrawText(frame, 16, 176, std::to_string(static_cast<int>(stats.cpuClockMHz)) + " MHz", 255, 255, 255, 1.4f);

    // Bottom-right: FPS
    DrawText(frame, 170, 156, "FPS", 180, 180, 200, 0.9f);
    DrawText(frame, 170, 180, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, 1.5f);

    // Custom logo
    if (!s.logoText.empty()) {
        uint8_t logoR = 160, logoG = 100, logoB = 200;
        if (s.rogVariant == ROGVariant::Neon) { logoR = 0; logoG = 255; logoB = 200; }
        if (s.rogVariant == ROGVariant::Soft) { logoR = 180; logoG = 160; logoB = 220; }
        DrawText(frame, 16, 120, s.logoText, logoR, logoG, logoB, 0.9f);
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
    return {ROGVariant::Classic, ROGVariant::Minimal, ROGVariant::Neon, ROGVariant::DarkGrid, ROGVariant::Soft};
}

std::string ScreenLayoutManager::GetROGVariantName(ROGVariant v) {
    switch (v) {
        case ROGVariant::Classic: return "Classic";
        case ROGVariant::Minimal: return "Minimal";
        case ROGVariant::Neon: return "Neon";
        case ROGVariant::DarkGrid: return "Dark Grid";
        case ROGVariant::Soft: return "Soft";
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
    DrawText(frame, 20, 40, ScreenLayoutManager::GetName(layout), 180, 180, 190, 1.2f);
    DrawText(frame, 20, 80, "CPU " + std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 255, 255, 255, 1.0f);
    DrawText(frame, 20, 110, "FPS " + std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, 1.0f);
    return frame;
}
