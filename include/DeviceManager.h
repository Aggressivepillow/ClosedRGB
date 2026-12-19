#pragma once

#include <vector>
#include <memory>
#include <string>
#include "RGBDevice.h"
#include "Color.h"

class DeviceManager {
public:
    void DetectDevices();

    void SetAllColor(uint8_t r, uint8_t g, uint8_t b);
    void ListDevices() const;

    const std::vector<std::unique_ptr<RGBDevice>>& GetDevices() const { return devices_; }

    // Default color persistence
    bool SaveDefaults(const std::string& path = "defaults.cfg") const;
    bool LoadDefaults(const std::string& path = "defaults.cfg");
    void ApplyDefaults();

private:
    std::vector<std::unique_ptr<RGBDevice>> devices_;
    std::vector<Color> defaultColors_;
};
