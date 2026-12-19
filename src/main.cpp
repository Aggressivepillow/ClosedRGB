#include <iostream>
#include <vector>
#include <string>

// Placeholder for device controllers
// These will be adapted from OpenRGB for your specific hardware

class RGBDevice {
public:
    virtual ~RGBDevice() = default;
    virtual std::string GetName() const = 0;
    virtual void SetColor(uint8_t r, uint8_t g, uint8_t b) = 0;
    virtual void SetMode(const std::string& mode) = 0;
};

int main() {
    std::cout << "ClosedRGB - Minimal RGB Controller\n";
    std::cout << "===============================\n\n";
    std::cout << "No devices loaded yet.\n";
    std::cout << "Add your hardware-specific controllers in src/controllers/\n";

    // TODO: Detect and initialize devices you own
    // std::vector<std::unique_ptr<RGBDevice>> devices;

    return 0;
}
