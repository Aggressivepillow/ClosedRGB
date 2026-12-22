// ENE SMBus RGB controller, ported from OpenRGB (Adam Honse),
// SPDX-License-Identifier: GPL-2.0-or-later. See EneController.h.

#include "smbus/EneController.h"

#include <cstring>

namespace {
constexpr uint8_t kCmdPointer = 0x00;
constexpr uint8_t kCmdByte = 0x01;
constexpr uint8_t kCmdBlock = 0x03;
constexpr uint8_t kCmdRead = 0x81;
// The owner approved writes to 0x70-0x73 only (where the scan found the four
// sticks). Widen only with their OK.
constexpr uint8_t kFirstAllowed = 0x70;
constexpr uint8_t kLastAllowed = 0x73;
}  // namespace

EneBus::EneBus(SmbusWriteBus& bus, const std::set<uint8_t>& verifiedAddresses) : bus_(bus) {
    for (uint8_t a : verifiedAddresses) {
        if (a >= kFirstAllowed && a <= kLastAllowed) allowed_.insert(a);
    }
}

bool EneBus::Allowed(uint8_t address) const { return allowed_.count(address) != 0; }

bool EneBus::SetPointer(uint8_t address, uint16_t reg) {
    if (!Allowed(address)) return false;
    // ENE takes the register big-endian in an SMBus word write to command 0.
    const uint16_t swapped = static_cast<uint16_t>(((reg << 8) & 0xFF00) | ((reg >> 8) & 0x00FF));
    return bus_.WriteWordData(address, kCmdPointer, swapped) >= 0;
}

int EneBus::RegisterRead(uint8_t address, uint16_t reg) {
    if (!SetPointer(address, reg)) return -1;
    return bus_.ReadByteData(address, kCmdRead);
}

bool EneBus::RegisterWrite(uint8_t address, uint16_t reg, uint8_t value) {
    if (!SetPointer(address, reg)) return false;
    return bus_.WriteByteData(address, kCmdByte, value) >= 0;
}

bool EneBus::RegisterWriteBlock(uint8_t address, uint16_t reg, const uint8_t* data, uint8_t size) {
    if (size == 0 || size > 3 || !data) return false;  // ENE max block over SMBus is 3
    if (!SetPointer(address, reg)) return false;
    if (bus_.WriteBlockData(address, kCmdBlock, data, size) >= 0) return true;
    // Fall back to single bytes, as OpenRGB does (the pointer auto-increments).
    for (uint8_t i = 0; i < size; ++i) {
        if (bus_.WriteByteData(address, kCmdByte, data[i]) < 0) return false;
    }
    return true;
}

EneController::EneController(EneBus& bus, uint8_t address) : bus_(bus), address_(address) {}

bool EneController::IsKnownVersion(const std::string& v, uint16_t& directReg) {
    // RAM controllers OpenRGB supports; the owner's G.Skill DDR5 reports the
    // second-generation AUDA0-E6K5-0101 (per the repo's hardware notes).
    if (v == "AUDA0-E6K5-0101") {
        directReg = kRegColorsDirectV2;
        return true;
    }
    if (v == "DIMM_LED-0102" || v == "DIMM_LED-0103") {
        directReg = kRegColorsDirect;
        return true;
    }
    return false;
}

bool EneController::Init() {
    supported_ = false;
    readFailed_ = false;
    if (!bus_.Allowed(address_)) {
        error_ = "address not verified as an ENE chip";
        return false;
    }
    char name[17] = {};
    for (int i = 0; i < 16; ++i) {
        const int v = bus_.RegisterRead(address_, static_cast<uint16_t>(kRegDeviceName + i));
        if (v < 0) {
            readFailed_ = true;
            error_ = "could not read the version string";
            return false;
        }
        name[i] = static_cast<char>(v);
    }
    name[15] = '\0';
    version_ = name;

    char micron[17] = {};
    for (int i = 0; i < 16; ++i) {
        const int v = bus_.RegisterRead(address_, static_cast<uint16_t>(kRegMicronCheck + i));
        micron[i] = static_cast<char>(v < 0 ? 0 : v);
    }
    if (std::strncmp(micron, "Micron", 6) == 0) {
        error_ = "Micron module (not supported)";
        return false;
    }

    config_.assign(64, 0);
    for (int i = 0; i < 64; ++i) {
        const int v = bus_.RegisterRead(address_, static_cast<uint16_t>(kRegConfigTable + i));
        if (v < 0) {
            readFailed_ = true;
            error_ = "could not read the config table";
            return false;
        }
        config_[i] = static_cast<uint8_t>(v);
    }
    ledCount_ = config_[kConfigLedCount];

    if (!IsKnownVersion(version_, directReg_)) {
        error_ = "unknown controller version '" + version_ + "'";
        return false;
    }
    if (ledCount_ < 1 || ledCount_ > kMaxLeds) {
        error_ = "unexpected LED count " + std::to_string(ledCount_);
        return false;
    }
    supported_ = true;
    error_.clear();
    return true;
}

bool EneController::SetDirect(bool on) {
    if (!supported_) return false;
    return bus_.RegisterWrite(address_, kRegDirect, on ? 1 : 0) &&
           bus_.RegisterWrite(address_, kRegApply, kApplyVal);
}

bool EneController::SetColors(const std::vector<Color>& colors) {
    if (!supported_ || colors.empty()) return false;
    // ENE order per LED: R, B, G. Sent 3 bytes (one LED) per block.
    for (int i = 0; i < ledCount_; ++i) {
        const Color& c = colors[static_cast<size_t>(i) % colors.size()];
        const uint8_t buf[3] = {c.r, c.b, c.g};
        if (!bus_.RegisterWriteBlock(address_, static_cast<uint16_t>(directReg_ + 3 * i), buf, 3)) return false;
    }
    return true;
}
