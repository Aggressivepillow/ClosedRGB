#pragma once

#include "RGBDevice.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class RamLighting;

// One G.Skill Trident Z5 Royal DDR5 stick's ENE lighting chip on the RAM
// SMBus (the owner's four sticks answer at 0x70-0x73, version AUDA0-E6K5-0101,
// 8 LEDs each).
//
// Real when `ram` (shared by all sticks; see smbus/RamLighting.h) has verified
// this address: colours go to the stick per LED, only while
// HardwareOutput::Enabled(). Otherwise simulated (logs only), e.g. when not
// running as Administrator or PawnIO is not installed.
class ENE_DRAM : public RGBDevice {
public:
    explicit ENE_DRAM(uint8_t address, std::shared_ptr<RamLighting> ram = nullptr);

    // Stable: saved settings are matched by this name.
    std::string GetName() const override;
    std::string GetType() const override { return "DRAM"; }

    bool Detect() override;
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetPattern(const std::vector<Color>& colors) override;
    bool SupportsPattern() const override { return !simulated_; }
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }
    int GetLEDCount() const override;

    uint8_t Address() const { return address_; }

private:
    uint8_t address_;
    std::shared_ptr<RamLighting> ram_;
    bool connected_ = false;
    bool simulated_ = true;
};
