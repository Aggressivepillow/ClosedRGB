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

    devices_.push_back(std::make_unique<GigabyteController>());
    devices_.push_back(std::make_unique<GSkillController>());
    devices_.push_back(std::make_unique<CorsairCommanderController>());
    devices_.push_back(std::make_unique<RyujinLCDController>());

    for (size_t i = 0; i < devices_.size(); ++i) {
        effectEngines_.push_back(std::make_unique<EffectEngine>());
        effectEngines_.back()->SetEffect(EffectManager::GetDefault());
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
            effectEngines_[i]->SetEffect(Effect::StaticColor(Color(r, g, b)));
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
            effectEngines_[i]->SetEffect(Effect::StaticColor(c));
        }
    }
    LOG_INFO("Applied default colors");
}

void DeviceManager::SetEffect(int deviceIndex, const Effect& effect) {
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(effectEngines_.size())) return;
    effectEngines_[deviceIndex]->SetEffect(effect);
    LOG_INFO("Effect set on device " << deviceIndex << ": " << effect.name);
}

void DeviceManager::SetAllEffect(const Effect& effect) {
    for (auto& eng : effectEngines_) {
        eng->SetEffect(effect);
    }
    LOG_INFO("Effect set on all devices: " << effect.name);
}

void DeviceManager::UpdateEffects() {
    for (size_t i = 0; i < devices_.size() && i < effectEngines_.size(); ++i) {
        Color c = effectEngines_[i]->Update();
        devices_[i]->SetColor(c.r, c.g, c.b);
    }
}
