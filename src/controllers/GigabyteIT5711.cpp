#include "controllers/GigabyteIT5711.h"
#include "../Logger.h"

GigabyteIT5711::GigabyteIT5711() {
    LOG_INFO("Gigabyte IT5711 controller created");
}

bool GigabyteIT5711::Detect() {
    // TODO: Use hidapi to open VID 0x048D / PID 0x5711
    connected_ = true;
    LOG_INFO("Gigabyte IT5711 detected (stub) VID:048D PID:5711");
    return connected_;
}

void GigabyteIT5711::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_INFO("IT5711 set color " << (int)r << "," << (int)g << "," << (int)b);
    // TODO: Send HID report for onboard LEDs / ARGB headers
}

void GigabyteIT5711::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_INFO("IT5711 set effect: " << effect.name);
}
