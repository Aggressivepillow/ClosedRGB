#include "DeviceManager.h"
#include "Logger.h"
#include "controllers/GigabyteIT5711.h"
#include "controllers/ENE_DRAM.h"
#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/HidProbe.h"
#include "controllers/HidTransport.h"
#include "controllers/RyujinLCDController.h"
#include "Config.h"
#include "smbus/RamLighting.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <system_error>
#include <utility>

namespace {
const Color kDefaultColor(114, 140, 217);

bool FileExists(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

// A real (not simulated) device of this kind is registered.
template <typename T>
bool HasDevice(const std::vector<std::unique_ptr<RGBDevice>>& devices) {
    for (const auto& d : devices) {
        if (dynamic_cast<const T*>(d.get()) && !d->IsSimulated()) return true;
    }
    return false;
}

float WrapHue(float hue) {
    float h = std::fmod(hue, 1.0f);
    return h < 0.0f ? h + 1.0f : h;
}
}

bool DeviceManager::ValidIndex(int deviceIndex) const {
    return deviceIndex >= 0 && deviceIndex < static_cast<int>(devices_.size());
}

int DeviceManager::FindDevice(const std::string& name) const {
    for (size_t i = 0; i < devices_.size(); ++i) {
        if (devices_[i]->GetName() == name) return static_cast<int>(i);
    }
    return -1;
}

void DeviceManager::DetectDevices() {
    // Keep current colors and effects across a rescan, keyed by device name.
    std::map<std::string, std::pair<Color, Effect>> previous;
    for (size_t i = 0; i < devices_.size() && i < defaultColors_.size(); ++i) {
        previous[devices_[i]->GetName()] = {defaultColors_[i], currentEffects_[i]};
    }

    devices_.clear();
    effectEngines_.clear();
    currentEffects_.clear();
    defaultColors_.clear();

    // Hardware in the owner's build (IDs from OpenRGB). Each controller's
    // Detect() decides whether it is present.
    std::vector<std::unique_ptr<RGBDevice>> candidates;
    candidates.push_back(std::make_unique<GigabyteIT5711>());
    // RAM: one device per stick, 0x70-0x73 (the owner's four sticks). Real
    // when the RAM SMBus can be opened (Windows, Administrator, PawnIO);
    // simulated otherwise, so saved settings keep the same names either way.
    // The old devices (and their bus) were released by clear() above.
    std::shared_ptr<RamLighting> ram = OpenRamLighting();
    for (int a = RamLighting::kFirstAddress; a <= RamLighting::kLastAddress; ++a)
        candidates.push_back(std::make_unique<ENE_DRAM>(static_cast<uint8_t>(a), ram));
    candidates.push_back(std::make_unique<CorsairCommanderCoreXT>());
    candidates.push_back(std::make_unique<RyujinLCDController>());

    // The board's onboard LEDs are a second device of the IT5711, so they can
    // have their own colour and brightness.
    for (size_t i = 0; i < candidates.size(); ++i) {
        if (auto* mb = dynamic_cast<GigabyteIT5711*>(candidates[i].get())) {
            if (!mb->Detect()) {
                candidates.erase(candidates.begin() + static_cast<long>(i));
                break;
            }
            candidates.insert(candidates.begin() + static_cast<long>(i) + 1,
                              std::make_unique<GigabyteIT5711Onboard>(mb->Onboard(), mb->IsSimulated()));
            break;
        }
    }

    int simulated = 0;
    for (auto& device : candidates) {
        if (!dynamic_cast<GigabyteIT5711*>(device.get()) && !device->Detect()) continue;
        if (device->IsSimulated()) ++simulated;

        auto it = previous.find(device->GetName());
        defaultColors_.push_back(it != previous.end() ? it->second.first : kDefaultColor);

        effectEngines_.push_back(std::make_unique<EffectEngine>());
        Effect def = it != previous.end() ? it->second.second : EffectManager::GetDefault();
        effectEngines_.back()->SetEffect(def);
        currentEffects_.push_back(def);

        devices_.push_back(std::move(device));
    }

    LOG_INFO("Detection complete. " << devices_.size() << " device(s) registered"
             << (simulated ? " (" + std::to_string(simulated) + " simulated)" : std::string()) << ".");
}

std::vector<std::string> DeviceManager::NotConnected() const {
    std::vector<std::string> out;
    if (!HasDevice<GigabyteIT5711>(devices_)) out.push_back("motherboard lights");
    if (!HasDevice<CorsairCommanderCoreXT>(devices_)) out.push_back("Commander Core XT");
    if (!HasDevice<ENE_DRAM>(devices_)) out.push_back("RAM");
    if (!HasDevice<RyujinLCDController>(devices_)) out.push_back("cooler screen");
    return out;
}

bool DeviceManager::MissingDeviceAppeared() const {
    if (!HasDevice<GigabyteIT5711>(devices_) &&
        ProbeHid(GigabyteIT5711::VID, GigabyteIT5711::PID) == HidPresence::Found) return true;
    if (!HasDevice<CorsairCommanderCoreXT>(devices_) &&
        ProbeHid(CorsairCommanderCoreXT::VID, CorsairCommanderCoreXT::PID) == HidPresence::Found) return true;
    if (!HasDevice<RyujinLCDController>(devices_)) {
        for (const auto& m : RyujinII::Models()) {
            if (!FindHidPath(RyujinII::kVid, m.pid, RyujinII::kInterface, 0, 0).empty()) return true;
        }
    }
    return false;
}

bool DeviceManager::SetColor(int deviceIndex, uint8_t r, uint8_t g, uint8_t b) {
    if (!ValidIndex(deviceIndex)) return false;
    const Color c(r, g, b);
    devices_[deviceIndex]->SetColor(r, g, b);
    defaultColors_[deviceIndex] = c;
    Effect e = Effect::StaticColor(c);
    effectEngines_[deviceIndex]->SetEffect(e);
    currentEffects_[deviceIndex] = e;
    return true;
}

void DeviceManager::SetAllColor(uint8_t r, uint8_t g, uint8_t b) {
    if (devices_.empty()) {
        LOG_WARN("No devices to control.");
        return;
    }
    for (size_t i = 0; i < devices_.size(); ++i) {
        SetColor(static_cast<int>(i), r, g, b);
    }
}

void DeviceManager::ListDevices() const {
    if (devices_.empty()) {
        std::cout << "No devices detected.\n";
        return;
    }

    std::cout << "Detected devices:\n";
    for (size_t i = 0; i < devices_.size(); ++i) {
        const auto& device = devices_[i];
        std::cout << "  [" << i << "] " << device->GetName()
                  << " (" << device->GetType() << ")"
                  << (device->IsSimulated() ? " [simulated]" : "");
        if (i < defaultColors_.size()) {
            std::cout << "  default=" << defaultColors_[i].ToHex();
        }
        if (i < currentEffects_.size()) {
            std::cout << "  effect=" << currentEffects_[i].name
                      << " bright=" << currentEffects_[i].brightness
                      << " hue=" << currentEffects_[i].hue
                      << " sat=" << currentEffects_[i].saturation
                      << (currentEffects_[i].reverse ? " rev" : "");
        }
        std::cout << "\n";
    }
}

bool DeviceManager::SaveDefaults() const {
    return SaveDefaults(Config::PathFor("defaults.cfg"));
}

bool DeviceManager::SaveDefaults(const std::string& path) const {
    std::vector<DeviceProfile> profiles;
    for (size_t i = 0; i < devices_.size() && i < defaultColors_.size(); ++i) {
        DeviceProfile p;
        p.name = devices_[i]->GetName();
        p.color = defaultColors_[i];
        p.mode = "Static";
        profiles.push_back(p);
    }
    // Keep what was saved for devices that are not connected right now.
    std::vector<DeviceProfile> old;
    if (FileExists(path) && Config::Load(path, old)) {
        for (const auto& o : old) {
            if (FindDevice(o.name) < 0) profiles.push_back(o);
        }
    }
    return Config::Save(path, profiles);
}

bool DeviceManager::LoadDefaults() {
    return LoadDefaults(Config::ResolveForRead("defaults.cfg"));
}

bool DeviceManager::LoadDefaults(const std::string& path) {
    std::vector<DeviceProfile> profiles;
    if (!Config::Load(path, profiles)) return false;

    int matched = 0;
    for (const auto& p : profiles) {
        int idx = FindDevice(p.name);
        if (idx < 0) {
            LOG_INFO("Saved default for '" << p.name << "' has no matching device, skipped");
            continue;
        }
        defaultColors_[idx] = p.color;
        ++matched;
    }
    LOG_INFO("Loaded default colors for " << matched << " of " << devices_.size() << " device(s)");
    return true;
}

void DeviceManager::ApplyDefaults() {
    for (size_t i = 0; i < devices_.size() && i < defaultColors_.size(); ++i) {
        const Color& c = defaultColors_[i];
        SetColor(static_cast<int>(i), c.r, c.g, c.b);
    }
    LOG_INFO("Applied default colors");
}

void DeviceManager::SetEffect(int deviceIndex, const Effect& effect) {
    if (!ValidIndex(deviceIndex)) return;
    effectEngines_[deviceIndex]->SetEffect(effect);
    currentEffects_[deviceIndex] = effect;
    LOG_INFO("Effect set on device " << deviceIndex << ": " << effect.name);
}

void DeviceManager::SetAllEffect(const Effect& effect) {
    for (size_t i = 0; i < effectEngines_.size(); ++i) {
        effectEngines_[i]->SetEffect(effect);
        currentEffects_[i] = effect;
    }
    LOG_INFO("Effect set on all devices: " << effect.name);
}

void DeviceManager::UpdateEffects() {
    for (size_t i = 0; i < devices_.size() && i < effectEngines_.size(); ++i) UpdateEffect(i);
}

void DeviceManager::UpdateEffect(size_t i) {
    // Per-LED effects go to devices with addressable strips; the rest
    // get one colour (first pattern colour, or Spin as a fade).
    if (effectEngines_[i]->IsPatternEffect() && devices_[i]->SupportsPattern()) {
        devices_[i]->SetPattern(effectEngines_[i]->UpdatePattern());
        return;
    }
    Color c = effectEngines_[i]->Update();
    devices_[i]->SetColor(c.r, c.g, c.b);
}

void DeviceManager::ShowGame(const GameLink::Signal& game) {
    for (size_t i = 0; i < devices_.size() && i < effectEngines_.size(); ++i) {
        if (game.hasBar && !game.warning && devices_[i]->GetType() == "DRAM") {
            devices_[i]->SetPattern(GameLink::Bar(game.barColor, game.level, devices_[i]->GetLEDCount(), game.turned));
        } else if (game.hasColor) {
            const float k = game.warning ? 1.0f : Clamp01(currentEffects_[i].brightness);
            devices_[i]->SetColor(static_cast<uint8_t>(game.color.r * k + 0.5f),
                                  static_cast<uint8_t>(game.color.g * k + 0.5f),
                                  static_cast<uint8_t>(game.color.b * k + 0.5f));
        } else {
            UpdateEffect(i);
        }
    }
}

Effect DeviceManager::GetEffect(int deviceIndex) const {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) {
        return EffectManager::GetDefault();
    }
    return currentEffects_[deviceIndex];
}

