#include "controllers/CorsairCommanderCoreXT.h"
#include "../Logger.h"

CorsairCommanderCoreXT::CorsairCommanderCoreXT() {
    LOG_INFO("Corsair Commander Core XT controller created");
}

bool CorsairCommanderCoreXT::Detect() {
    // TODO: Use hidapi to open VID 0x1B1C / PID 0x0C2A
    // For now, mark as present so it appears in the device list.
    connected_ = true;
    LOG_INFO("Corsair Commander Core XT detected (stub) VID:1B1C PID:0C2A");
    return connected_;
}

void CorsairCommanderCoreXT::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_INFO("Commander Core XT set color " << (int)r << "," << (int)g << "," << (int)b);
    // TODO: Send HID report
}

void CorsairCommanderCoreXT::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_INFO("Commander Core XT set effect: " << effect.name);
    // TODO: Map effect to device protocol
}
