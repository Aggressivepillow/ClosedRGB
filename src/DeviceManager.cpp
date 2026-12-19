#include "DeviceManager.h"
#include "Logger.h"
#include "controllers/GigabyteController.h"
#include "controllers/GSkillController.h"
#include "controllers/CorsairCommanderController.h"
#include "controllers/RyujinLCDController.h"
#include "Config.h"
#include <iostream>

void DeviceManager::DetectDevices() {
    devices_.clear();
    effectEngines_.clear();
    currentEffects_.clear();

    devices_.push_back(std::make_unique<GigabyteController>());
    devices_.push_back(std::make_unique<GSkillController>());
    devices_.push_back(std::make_unique<CorsairCommanderController>());

    // Multiple Ryujin LCD instances (for testing multi-display support)
    devices_.push_back(std::make_unique<RyujinLCDController>(0));
    devices_.push_back(std::make_unique<RyujinLCDController>(1));

    for (size_t i = 0; i < devices_.size(); ++i) {
        effectEngines_.push_back(std::make_unique<EffectEngine>());
        Effect def = EffectManager::GetDefault();
        effectEngines_.back()->SetEffect(def);
        currentEffects_.push_back(def);
    }

    if (defaultColors_.size() != devices_.size()) {
        defaultColors_.assign(devices_.size(), Color(114, 140, 217));
    }

    LOG_INFO("Detection complete. " << devices_.size() << " device(s) found (placeholders).");
}

void DeviceManager::SetAllColor(uint8_t r, uint8_t g, uint8_t b) {
    if (devices_.empty()) {
        LOG_WARN("No devices to control.");
        return;
    }
    for (size_t i = 0; i < devices_.size(); ++i) {
        devices_[i]->SetColor(r, g, b);
        if (i < defaultColors_.size()) {
            defaultColors_[i] = Color(r, g, b);
        }
        if (i < effectEngines_.size()) {
            Effect e = Effect::StaticColor(Color(r, g, b));
            effectEngines_[i]->SetEffect(e);
            currentEffects_[i] = e;
        }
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
                  << " (" << device->GetType() << ")";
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

bool DeviceManager::SaveDefaults(const std::string& path) const {
    std::vector<DeviceProfile> profiles;
    for (size_t i = 0; i < devices_.size() && i < defaultColors_.size(); ++i) {
        DeviceProfile p;
        p.name = devices_[i]->GetName();
        p.color = defaultColors_[i];
        p.mode = "Static";
        profiles.push_back(p);
    }
    return Config::Save(path, profiles);
}

bool DeviceManager::LoadDefaults(const std::string& path) {
    std::vector<DeviceProfile> profiles;
    if (!Config::Load(path, profiles)) return false;

    defaultColors_.clear();
    for (const auto& p : profiles) {
        defaultColors_.push_back(p.color);
    }
    while (defaultColors_.size() < devices_.size()) {
        defaultColors_.push_back(Color(114, 140, 217));
    }
    LOG_INFO("Loaded " << defaultColors_.size() << " default colors");
    return true;
}

void DeviceManager::ApplyDefaults() {
    for (size_t i = 0; i < devices_.size() && i < defaultColors_.size(); ++i) {
        const Color& c = defaultColors_[i];
        devices_[i]->SetColor(c.r, c.g, c.b);
        if (i < effectEngines_.size()) {
            Effect e = Effect::StaticColor(c);
            effectEngines_[i]->SetEffect(e);
            currentEffects_[i] = e;
        }
    }
    LOG_INFO("Applied default colors");
}

void DeviceManager::SetEffect(int deviceIndex, const Effect& effect) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(effectEngines_.size())) return;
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
    for (size_t i = 0; i < devices_.size() && i < effectEngines_.size(); ++i) {
        Color c = effectEngines_[i]->Update();
        devices_[i]->SetColor(c.r, c.g, c.b);
    }
}

Effect DeviceManager::GetEffect(int deviceIndex) const {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) {
        return EffectManager::GetDefault();
    }
    return currentEffects_[deviceIndex];
}

void DeviceManager::SetBrightness(int deviceIndex, float brightness) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) return;
    currentEffects_[deviceIndex].brightness = std::max(0.0f, std::min(1.0f, brightness));
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllBrightness(float brightness) {
    for (size_t i = 0; i < currentEffects_.size(); ++i) {
        currentEffects_[i].brightness = std::max(0.0f, std::min(1.0f, brightness));
        effectEngines_[i]->SetEffect(currentEffects_[i]);
    }
}

void DeviceManager::SetHue(int deviceIndex, float hue) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) return;
    currentEffects_[deviceIndex].hue = std::fmod(hue, 1.0f);
    if (currentEffects_[deviceIndex].hue < 0) currentEffects_[deviceIndex].hue += 1.0f;
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllHue(float hue) {
    for (size_t i = 0; i < currentEffects_.size(); ++i) {
        currentEffects_[i].hue = std::fmod(hue, 1.0f);
        if (currentEffects_[i].hue < 0) currentEffects_[i].hue += 1.0f;
        effectEngines_[i]->SetEffect(currentEffects_[i]);
    }
}

void DeviceManager::SetSaturation(int deviceIndex, float saturation) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) return;
    currentEffects_[deviceIndex].saturation = std::max(0.0f, std::min(1.0f, saturation));
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllSaturation(float saturation) {
    for (size_t i = 0; i < currentEffects_.size(); ++i) {
        currentEffects_[i].saturation = std::max(0.0f, std::min(1.0f, saturation));
        effectEngines_[i]->SetEffect(currentEffects_[i]);
    }
}

void DeviceManager::SetReverse(int deviceIndex, bool reverse) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(currentEffects_.size())) return;
    currentEffects_[deviceIndex].reverse = reverse;
    effectEngines_[deviceIndex]->SetEffect(currentEffects_[deviceIndex]);
}

void DeviceManager::SetAllReverse(bool reverse) {
    for (size_t i = 0; i < currentEffects_.size(); ++i) {
        currentEffects_[i].reverse = reverse;
        effectEngines_[i]->SetEffect(currentEffects_[i]);
    }
}

bool DeviceManager::SaveProfile(const std::string& path, const std::string& name) const {
    Profile p;
    p.name = name;
    for (size_t i = 0; i < devices_.size(); ++i) {
        DeviceState s;
        s.deviceName = devices_[i]->GetName();
        s.color = (i < defaultColors_.size()) ? defaultColors_[i] : Color(114, 140, 217);
        s.effect = (i < currentEffects_.size()) ? currentEffects_[i] : EffectManager::GetDefault();
        p.devices.push_back(s);
    }
    return ProfileManager::Save(path, p);
}

bool DeviceManager::LoadAndApplyProfile(const std::string& path) {
    Profile p;
    if (!ProfileManager::Load(path, p)) return false;

    for (size_t i = 0; i < devices_.size() && i < p.devices.size(); ++i) {
        const auto& state = p.devices[i];
        devices_[i]->SetColor(state.color.r, state.color.g, state.color.b);
        if (i < defaultColors_.size()) {
            defaultColors_[i] = state.color;
        }
        if (i < effectEngines_.size()) {
            effectEngines_[i]->SetEffect(state.effect);
            currentEffects_[i] = state.effect;
        }
    }
    LOG_INFO("Applied profile '" << p.name << "'");
    return true;
}
