#pragma once

#include <vector>
#include <memory>
#include <string>

// Forward declaration
class RGBDevice;

class DeviceManager {
public:
    void DetectDevices();
    void SetAllColor(uint8_t r, uint8_t g, uint8_t b);
    void ListDevices() const;

private:
    std::vector<std::unique_ptr<RGBDevice>> devices_;
};
