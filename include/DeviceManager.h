#pragma once

#include <vector>
#include <memory>
#include <string>
#include "RGBDevice.h"

// Owns and manages all detected RGB devices.
// Detection logic will be added once specific hardware is known.
class DeviceManager {
public:
    // Scan for supported devices (to be implemented per hardware)
    void DetectDevices();

    // Apply a solid color to every device
    void SetAllColor(uint8_t r, uint8_t g, uint8_t b);

    // Print detected devices to console
    void ListDevices() const;

    // Access individual devices if needed
    const std::vector<std::unique_ptr<RGBDevice>>& GetDevices() const { return devices_; }

private:
    std::vector<std::unique_ptr<RGBDevice>> devices_;
};
