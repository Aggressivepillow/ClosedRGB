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

static void DrawCircle(std::vector<uint8_t>& frame, int cx, int cy, int r,
                       uint8_t cr, uint8_t cg, uint8_t cb) {
    for (int y = -r; y <= r; ++y) {
        for (int x = -r; x <= r; ++x) {
            if (x * x + y * y <= r * r) {
                SetPixel(frame, cx + x, cy + y, cr, cg, cb);
            }
        }
    }
}

static void DrawArc(std::vector<uint8_t>& frame, int cx, int cy, int radius,
                    float startAngle, float endAngle, uint8_t r, uint8_t g, uint8_t b) {
    const float step = 0.05f;
    for (float a = startAngle; a <= endAngle; a += step) {
        int x = cx + static_cast<int>(std::cos(a) * radius);
        int y = cy + static_cast<int>(std::sin(a) * radius);
        SetPixel(frame, x, y, r, g, b);
        SetPixel(frame, x + 1, y, r, g, b);
        SetPixel(frame, x, y + 1, r, g, b);
    }
}

static void DrawChar(std::vector<uint8_t>& frame, int x, int y, char c,
                     uint8_t r, uint8_t g, uint8_t b, FontStyle font, float scale) {
    int w = static_cast<int>(4 * scale);
    int h = static_cast<int>(7 * scale);
    if (c == ' ') return;
    FillRect(frame, x, y, w, h, r, g, b);
}

static void DrawText(std::vector<uint8_t>& frame, int x, int y,
                     const std::string& text, uint8_t r, uint8_t g, uint8_t b,
                     const ScreenStyle& style) {
    int spacing = static_cast<int>(6 * style.fontScale);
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
        ScreenLayout::CustomMix,
        ScreenLayout::Gauges,
        ScreenLayout::Dials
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

std::vector<GaugeStyle> ScreenLayoutManager::GetGauges() {
    return {
        GaugeStyle::Arc,
        GaugeStyle::Circle,
        GaugeStyle::Bar,
        GaugeStyle::Radial,
        GaugeStyle::Needle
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

static float MetricValue(Metric m, const SystemStats& s) {
    switch (m) {
        case Metric::CpuTemp: return s.cpuTempC / 100.0f;
        case Metric::CpuUsage: return s.cpuUsagePercent / 100.0f;
        case Metric::GpuTemp: return s.gpuTempC / 100.0f;
        case Metric::GpuUsage: return s.gpuUsagePercent / 100.0f;
        case Metric::RamUsage: return s.ramUsagePercent / 100.0f;
        case Metric::LiquidTemp: return s.liquidTempC / 60.0f;
        case Metric::Fps: return std::min(s.fps / 300.0f, 1.0f);
        default: return 0.5f;
    }
}

static void DrawGauge(std::vector<uint8_t>& frame, int cx, int cy, int radius,
                      float value, GaugeStyle style, const std::string& label,
                      const ScreenStyle& textStyle) {
    value = std::max(0.0f, std::min(1.0f, value));

    switch (style) {
        case GaugeStyle::Arc: {
            float start = 3.14159f * 0.75f;
            float end = 3.14159f * 2.25f;
            float angle = start + value * (end - start);
            DrawArc(frame, cx, cy, radius, start, end, 40, 40, 50);
            DrawArc(frame, cx, cy, radius, start, angle, 114, 140, 217);
            break;
        }
        case GaugeStyle::Circle: {
            DrawCircle(frame, cx, cy, radius, 30, 30, 36);
            int fillR = static_cast<int>(radius * value);
            DrawCircle(frame, cx, cy, fillR, 114, 140, 217);
            break;
        }
        case GaugeStyle::Bar: {
            int barH = radius * 2;
            int filled = static_cast<int>(barH * value);
            FillRect(frame, cx - 8, cy - radius, 16, barH, 40, 40, 50);
            FillRect(frame, cx - 8, cy + radius - filled, 16, filled, 114, 140, 217);
            break;
        }
        case GaugeStyle::Radial: {
            DrawCircle(frame, cx, cy, radius, 30, 30, 36);
            float angle = value * 6.28318f;
            int nx = cx + static_cast<int>(std::cos(angle) * radius * 0.7f);
            int ny = cy + static_cast<int>(std::sin(angle) * radius * 0.7f);
            FillRect(frame, nx - 3, ny - 3, 6, 6, 114, 140, 217);
            break;
        }
        case GaugeStyle::Needle: {
            DrawCircle(frame, cx, cy, radius, 30, 30, 36);
            float angle = 3.14159f * 0.75f + value * 3.14159f * 1.5f;
            int nx = cx + static_cast<int>(std::cos(angle) * radius);
            int ny = cy + static_cast<int>(std::sin(angle) * radius);
            for (int i = 0; i < radius; ++i) {
                int px = cx + static_cast<int>(std::cos(angle) * i);
                int py = cy + static_cast<int>(std::sin(angle) * i);
                SetPixel(frame, px, py, 220, 80, 80);
            }
            break;
        }
    }

    DrawText(frame, cx - 20, cy + radius + 6, label, 160, 160, 170, textStyle);
}

static std::vector<uint8_t> RenderGauges(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);

    DrawGauge(frame, 80, 90, 40, MetricValue(Metric::CpuUsage, stats), style.gauge, "CPU", style);
    DrawGauge(frame, 180, 90, 40, MetricValue(Metric::GpuUsage, stats), style.gauge, "GPU", style);
    DrawGauge(frame, 280, 90, 40, MetricValue(Metric::RamUsage, stats), style.gauge, "RAM", style);
    DrawGauge(frame, 80, 180, 40, MetricValue(Metric::CpuTemp, stats), style.gauge, "CT", style);
    DrawGauge(frame, 180, 180, 40, MetricValue(Metric::GpuTemp, stats), style.gauge, "GT", style);

    return frame;
}

static std::vector<uint8_t> RenderDials(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 12, 12, 16);

    DrawGauge(frame, 100, 100, 50, MetricValue(Metric::CpuTemp, stats), GaugeStyle::Needle, "CPU", style);
    DrawGauge(frame, 220, 100, 50, MetricValue(Metric::GpuTemp, stats), GaugeStyle::Needle, "GPU", style);
    DrawGauge(frame, 160, 190, 40, MetricValue(Metric::Fps, stats), GaugeStyle::Arc, "FPS", style);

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

    y += lineH;
    DrawText(frame, 16, y, "GPU", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 255, 255, 255, style);

    y += lineH;
    DrawText(frame, 16, y, "FPS", 180, 180, 190, style);
    DrawText(frame, static_cast<int>(70 * scale), y, std::to_string(static_cast<int>(stats.fps)), 255, 255, 255, style);

    return frame;
}

static std::vector<uint8_t> RenderClock(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 12, 12, 16);
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&tt);
    std::ostringstream timeStr;
    timeStr << std::put_time(&tm, "%H:%M");
    DrawText(frame, 90, 70, timeStr.str(), 220, 220, 230, style);
    return frame;
}

