// ENE RAM detection checks adapted from OpenRGB ENESMBusControllerDetect.cpp
// (Adam Honse), SPDX-License-Identifier: GPL-2.0-or-later. Read-only subset.

#include "smbus/RamScan.h"

#include <cstdio>
#include <sstream>

namespace RamScan {

const std::vector<uint8_t>& EneAddresses() {
    static const std::vector<uint8_t> addrs = {
        0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
        0x4F, 0x66, 0x67, 0x39, 0x3A, 0x3B, 0x3C, 0x3D,
    };
    return addrs;
}

static std::string Hex(int v) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", v & 0xFF);
    return buf;
}

std::vector<Entry> Scan(SmbusBus& bus) { return Scan(bus, EneAddresses()); }

std::vector<Entry> Scan(SmbusBus& bus, const std::vector<uint8_t>& addresses) {
    std::vector<Entry> out;
    for (uint8_t addr : addresses) {
        if (addr >= 0x50 && addr <= 0x57) continue;  // SPD hub range: never
        Entry e;
        e.address = addr;
        int res = bus.ReadByte(addr);
        if (res < 0) res = bus.ReadByteData(addr, 0x00);
        if (res < 0) {
            out.push_back(e);
            continue;
        }
        e.responds = true;
        e.eneSignature = true;
        for (int reg = 0xA0; reg < 0xB0; ++reg) {
            const int v = bus.ReadByteData(addr, static_cast<uint8_t>(reg));
            if (v != reg - 0xA0) {
                e.eneSignature = false;
                e.detail = "register " + Hex(reg) + " read " + (v < 0 ? std::string("error") : Hex(v)) +
                           ", expected " + Hex(reg - 0xA0);
                break;
            }
        }
        if (e.eneSignature) e.detail = "ENE controller signature found";
        out.push_back(e);
    }
    return out;
}

int CountEne(const std::vector<Entry>& entries) {
    int n = 0;
    for (const auto& e : entries) n += e.eneSignature ? 1 : 0;
    return n;
}

std::string Format(const std::string& busName, const std::vector<Entry>& entries) {
    std::ostringstream os;
    os << "RAM SMBus scan (read-only) on " << busName << "\n";
    int answered = 0;
    for (const auto& e : entries) {
        if (!e.responds) continue;
        ++answered;
        os << "  " << Hex(e.address) << ": " << (e.eneSignature ? "ENE  " : "other") << "  " << e.detail << "\n";
    }
    if (answered == 0) os << "  nothing answered at any ENE address\n";
    os << "ENE controllers found: " << CountEne(entries) << "\n";
    return os.str();
}

}  // namespace RamScan
