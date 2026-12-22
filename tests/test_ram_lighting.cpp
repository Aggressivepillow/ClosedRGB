#include <gtest/gtest.h>

#include <thread>

#include "FakeEneBus.h"
#include "HardwareOutput.h"
#include "controllers/ENE_DRAM.h"
#include "smbus/RamLighting.h"

namespace {
// Turns hardware output on for one test and off again afterwards.
struct LiveOutput {
    explicit LiveOutput(bool on) { HardwareOutput::SetEnabled(on); }
    ~LiveOutput() { HardwareOutput::SetEnabled(false); }
};

// Four sticks like the owner's, plus an ENE chip outside the approved range.
FakeEneBus* MakeOwnerBus(std::unique_ptr<SmbusWriteBus>& out) {
    auto bus = std::make_unique<FakeEneBus>();
    for (uint8_t a = 0x70; a <= 0x73; ++a) bus->AddChip(a, "AUDA0-E6K5-0101", 8);
    bus->AddChip(0x74, "AUDA0-E6K5-0101", 8);
    FakeEneBus* raw = bus.get();
    out = std::move(bus);
    return raw;
}

// Passes everything to a FakeEneBus owned by the test.
class ForwardingBus : public SmbusWriteBus {
public:
    explicit ForwardingBus(FakeEneBus& t) : t_(t) {}
    std::string Name() const override { return t_.Name(); }
    int ReadByte(uint8_t a) override { return t_.ReadByte(a); }
    int ReadByteData(uint8_t a, uint8_t c) override { return t_.ReadByteData(a, c); }
    int WriteWordData(uint8_t a, uint8_t c, uint16_t v) override { return t_.WriteWordData(a, c, v); }
    int WriteByteData(uint8_t a, uint8_t c, uint8_t v) override { return t_.WriteByteData(a, c, v); }
    int WriteBlockData(uint8_t a, uint8_t c, const uint8_t* d, uint8_t n) override {
        return t_.WriteBlockData(a, c, d, n);
    }

private:
    FakeEneBus& t_;
};

Color LedColor(FakeEneBus& bus, uint8_t addr, int led) {
    const uint16_t base = static_cast<uint16_t>(0x8100 + 3 * led);  // R, B, G
    return Color(bus.Reg(addr, base), bus.Reg(addr, base + 2), bus.Reg(addr, base + 1));
}
}  // namespace

TEST(RamLighting, FindsOnlyApprovedSticksAndWritesNothingUntilLive) {
    LiveOutput off(false);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr) << info;
    EXPECT_EQ(ram->Addresses(), (std::vector<uint8_t>{0x70, 0x71, 0x72, 0x73}));
    EXPECT_FALSE(ram->Has(0x74));

    ram->SetColors(0x70, {Color(255, 0, 0)});
    ram->Tick();
    EXPECT_TRUE(bus->writes.empty());  // detection and dry run only read
    EXPECT_FALSE(ram->GetStatus(0x70).live);
}

TEST(RamLighting, NoChipsMeansNoDevice) {
    auto bus = std::make_unique<FakeEneBus>();
    std::string info;
    EXPECT_EQ(RamLighting::Create(std::move(bus), info, false), nullptr);
    EXPECT_FALSE(info.empty());
}

TEST(RamLighting, LiveSendsPerLedColoursOnlyToApprovedChips) {
    LiveOutput on(true);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr);

    const std::vector<Color> pattern = {Color(128, 0, 255), Color(255, 255, 255), Color(137, 207, 240)};
    for (uint8_t a = 0x70; a <= 0x73; ++a) ram->SetColors(a, pattern);
    ram->Tick();

    for (uint8_t a = 0x70; a <= 0x73; ++a) {
        const auto st = ram->GetStatus(a);
        EXPECT_TRUE(st.live) << int(a);
        EXPECT_EQ(st.version, "AUDA0-E6K5-0101");
        EXPECT_EQ(st.leds, 8);
        EXPECT_EQ(bus->Reg(a, 0x8020), 1);  // direct mode
        for (int led = 0; led < 8; ++led) EXPECT_EQ(LedColor(*bus, a, led), pattern[led % 3]) << int(a) << " led " << led;
    }
    for (const auto& w : bus->writes) {
        EXPECT_TRUE(w.addr >= 0x70 && w.addr <= 0x73) << int(w.addr);
        EXPECT_TRUE(w.cmd == 0x00 || w.cmd == 0x01 || w.cmd == 0x03) << int(w.cmd);
    }
    // Never the "save to flash" value.
    for (uint8_t a = 0x70; a <= 0x73; ++a) EXPECT_NE(bus->Reg(a, 0x80A0), 0xAA);
}

TEST(RamLighting, UnchangedColoursAreNotResent) {
    LiveOutput on(true);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr);
    ram->SetColors(0x71, {Color(1, 2, 3)});
    ram->Tick();
    const size_t after = bus->writes.size();
    ram->Tick();
    EXPECT_EQ(bus->writes.size(), after);
    ram->SetColors(0x71, {Color(4, 5, 6)});
    ram->Tick();
    EXPECT_GT(bus->writes.size(), after);
    EXPECT_EQ(LedColor(*bus, 0x71, 7), Color(4, 5, 6));
    EXPECT_EQ(ram->GetStatus(0x71).framesSent, 2);
}