static std::vector<uint8_t> RenderMinimal(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 8, 8, 10);
    DrawText(frame, 30, 80, std::to_string(static_cast<int>(stats.cpuTempC)) + "C", 180, 180, 190, style);
    DrawText(frame, 150, 80, std::to_string(static_cast<int>(stats.gpuTempC)) + "C", 180, 180, 190, style);
    return frame;
}

static std::vector<uint8_t> RenderBars(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 16, 16, 20);
    auto drawBar = [&](int y, float percent, const std::string& label) {
        DrawText(frame, 16, y, label, 160, 160, 170, style);
        int barW = static_cast<int>(180 * (percent / 100.0f));
        FillRect(frame, 80, y, barW, 12, 114, 140, 217);
    };
    drawBar(40, stats.cpuUsagePercent, "CPU");
    drawBar(70, stats.gpuUsagePercent, "GPU");
    drawBar(100, stats.ramUsagePercent, "RAM");
    return frame;
}

static std::vector<uint8_t> RenderWaveform(const SystemStats& stats, const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 10, 10, 14);
    DrawText(frame, 16, 20, "Usage", 160, 160, 170, style);
    return frame;
}

static std::vector<uint8_t> RenderCustomText(const SystemStats& stats, const std::string& text,
                                             const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    DrawText(frame, 20, 90, text.empty() ? "ClosedRGB" : text, 200, 200, 210, style);
    return frame;
}

static std::vector<uint8_t> RenderCustomMix(const SystemStats& stats, const std::set<Metric>& selected,
                                            const ScreenStyle& style) {
    std::vector<uint8_t> frame(ScreenRenderer::Width * ScreenRenderer::Height * 3, 0);
    FillRect(frame, 0, 0, ScreenRenderer::Width, ScreenRenderer::Height, 14, 14, 18);
    int y = 20;
    for (Metric m : selected) {
        if (y > ScreenRenderer::Height - 30) break;
        DrawText(frame, 16, y, ScreenLayoutManager::GetMetricName(m), 160, 160, 170, style);
        y += 28;
    }
    if (selected.empty()) {
        DrawText(frame, 40, 100, "Select metrics", 140, 140, 150, style);
    }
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
        case ScreenLayout::Gauges: return RenderGauges(stats, style);
        case ScreenLayout::Dials: return RenderDials(stats, style);
    }
    return RenderStats(stats, style);
}
