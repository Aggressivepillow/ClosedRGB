#pragma once

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "smbus/SmbusBus.h"

// Fake SMBus with ENE chips: a register pointer set by word writes to command
// 0x00 (big-endian), reads at 0x81, byte writes at 0x01 and block writes at
// 0x03 (both auto-increment the pointer). Logs every write.
class FakeEneBus : public SmbusWriteBus {
public:
    struct Chip {
        uint16_t ptr = 0;
        std::map<uint16_t, uint8_t> regs;
    };
    std::map<uint8_t, Chip> chips;
    struct Write { uint8_t addr, cmd; };
    std::vector<Write> writes;
    bool blockFails = false;

    void AddChip(uint8_t addr, const char* version, uint8_t leds) {
        Chip c;
        for (int i = 0; i < 16; ++i) c.regs[static_cast<uint16_t>(0x1000 + i)] = i < (int)std::strlen(version) ? version[i] : 0;
        for (int i = 0; i < 16; ++i) c.regs[static_cast<uint16_t>(0xA0 + i)] = 0;  // unused here
        c.regs[0x1C02] = leds;
        chips[addr] = c;
    }
    uint8_t Reg(uint8_t addr, uint16_t reg) { return chips[addr].regs[reg]; }

    std::string Name() const override { return "fake-ene"; }
    int ReadByte(uint8_t a) override { return chips.count(a) ? 0 : -1; }
    int ReadByteData(uint8_t a, uint8_t cmd) override {
        auto it = chips.find(a);
        if (it == chips.end()) return -1;
        if (cmd == 0x81) return it->second.regs[it->second.ptr];
        if (cmd >= 0xA0 && cmd < 0xB0) return cmd - 0xA0;  // ENE signature
        return 0;
    }
    int WriteWordData(uint8_t a, uint8_t cmd, uint16_t v) override {
        writes.push_back({a, cmd});
        if (!chips.count(a) || cmd != 0x00) return -1;
        chips[a].ptr = static_cast<uint16_t>(((v & 0xFF) << 8) | (v >> 8));
        return 0;
    }
    int WriteByteData(uint8_t a, uint8_t cmd, uint8_t v) override {
        writes.push_back({a, cmd});
        if (!chips.count(a) || cmd != 0x01) return -1;
        auto& c = chips[a];
        c.regs[c.ptr++] = v;
        return 0;
    }
    int WriteBlockData(uint8_t a, uint8_t cmd, const uint8_t* d, uint8_t n) override {
        writes.push_back({a, cmd});
        if (blockFails || !chips.count(a) || cmd != 0x03) return -1;
        auto& c = chips[a];
        for (uint8_t i = 0; i < n; ++i) c.regs[c.ptr++] = d[i];
        return 0;
    }
};
