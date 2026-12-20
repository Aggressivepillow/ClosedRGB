#pragma once

#include "RGBDevice.h"
#include <string>
#include <cstdint>

// Gigabyte X870E AORUS PRO X3D ICE
// IT5711 controller
// VID:PID 048D:5711
// Serial observed: 0x5711C000

class GigabyteIT5711 : public RGBDevice {
public:
    GigabyteIT5711();

    std::string GetName() const override { return "X870E AORUS PRO X3D ICE"; }
    std::string GetType() const override { return "Motherboard"; }

    bool Detect() override;
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }

    static constexpr uint16_t VID = 0x048D;
    static constexpr uint16_t PID = 0x5711;

private:
    bool connected_ = false;
    bool simulated_ = false;
};
