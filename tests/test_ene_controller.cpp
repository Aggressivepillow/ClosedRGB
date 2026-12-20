#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <vector>

#include "smbus/EneController.h"
#include "FakeEneBus.h"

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
