#pragma once

#include "RGBDevice.h"
#include "Logger.h"

// Placeholder for Gigabyte RGB Fusion 2 (motherboard + ARGB headers).
// Will be adapted from OpenRGB's GigabyteRGBFusion2SMBus or USB controller.
// Also covers Alphacool GPU blocks plugged into the motherboard ARGB headers.
class GigabyteController : public RGBDevice {
public:
    std::string GetName() const override { return "Gigabyte RGB Fusion"; }
    std::string GetType() const override { return "Motherboard"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override {
        LOG_INFO("GigabyteController::SetColor (stub)");
        // TODO: Implement protocol
    }

    void SetMode(const std::string& mode) override {
        LOG_INFO("GigabyteController::SetMode(" << mode << ") (stub)");
    }
};