void DeviceManager::SetBrightness(int deviceIndex, float brightness) {
    if (!ValidIndex(deviceIndex)) return;
    currentEffects_[deviceIndex].brightness = Clamp01(brightness);
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllBrightness(float brightness) {
    for (size_t i = 0; i < devices_.size(); ++i) SetBrightness(static_cast<int>(i), brightness);
}

void DeviceManager::SetHue(int deviceIndex, float hue) {
    if (!ValidIndex(deviceIndex)) return;
    currentEffects_[deviceIndex].hue = WrapHue(hue);
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllHue(float hue) {
    for (size_t i = 0; i < devices_.size(); ++i) SetHue(static_cast<int>(i), hue);
}

void DeviceManager::SetSaturation(int deviceIndex, float saturation) {
    if (!ValidIndex(deviceIndex)) return;
    currentEffects_[deviceIndex].saturation = Clamp01(saturation);
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllSaturation(float saturation) {
    for (size_t i = 0; i < devices_.size(); ++i) SetSaturation(static_cast<int>(i), saturation);
}

void DeviceManager::SetReverse(int deviceIndex, bool reverse) {
    if (!ValidIndex(deviceIndex)) return;
    currentEffects_[deviceIndex].reverse = reverse;
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllReverse(bool reverse) {
    for (size_t i = 0; i < devices_.size(); ++i) SetReverse(static_cast<int>(i), reverse);
}

bool DeviceManager::SaveProfile(const std::string& path, const std::string& name) const {
    if (path.empty()) return false;
    Profile p;
    p.name = name;
    for (size_t i = 0; i < devices_.size(); ++i) {
        DeviceState s;
        s.deviceName = devices_[i]->GetName();
        s.color = (i < defaultColors_.size()) ? defaultColors_[i] : kDefaultColor;
        s.effect = (i < currentEffects_.size()) ? currentEffects_[i] : EffectManager::GetDefault();
        p.devices.push_back(s);
    }
    // Keep what was saved for devices that are not connected right now.
    Profile old;
    if (FileExists(path) && ProfileManager::Load(path, old)) {
        for (const auto& o : old.devices) {
            if (FindDevice(o.deviceName) < 0) p.devices.push_back(o);
        }
    }
    return ProfileManager::Save(path, p);
}

bool DeviceManager::LoadAndApplyProfile(const std::string& path) {
    if (path.empty()) return false;
    Profile p;
    if (!ProfileManager::Load(path, p)) return false;

    int applied = 0;
    for (const auto& state : p.devices) {
        int idx = FindDevice(state.deviceName);
        if (idx < 0) {
            LOG_INFO("Profile entry '" << state.deviceName << "' has no matching device, skipped");
            continue;
        }
        devices_[idx]->SetColor(state.color.r, state.color.g, state.color.b);
        defaultColors_[idx] = state.color;
        effectEngines_[idx]->SetEffect(state.effect);
        currentEffects_[idx] = state.effect;
        ++applied;
    }
    LOG_INFO("Applied profile '" << p.name << "' to " << applied << " device(s)");
    return true;
}
