#include "controllers/RyujinLCDController.h"
#include "Logger.h"

RyujinLCDController::RyujinLCDController() {
    LOG_INFO("Ryujin II LCD controller created (placeholder)");
}

void RyujinLCDController::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    LOG_INFO("Ryujin LCD SetColor (" << static_cast<int>(r) << ", "
             << static_cast<int>(g) << ", " << static_cast<int>(b) << ") — not yet implemented");
}

void RyujinLCDController::SetMode(const std::string& mode) {
    LOG_INFO("Ryujin LCD SetMode '" << mode << "' — not yet implemented");
}

void RyujinLCDController::UpdateScreen() {
    LOG_INFO("Ryujin LCD UpdateScreen — placeholder (future: render and push frame)");
}
