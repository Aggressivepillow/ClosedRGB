#pragma once

#include "RGBDevice.h"
#include <string>

// Placeholder for ASUS ROG Ryujin II LCD screen.
// Real implementation will handle frame upload / display commands.
class RyujinLCDController : public RGBDevice {
public:
    RyujinLCDController();

    std::string GetName() const override { return "ASUS Ryujin II LCD"; }
    std::string GetType() const override { return "Display"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;

    // Future: push a rendered frame or stats layout
    void UpdateScreen();
};
