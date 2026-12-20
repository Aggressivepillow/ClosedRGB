#include "controllers/GigabyteIT5711.h"
#include "controllers/HidProbe.h"
#include "Logger.h"

GigabyteIT5711::GigabyteIT5711() = default;

bool GigabyteIT5711::Detect() {
    switch (ProbeHid(VID, PID)) {
        case HidPresence::Found:
            connected_ = true;
            simulated_ = false;
            LOG_INFO("Gigabyte IT5711 found (048D:5711). "
                     "Protocol not implemented yet: no data is sent to it.");
            return true;
        case HidPresence::NotFound:
            connected_ = false;
            LOG_INFO("Gigabyte IT5711 not found");
            return false;
        case HidPresence::Unavailable:
        default:
            connected_ = true;
            simulated_ = true;
            LOG_WARN("Gigabyte IT5711: built without hidapi, using a simulated device");
            return true;
    }
}

void GigabyteIT5711::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_DEBUG("IT5711 set color " << (int)r << "," << (int)g << "," << (int)b);
    // TODO: Send HID report for onboard LEDs / ARGB headers
    // (port from OpenRGB GigabyteRGBFusion2USBController)
}

void GigabyteIT5711::SetMode(const std::string& mode) {
    if (!connected_) return;
    LOG_DEBUG("IT5711 set mode: " << mode);
}

void GigabyteIT5711::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_DEBUG("IT5711 set effect: " << effect.name);
}
