#pragma once

#include "RGBDevice.h"
#include <string>
#include <cstdint>

// G.Skill Trident Z Royal DDR5
// Appears as ENE DRAM in OpenRGB
// SMBus addresses 0x70 and 0x72 (PIIX4)
// Version: AUDA0-E6K5-0101
// 4 physical sticks, 2 controllers shown

class ENE_DRAM : public RGBDevice {
public:
    ENE_DRAM(uint8_t address);

    std::string GetName() const override;
    std::string GetType() const override { return "DRAM"; }

    bool Detect() override;
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }

private:
    uint8_t address_;
    bool connected_ = false;
    bool simulated_ = false;
};
