#pragma once

#include "RGBDevice.h"
#include "Logger.h"

// Placeholder for G.Skill Trident Z Royal DDR5 (ENE SMBus).
// Will be adapted from OpenRGB's ENE DRAM controller.
class GSkillController : public RGBDevice {
public:
    std::string GetName() const override { return "G.Skill Trident Z Royal"; }
    std::string GetType() const override { return "RAM"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override {
        LOG_INFO("GSkillController::SetColor (stub)");
        // TODO: Implement ENE SMBus protocol
    }

    void SetMode(const std::string& mode) override {
        LOG_INFO("GSkillController::SetMode(" << mode << ") (stub)");
    }
};
