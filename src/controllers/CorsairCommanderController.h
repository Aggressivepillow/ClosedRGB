#pragma once

#include "RGBDevice.h"
#include "Logger.h"

// Placeholder for Corsair Commander Core XT (USB HID, VID:PID 1B1C:0C2A).
// Will be adapted from OpenRGB's Corsair Commander Core controller.
// Handles the D5 pump RGB and any devices attached to the Commander.
class CorsairCommanderController : public RGBDevice {
public:
    std::string GetName() const override { return "Corsair Commander Core XT"; }
    std::string GetType() const override { return "Controller"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override {
        LOG_INFO("CorsairCommanderController::SetColor (stub)");
        // TODO: Implement HID protocol
    }

    void SetMode(const std::string& mode) override {
        LOG_INFO("CorsairCommanderController::SetMode(" << mode << ") (stub)");
    }
};
