#pragma once

#include "RGBDevice.h"
#include "Logger.h"

// Example stub controller. Copy this pattern when adding real devices.
class StubController : public RGBDevice {
public:
    std::string GetName() const override { return "Stub Device"; }
    std::string GetType() const override { return "Stub"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override {
        LOG_INFO("StubController::SetColor(" << static_cast<int>(r) << ", "
                 << static_cast<int>(g) << ", " << static_cast<int>(b) << ")");
    }

    void SetMode(const std::string& mode) override {
        LOG_INFO("StubController::SetMode(" << mode << ")");
    }
};
