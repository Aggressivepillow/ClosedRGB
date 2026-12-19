#include "controllers/RyujinLCDController.h"
#include "Logger.h"

RyujinLCDController::RyujinLCDController(int instanceId)
    : instanceId_(instanceId) {
    statsProvider_ = std::make_shared<StubSystemStatsProvider>();
    LOG_INFO("Ryujin II LCD controller created (instance " << instanceId_ << ")");
}

std::string RyujinLCDController::GetName() const {
    if (instanceId_ == 0) return "ASUS Ryujin II LCD";
    return "ASUS Ryujin II LCD #" + std::to_string(instanceId_ + 1);
}

void RyujinLCDController::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    LOG_INFO("Ryujin LCD #" << (instanceId_ + 1) << " SetColor (ignored for display)");
}

void RyujinLCDController::SetMode(const std::string& mode) {
    LOG_INFO("Ryujin LCD #" << (instanceId_ + 1) << " SetMode '" << mode << "'");
}

void RyujinLCDController::SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider) {
    statsProvider_ = provider;
}

void RyujinLCDController::UpdateScreen() {
    if (!statsProvider_) return;
    auto stats = statsProvider_->GetStats();
    lastFrame_ = ScreenRenderer::RenderStats(stats);
    LOG_INFO("Ryujin LCD #" << (instanceId_ + 1) << " frame updated (" << lastFrame_.size() << " bytes)");
    // TODO: push lastFrame_ to the actual device once protocol is known
}
