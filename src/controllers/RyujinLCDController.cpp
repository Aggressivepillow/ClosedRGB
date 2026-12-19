#include "controllers/RyujinLCDController.h"
#include "Logger.h"

RyujinLCDController::RyujinLCDController() {
    statsProvider_ = std::make_shared<StubSystemStatsProvider>();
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

void RyujinLCDController::UpdateScreen() {
    if (!statsProvider_) return;
    auto stats = statsProvider_->GetStats();
    lastFrame_ = ScreenRenderer::RenderStats(stats);
    LOG_INFO("Ryujin LCD frame updated (" << lastFrame_.size() << " bytes)");
    // TODO: push lastFrame_ to the actual device once protocol is known
}
