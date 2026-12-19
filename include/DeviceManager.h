#pragma once

#include <vector>
#include <memory>
#include <string>
#include "RGBDevice.h"
#include "Color.h"
#include "Effect.h"
#include "EffectEngine.h"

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

    // Effects
    void SetEffect(int deviceIndex, const Effect& effect);
    void SetAllEffect(const Effect& effect);
    void UpdateEffects();

private:
    std::vector<std::unique_ptr<RGBDevice>> devices_;
    std::vector<Color> defaultColors_;
    std::vector<std::unique_ptr<EffectEngine>> effectEngines_;
};
