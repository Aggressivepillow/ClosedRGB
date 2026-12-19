#include <iostream>
#include "DeviceManager.h"

int main() {
    std::cout << "ClosedRGB - Minimal RGB Controller\n";
    std::cout << "==================================\n\n";

    DeviceManager manager;

    // TODO: Call manager.DetectDevices() once hardware-specific detection is added
    manager.ListDevices();

    std::cout << "\nReady for hardware-specific controllers.\n";
    std::cout << "Add implementations under src/controllers/ and register them in DeviceManager.\n";

    return 0;
}
