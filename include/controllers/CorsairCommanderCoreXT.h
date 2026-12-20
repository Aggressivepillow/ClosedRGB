#pragma once

#include "RGBDevice.h"
#include <string>
#include <cstdint>

// Corsair Commander Core XT
// VID:PID 1B1C:0C2A
// Version observed: v1.4.62

class CorsairCommanderCoreXT : public RGBDevice {
public:
    CorsairCommanderCoreXT();

    std::string GetName() const override { return "Corsair Commander Core XT"; }
    std::string GetType() const override { return "Cooler"; }

    bool Detect() override;
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }

    static constexpr uint16_t VID = 0x1B1C;
    static constexpr uint16_t PID = 0x0C2A;

private:
    bool connected_ = false;
    bool simulated_ = false;
};
