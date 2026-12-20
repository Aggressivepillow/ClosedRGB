#include "controllers/ENE_DRAM.h"

#include "Logger.h"
#include "smbus/RamLighting.h"

#include <sstream>

ENE_DRAM::ENE_DRAM(uint8_t address, std::shared_ptr<RamLighting> ram) : address_(address), ram_(std::move(ram)) {}

std::string ENE_DRAM::GetName() const {
    std::ostringstream oss;
    oss << "ENE DRAM (0x" << std::hex << (int)address_ << ")";
    return oss.str();
}

bool ENE_DRAM::Detect() {
    connected_ = true;
    simulated_ = !(ram_ && ram_->Has(address_));
    if (simulated_) {
        ram_.reset();
        LOG_INFO("ENE DRAM 0x" << std::hex << (int)address_ << std::dec << ": using a simulated device");
    }
    return true;
}

void ENE_DRAM::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    if (ram_) {
        ram_->SetColors(address_, {Color(r, g, b)});
        return;
    }
    LOG_DEBUG("ENE DRAM 0x" << std::hex << (int)address_ << " set color " << std::dec << (int)r << ","
                            << (int)g << "," << (int)b);
}

void ENE_DRAM::SetPattern(const std::vector<Color>& colors) {
    if (!connected_ || colors.empty()) return;
    if (ram_) {
        ram_->SetColors(address_, colors);
        return;
    }
    SetColor(colors[0].r, colors[0].g, colors[0].b);
}

void ENE_DRAM::SetMode(const std::string& mode) {
    if (!connected_) return;
    LOG_DEBUG("ENE DRAM set mode: " << mode);
}

void ENE_DRAM::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_DEBUG("ENE DRAM set effect: " << effect.name);
}

int ENE_DRAM::GetLEDCount() const {
    if (ram_) {
        const int n = ram_->GetStatus(address_).leds;
        if (n > 0) return n;
    }
    return 8;
}
