#include "controllers/ENE_DRAM.h"
#include "../Logger.h"
#include <sstream>

ENE_DRAM::ENE_DRAM(uint8_t address) : address_(address) {
    LOG_INFO("ENE DRAM controller created for address 0x" << std::hex << (int)address_);
}

std::string ENE_DRAM::GetName() const {
    std::ostringstream oss;
    oss << "ENE DRAM (0x" << std::hex << (int)address_ << ")";
    return oss.str();
}

bool ENE_DRAM::Detect() {
    // TODO: Use PawnIO / SMBus to probe address
    connected_ = true;
    LOG_INFO("ENE DRAM detected (stub) at 0x" << std::hex << (int)address_);
    return connected_;
}

void ENE_DRAM::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    LOG_INFO("ENE DRAM 0x" << std::hex << (int)address_ << " set color "
             << std::dec << (int)r << "," << (int)g << "," << (int)b);
}

void ENE_DRAM::SetEffect(const Effect& effect) {
    if (!connected_) return;
    LOG_INFO("ENE DRAM set effect: " << effect.name);
}
