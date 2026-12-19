#include "DeviceManager.h"
#include <iostream>

void DeviceManager::DetectDevices() {
    // TODO: Add detection for your specific hardware here.
    // Example pattern (once controllers exist):
    //
    // if (/* motherboard detected */) {
    //     devices_.push_back(std::make_unique<MotherboardController>());
    // }
    // if (/* RAM detected */) {
    //     devices_.push_back(std::make_unique<RAMController>());
    // }

    std::cout << "[DeviceManager] Detection not yet implemented.\n";
}

void DeviceManager::SetAllColor(uint8_t r, uint8_t g, uint8_t b) {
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
    for (const auto& device : devices_) {
        std::cout << "  - " << device->GetName()
                  << " (" << device->GetType() << ")\n";
    }
}
