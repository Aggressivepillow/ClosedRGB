#pragma once

#include <string>
#include <cstdint>
#include "Effect.h"

#include <vector>

// Base interface for all RGB devices.
// New hardware is added by inheriting from this class and registering the
// controller in DeviceManager::DetectDevices().
class RGBDevice {
public:
    virtual ~RGBDevice() = default;

    // Human-readable name (e.g. "X870E AORUS PRO X3D ICE"). Saved settings are
    // matched to devices by this name, so keep it stable.
    virtual std::string GetName() const = 0;

    // Device type for filtering (Motherboard, DRAM, Cooler, Display, ...)
    virtual std::string GetType() const = 0;

    // Probe for the hardware. Return true if the device is present and should
    // be registered. Called once by DeviceManager::DetectDevices().
    virtual bool Detect() { return true; }

    // True when Detect() found real hardware (as opposed to a simulated
    // placeholder used for UI work when no access library is available).
    virtual bool IsSimulated() const { return false; }

    // Set a solid color (0-255)
    virtual void SetColor(uint8_t r, uint8_t g, uint8_t b) = 0;

    // Static per-LED pattern: LED i shows colors[i % colors.size()]. Devices
    // without addressable LEDs show the first colour.
    virtual void SetPattern(const std::vector<Color>& colors) {
        if (!colors.empty()) SetColor(colors[0].r, colors[0].g, colors[0].b);
    }
    // True if SetPattern drives LEDs individually (addressable strips).
    virtual bool SupportsPattern() const { return false; }

    // Set a mode if the device supports it (e.g. "Static", "Breathing", "Direct")
    virtual void SetMode(const std::string& mode) = 0;

    // Hardware-side effect. The default does nothing because DeviceManager
    // already drives effects in software by calling SetColor() each tick.
    virtual void SetEffect(const Effect& /*effect*/) {}

    // Optional: number of LEDs / zones
    virtual int GetLEDCount() const { return 1; }
};
