#include "controllers/RyujinLCDController.h"
#include "Logger.h"

RyujinLCDController::RyujinLCDController() {
    statsProvider_ = std::make_shared<StubSystemStatsProvider>();
    selectedMetrics_ = {
        Metric::CpuTemp, Metric::CpuClock,
        Metric::GpuTemp, Metric::GpuClock,
        Metric::RamUsage, Metric::Fps
    };
    style_.fontScale = 1.0f;
    LOG_INFO("Ryujin II LCD controller created");
}

void RyujinLCDController::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    LOG_INFO("Ryujin LCD SetColor (ignored for display)");
}

void RyujinLCDController::SetMode(const std::string& mode) {
    LOG_INFO("Ryujin LCD SetMode '" << mode << "'");
}

void RyujinLCDController::SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider) {
    statsProvider_ = provider;
}

void RyujinLCDController::SetLayout(ScreenLayout layout) {
    currentLayout_ = layout;
    LOG_INFO("Ryujin layout set to " << ScreenLayoutManager::GetName(layout));
}

void RyujinLCDController::SetCustomText(const std::string& text) {
    customText_ = text;
}

void RyujinLCDController::SetSelectedMetrics(const std::set<Metric>& metrics) {
    selectedMetrics_ = metrics;
}

void RyujinLCDController::SetStyle(const ScreenStyle& style) {
    style_ = style;
}

void RyujinLCDController::UpdateScreen() {
    if (!statsProvider_) return;
    auto stats = statsProvider_->GetStats();
    lastFrame_ = ScreenLayoutManager::Render(currentLayout_, stats, customText_, selectedMetrics_, style_);
    LOG_INFO("Ryujin LCD frame updated (" << lastFrame_.size() << " bytes)");
    // TODO: push lastFrame_ to the actual device once protocol is known
    // Note: FPS should be game FPS (foreground process), not desktop/second monitor FPS.
}
