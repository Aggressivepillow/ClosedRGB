#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <vector>

#include "smbus/EneController.h"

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

TEST(EneBus, OnlyVerifiedAddressesInApprovedRangeAreWritable) {
    FakeEneBus raw;
    raw.AddChip(0x70, "AUDA0-E6K5-0101", 8);
    raw.AddChip(0x74, "AUDA0-E6K5-0101", 8);
    EneBus bus(raw, {0x70, 0x74, 0x51, 0x72});
    EXPECT_TRUE(bus.Allowed(0x70));
    EXPECT_TRUE(bus.Allowed(0x72));
    EXPECT_FALSE(bus.Allowed(0x74));  // outside the approved 0x70-0x73
    EXPECT_FALSE(bus.Allowed(0x51));  // SPD range, even if passed in
    EXPECT_FALSE(bus.Allowed(0x71));  // not verified
    EXPECT_FALSE(bus.RegisterWrite(0x74, 0x8020, 1));
    EXPECT_FALSE(bus.RegisterWrite(0x51, 0x8020, 1));
    for (const auto& w : raw.writes) EXPECT_TRUE(w.addr == 0x70 || w.addr == 0x72) << int(w.addr);
    EXPECT_TRUE(raw.writes.empty());
}

TEST(EneController, InitReadsVersionAndLedCount) {
    FakeEneBus raw;
    raw.AddChip(0x70, "AUDA0-E6K5-0101", 8);
    EneBus bus(raw, {0x70});
    EneController c(bus, 0x70);
    ASSERT_TRUE(c.Init()) << c.Error();
    EXPECT_EQ(c.Version(), "AUDA0-E6K5-0101");
    EXPECT_EQ(c.LedCount(), 8);
    // Init only moves the register pointer (command 0x00); no data writes.
    for (const auto& w : raw.writes) EXPECT_EQ(w.cmd, 0x00);
}

TEST(EneController, UnknownVersionIsNotUsed) {
    FakeEneBus raw;
    raw.AddChip(0x71, "SOMETHING-ELSE", 8);
    EneBus bus(raw, {0x71});
    EneController c(bus, 0x71);
    EXPECT_FALSE(c.Init());
    EXPECT_FALSE(c.SetDirect(true));
    EXPECT_FALSE(c.SetColors({Color(1, 2, 3)}));
    for (const auto& w : raw.writes) EXPECT_EQ(w.cmd, 0x00);
}

TEST(EneController, DirectModeAndPerLedColours) {
    FakeEneBus raw;
    raw.AddChip(0x73, "AUDA0-E6K5-0101", 4);
    EneBus bus(raw, {0x73});
    EneController c(bus, 0x73);
    ASSERT_TRUE(c.Init());
    ASSERT_TRUE(c.SetDirect(true));
    EXPECT_EQ(raw.Reg(0x73, 0x8020), 1);
    EXPECT_EQ(raw.Reg(0x73, 0x80A0), 1);  // apply (never 0xAA = save)
    ASSERT_TRUE(c.SetColors({Color(10, 20, 30), Color(40, 50, 60)}));
    // V2 direct colours at 0x8100, R,B,G per LED, pattern repeats.
    const uint8_t expect[] = {10, 30, 20, 40, 60, 50, 10, 30, 20, 40, 60, 50};
    for (int i = 0; i < 12; ++i) EXPECT_EQ(raw.Reg(0x73, static_cast<uint16_t>(0x8100 + i)), expect[i]) << i;
    EXPECT_EQ(raw.Reg(0x73, static_cast<uint16_t>(0x8100 + 12)), 0);  // nothing past LED 4
    ASSERT_TRUE(c.SetDirect(false));
    EXPECT_EQ(raw.Reg(0x73, 0x8020), 0);
    for (const auto& w : raw.writes) {
        EXPECT_EQ(w.addr, 0x73);
        EXPECT_TRUE(w.cmd == 0x00 || w.cmd == 0x01 || w.cmd == 0x03) << int(w.cmd);
    }
    for (const auto& kv : raw.chips[0x73].regs) EXPECT_NE(kv.first == 0x80A0 ? kv.second : 0, 0xAA);
}

TEST(EneController, FallsBackToByteWrites) {
    FakeEneBus raw;
    raw.blockFails = true;
    raw.AddChip(0x70, "AUDA0-E6K5-0101", 2);
    EneBus bus(raw, {0x70});
    EneController c(bus, 0x70);
    ASSERT_TRUE(c.Init());
    ASSERT_TRUE(c.SetColors({Color(1, 2, 3)}));
    EXPECT_EQ(raw.Reg(0x70, 0x8100), 1);
    EXPECT_EQ(raw.Reg(0x70, 0x8101), 3);
    EXPECT_EQ(raw.Reg(0x70, 0x8102), 2);
    EXPECT_EQ(raw.Reg(0x70, 0x8105), 2);
}