TEST(RamLighting, HandsSticksBackWhenOutputOffAndOnDestroy) {
    FakeEneBus shared;  // outlives ram, so the hand-back on destroy can be checked
    for (uint8_t a = 0x70; a <= 0x73; ++a) shared.AddChip(a, "AUDA0-E6K5-0101", 8);
    std::string info;
    auto ram = RamLighting::Create(std::make_unique<ForwardingBus>(shared), info, false);
    ASSERT_NE(ram, nullptr);

    HardwareOutput::SetEnabled(true);
    ram->SetColors(0x72, {Color(9, 9, 9)});
    ram->Tick();
    EXPECT_EQ(shared.Reg(0x72, 0x8020), 1);
    HardwareOutput::SetEnabled(false);
    ram->Tick();
    EXPECT_EQ(shared.Reg(0x72, 0x8020), 0);
    EXPECT_FALSE(ram->GetStatus(0x72).live);

    HardwareOutput::SetEnabled(true);
    ram->Tick();
    EXPECT_EQ(shared.Reg(0x72, 0x8020), 1);
    ram.reset();
    EXPECT_EQ(shared.Reg(0x72, 0x8020), 0);
    HardwareOutput::SetEnabled(false);
}

TEST(RamLighting, UnknownVersionIsNeverWritten) {
    LiveOutput on(true);
    auto owned = std::make_unique<FakeEneBus>();
    owned->AddChip(0x70, "SOMETHING-ELSE", 8);
    FakeEneBus* bus = owned.get();
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr);
    ram->SetColors(0x70, {Color(255, 0, 0)});
    ram->Tick();
    ram->Tick();
    EXPECT_FALSE(ram->GetStatus(0x70).live);
    EXPECT_FALSE(ram->GetStatus(0x70).lastError.empty());
    for (const auto& w : bus->writes) EXPECT_EQ(w.cmd, 0x00);  // only register-pointer writes for reads
}

TEST(RamLighting, FailedWritesRetryLater) {
    LiveOutput on(true);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr);
    ram->SetColors(0x70, {Color(1, 1, 1)});
    ram->Tick();  // init + first frame succeed
    bus->chips.erase(0x70);  // stick stops answering
    ram->SetColors(0x70, {Color(2, 2, 2)});
    ram->Tick();
    EXPECT_FALSE(ram->GetStatus(0x70).live);
    EXPECT_FALSE(ram->GetStatus(0x70).lastError.empty());
    const size_t after = bus->writes.size();
    ram->Tick();  // within the retry delay: nothing sent
    EXPECT_EQ(bus->writes.size(), after);
}

TEST(RamLighting, ThreadSendsColoursFromDevices) {
    LiveOutput on(true);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, true);
    ASSERT_NE(ram, nullptr);

    ENE_DRAM stick(0x73, ram);
    ASSERT_TRUE(stick.Detect());
    EXPECT_FALSE(stick.IsSimulated());
    EXPECT_TRUE(stick.SupportsPattern());
    stick.SetPattern({Color(10, 20, 30), Color(40, 50, 60)});

    bool live = false;
    for (int i = 0; i < 40 && !live; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        live = ram->GetStatus(0x73).live;
    }
    ASSERT_TRUE(live);
    EXPECT_EQ(stick.GetLEDCount(), 8);
    EXPECT_EQ(LedColor(*bus, 0x73, 1), Color(40, 50, 60));
}

TEST(EneDram, SimulatedWithoutBusOrForUnverifiedAddress) {
    ENE_DRAM a(0x70);
    ASSERT_TRUE(a.Detect());
    EXPECT_TRUE(a.IsSimulated());
    EXPECT_FALSE(a.SupportsPattern());
    EXPECT_EQ(a.GetName(), "ENE DRAM (0x70)");
}

TEST(RamLighting, FailedFirstReadIsTriedAgain) {
    LiveOutput on(true);
    std::unique_ptr<SmbusWriteBus> owned;
    FakeEneBus* bus = MakeOwnerBus(owned);
    std::string info;
    auto ram = RamLighting::Create(std::move(owned), info, false);
    ASSERT_NE(ram, nullptr);
    const FakeEneBus::Chip chip = bus->chips[0x70];
    bus->chips.erase(0x70);  // not answering yet
    ram->SetColors(0x70, {Color(1, 2, 3)});
    ram->Tick();
    EXPECT_FALSE(ram->GetStatus(0x70).live);
    bus->chips[0x70] = chip;
    std::this_thread::sleep_for(RamLighting::kRetry + std::chrono::milliseconds(100));
    ram->Tick();
    EXPECT_TRUE(ram->GetStatus(0x70).live);
    EXPECT_TRUE(ram->GetStatus(0x70).lastError.empty());
    EXPECT_EQ(LedColor(*bus, 0x70, 0), Color(1, 2, 3));
}
