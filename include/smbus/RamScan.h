#pragma once

#include "smbus/SmbusBus.h"

#include <cstdint>
#include <string>
#include <vector>

// Read-only search for ENE RGB controllers on the RAM SMBus, using the same
// address list and register check as OpenRGB's ENE DRAM detection, minus
// every step that writes (no slot remapping, no register-pointer writes).
namespace RamScan {

// Addresses ENE RAM controllers can use (OpenRGB ene_ram_addresses). The SPD
// hub range 0x50-0x57 is not in it and is never touched.
const std::vector<uint8_t>& EneAddresses();

struct Entry {
    uint8_t address = 0;
    bool responds = false;      // something answered at this address
    bool eneSignature = false;  // registers 0xA0-0xAF read back 00..0F
    std::string detail;
};

std::vector<Entry> Scan(SmbusBus& bus);
// Same check at the given addresses only (SPD range 0x50-0x57 still skipped).
std::vector<Entry> Scan(SmbusBus& bus, const std::vector<uint8_t>& addresses);

// Human-readable report, one line per address that answered plus a summary.
std::string Format(const std::string& busName, const std::vector<Entry>& entries);

int CountEne(const std::vector<Entry>& entries);

}  // namespace RamScan
