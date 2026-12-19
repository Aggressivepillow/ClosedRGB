#include "DeviceManager.h"
#include "Logger.h"
#include "controllers/StubController.h"
#include "controllers/GigabyteController.h"
#include "controllers/GSkillController.h"
#include "controllers/CorsairCommanderController.h"
#include <iostream>

void DeviceManager::DetectDevices() {
    devices_.clear();

    // Temporary stubs for the owner's known hardware.
    // These will be replaced with real detection + protocol code later.
    devices_.push_back(std::make_unique<GigabyteController>());
    devices_.push_back(std::make_unique<GSkillController>());
    devices_.push_back(std::make_unique<CorsairCommanderController>());

    // Keep the generic stub as well for testing the interface
    // devices_.push_back(std::make_unique<StubController>());

    LOG_INFO("Detection complete. " << devices_.size() << " device(s) found (placeholders).");
}

void DeviceManager::SetAllColor(uint8_t r, uint8_t g, uint8_t b) {
    if (devices_.empty()) {
        LOG_WARN("No devices to control.");
        return;
    }
    for (auto& device : devices_) {
        device->SetColor(r, g, b);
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
                  << " (" << device->GetType() << ")\n";
    }
}
