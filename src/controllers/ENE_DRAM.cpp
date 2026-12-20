#include "controllers/ENE_DRAM.h"
#include "Logger.h"
#include <sstream>

ENE_DRAM::ENE_DRAM(uint8_t address) : address_(address) {}

std::string ENE_DRAM::GetName() const {
    std::ostringstream oss;
    oss << "ENE DRAM (0x" << std::hex << (int)address_ << ")";
    return oss.str();
}

bool ENE_DRAM::Detect() {
    // SMBus access is deliberately not implemented yet. Writing to the wrong
    // SMBus address can corrupt the RAM's SPD EEPROM, so this controller must
    // never touch the bus until OpenRGB's ENE detection checks are ported and
    // reviewed. Until then it is always a simulated device.
    connected_ = true;
    simulated_ = true;
    LOG_INFO("ENE DRAM 0x" << std::hex << (int)address_ << std::dec
             << ": SMBus not implemented, using a simulated device");
    return true;
}

void ENE_DRAM::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_DEBUG("ENE DRAM 0x" << std::hex << (int)address_ << " set color "
              << std::dec << (int)r << "," << (int)g << "," << (int)b);
}

void ENE_DRAM::SetMode(const std::string& mode) {
    if (!connected_) return;
    LOG_DEBUG("ENE DRAM set mode: " << mode);
}

void ENE_DRAM::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_DEBUG("ENE DRAM set effect: " << effect.name);
}
