#pragma once

#include <vector>
#include <memory>
#include <string>
#include "RGBDevice.h"
#include "Color.h"
#include "Effect.h"
#include "EffectEngine.h"
#include "GameLink.h"
#include "Profile.h"

class DeviceManager {
public:
    // Closes every device and looks for them again. Colours and effects are
    // kept for devices with the same name.
    void DetectDevices();
    // Kinds of supported hardware that are not driven for real right now.
    std::vector<std::string> NotConnected() const;
    // True if a USB device missing from the last DetectDevices() is there now.
    bool MissingDeviceAppeared() const;

    // Set a static color on one device (index from GetDevices()) or on all.
    // Also becomes that device's default color and replaces its effect.
    bool SetColor(int deviceIndex, uint8_t r, uint8_t g, uint8_t b);
    void SetAllColor(uint8_t r, uint8_t g, uint8_t b);
    void ListDevices() const;

    const std::vector<std::unique_ptr<RGBDevice>>& GetDevices() const { return devices_; }

    // Default color persistence. Without a path, uses defaults.cfg in the
    // settings folder (Config::PathFor). Saved colors are matched to devices
    // by name, so adding or reordering devices does not mix them up.
    // Saving keeps the file's entries for devices that are not registered now.
    bool SaveDefaults() const;
    bool SaveDefaults(const std::string& path) const;
    bool LoadDefaults();
    bool LoadDefaults(const std::string& path);
    void ApplyDefaults();

    // Effects
    void SetEffect(int deviceIndex, const Effect& effect);
    void SetAllEffect(const Effect& effect);
    void UpdateEffects();
    // A game's signal for now, without touching saved colours or effects: the
    // level bar on the RAM, the colour on the rest (dimmed to each device's
    // brightness unless it is a warning). Devices with neither keep running
    // their effect.
    void ShowGame(const GameLink::Signal& game);
    Effect GetEffect(int deviceIndex) const;

    void SetBrightness(int deviceIndex, float brightness);
    void SetAllBrightness(float brightness);
    void SetHue(int deviceIndex, float hue);
    void SetAllHue(float hue);
    void SetSaturation(int deviceIndex, float saturation);
    void SetAllSaturation(float saturation);
    void SetReverse(int deviceIndex, bool reverse);
    void SetAllReverse(bool reverse);

    // Profiles. Saving over one keeps its entries for devices not registered now.
    bool SaveProfile(const std::string& path, const std::string& name) const;
    bool LoadAndApplyProfile(const std::string& path);

    int FindDevice(const std::string& name) const;  // -1 if not registered

private:
    bool ValidIndex(int deviceIndex) const;
    void UpdateEffect(std::size_t deviceIndex);

    std::vector<std::unique_ptr<RGBDevice>> devices_;
    std::vector<Color> defaultColors_;
    std::vector<std::unique_ptr<EffectEngine>> effectEngines_;
    std::vector<Effect> currentEffects_;
};
