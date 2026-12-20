#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/HidProbe.h"
#include "Logger.h"

CorsairCommanderCoreXT::CorsairCommanderCoreXT() = default;

bool CorsairCommanderCoreXT::Detect() {
    switch (ProbeHid(VID, PID)) {
        case HidPresence::Found:
            connected_ = true;
            simulated_ = false;
            LOG_INFO("Corsair Commander Core XT found (1B1C:0C2A). "
                     "Protocol not implemented yet: no data is sent to it.");
            return true;
        case HidPresence::NotFound:
            connected_ = false;
            LOG_INFO("Corsair Commander Core XT not found");
            return false;
        case HidPresence::Unavailable:
        default:
            connected_ = true;
            simulated_ = true;
            LOG_WARN("Corsair Commander Core XT: built without hidapi, using a simulated device");
            return true;
    }
}

void CorsairCommanderCoreXT::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_DEBUG("Commander Core XT set color " << (int)r << "," << (int)g << "," << (int)b);
    // TODO: Send HID report (port from OpenRGB CorsairCommanderCoreController)
}

void CorsairCommanderCoreXT::SetMode(const std::string& mode) {
    if (!connected_) return;
    LOG_DEBUG("Commander Core XT set mode: " << mode);
}

void CorsairCommanderCoreXT::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_DEBUG("Commander Core XT set effect: " << effect.name);
    // TODO: Map effect to device protocol
}
