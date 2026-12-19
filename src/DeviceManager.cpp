#include "DeviceManager.h"
#include "Logger.h"
#include "controllers/StubController.h"
#include <iostream>

void DeviceManager::DetectDevices() {
    devices_.clear();

    // Temporary stub so the console commands have something to talk to
    // while real hardware controllers are being added.
    devices_.push_back(std::make_unique<StubController>());

    // TODO: Replace the stub with real detection once hardware is known.
    // Example:
    // if (MotherboardController::Probe()) {
    //     devices_.push_back(std::make_unique<MotherboardController>());
    // }

    LOG_INFO("Detection complete. " << devices_.size() << " device(s) found.");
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
