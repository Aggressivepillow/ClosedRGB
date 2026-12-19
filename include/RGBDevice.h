#pragma once

#include <string>
#include <cstdint>

// Base interface for all RGB devices.
// Any AI continuing this project should implement new devices by inheriting from this.
class RGBDevice {
public:
    virtual ~RGBDevice() = default;

    // Human-readable name (e.g. "ASUS ROG Strix B550-F")
    virtual std::string GetName() const = 0;

    // Device type for filtering (Motherboard, RAM, GPU, Fan, etc.)
    virtual std::string GetType() const = 0;

    // Set a solid color (0-255)
    virtual void SetColor(uint8_t r, uint8_t g, uint8_t b) = 0;

    // Set a mode if the device supports it (e.g. "Static", "Breathing", "Direct")
    virtual void SetMode(const std::string& mode) = 0;

    // Optional: number of LEDs / zones
    virtual int GetLEDCount() const { return 1; }
};
