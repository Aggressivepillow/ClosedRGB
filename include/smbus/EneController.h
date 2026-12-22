#pragma once

#include "Color.h"
#include "smbus/SmbusBus.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

// ENE SMBus RGB controller on RAM (G.Skill Trident Z5 and similar).
// Protocol ported from OpenRGB ENESMBusController / ENESMBusInterface_i2c_smbus
// (Adam Honse), SPDX-License-Identifier: GPL-2.0-or-later.
//
// Safety:
//  - EneBus only writes to addresses that passed the read-only ENE signature
//    check (RamScan) and lie in 0x70-0x73 (the owner's approved range), and only to the ENE command bytes
//    0x00 (register pointer), 0x01 (byte) and 0x03 (block). Everything else is
//    refused, so the SPD hub (0x50-0x57) cannot be written.
//  - No address remapping and never the 0xAA "save to flash" value: colours
//    last until power-off; ClosedRGB sets them again at each start.
//  - Colour writes only for firmware versions on a known list.

// Guarded write access for ENE chips.
class EneBus {
public:
    EneBus(SmbusWriteBus& bus, const std::set<uint8_t>& verifiedAddresses);

    bool Allowed(uint8_t address) const;

    int RegisterRead(uint8_t address, uint16_t reg);
    bool RegisterWrite(uint8_t address, uint16_t reg, uint8_t value);
    bool RegisterWriteBlock(uint8_t address, uint16_t reg, const uint8_t* data, uint8_t size);

    SmbusWriteBus& Raw() { return bus_; }

private:
    bool SetPointer(uint8_t address, uint16_t reg);

    SmbusWriteBus& bus_;
    std::set<uint8_t> allowed_;
};

class EneController {
public:
    // Registers (OpenRGB ENESMBusController.h).
    static constexpr uint16_t kRegDeviceName = 0x1000;     // 16 bytes
    static constexpr uint16_t kRegMicronCheck = 0x1030;
    static constexpr uint16_t kRegConfigTable = 0x1C00;    // 64 bytes
    static constexpr uint16_t kRegColorsDirect = 0x8000;   // v1
    static constexpr uint16_t kRegColorsDirectV2 = 0x8100;
    static constexpr uint16_t kRegDirect = 0x8020;
    static constexpr uint16_t kRegApply = 0x80A0;
    static constexpr uint8_t kApplyVal = 0x01;
    static constexpr int kConfigLedCount = 0x02;
    static constexpr int kMaxLeds = 10;  // v2 direct colour block: 30 bytes

    EneController(EneBus& bus, uint8_t address);

    // Reads the version string and config table (register reads; each sets
    // the ENE register pointer). False if the chip is not a supported RAM
    // controller; then nothing else will be written.
    bool Init();

    uint8_t Address() const { return address_; }
    const std::string& Version() const { return version_; }
    int LedCount() const { return ledCount_; }
    bool Supported() const { return supported_; }
    std::string Error() const { return error_; }
    // Init() failed because a read failed, so trying again may work.
    bool ReadFailed() const { return readFailed_; }

    // Direct (software) mode on/off. Off returns the stick to its own effect.
    bool SetDirect(bool on);
    // Per-LED colours (repeated if fewer than LedCount()).
    bool SetColors(const std::vector<Color>& colors);

    static bool IsKnownVersion(const std::string& version, uint16_t& directReg);

private:
    EneBus& bus_;
    uint8_t address_;
    std::string version_;
    std::vector<uint8_t> config_;
    int ledCount_ = 0;
    uint16_t directReg_ = kRegColorsDirectV2;
    bool supported_ = false;
    bool readFailed_ = false;
    std::string error_;
};
