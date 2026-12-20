#include <gtest/gtest.h>

#include <map>
#include <set>

#include "smbus/RamScan.h"

// Fake read-only bus: devices are maps of register -> value. Records every
// address touched.
class FakeBus : public SmbusBus {
public:
    std::map<uint8_t, std::map<uint8_t, int>> devices;
    std::set<uint8_t> touched;
    bool answerReceiveByte = true;

    std::string Name() const override { return "fake"; }
    int ReadByte(uint8_t a) override {
        touched.insert(a);
        if (!devices.count(a) || !answerReceiveByte) return -1;
        return 0;
    }
    int ReadByteData(uint8_t a, uint8_t cmd) override {
        touched.insert(a);
        auto d = devices.find(a);
        if (d == devices.end()) return -1;
        auto r = d->second.find(cmd);
        return r == d->second.end() ? 0xFF : r->second;
    }

    void AddEne(uint8_t a) {
        for (int i = 0; i < 16; ++i) devices[a][static_cast<uint8_t>(0xA0 + i)] = i;
    }
};

TEST(RamScan, AddressListNeverIncludesSpd) {
    for (uint8_t a : RamScan::EneAddresses()) {
        EXPECT_FALSE(a >= 0x50 && a <= 0x57) << int(a);
        EXPECT_LE(a, 0x7F);
    }
    EXPECT_EQ(RamScan::EneAddresses().size(), 16u);
}

TEST(RamScan, FindsEneControllersAndIgnoresOthers) {
    FakeBus bus;
    bus.AddEne(0x70);
    bus.AddEne(0x72);
    bus.devices[0x73][0xA0] = 0x12;  // something else answers
    bus.devices[0x51] = {};          // SPD hub: must never be read
    const auto entries = RamScan::Scan(bus);
    EXPECT_EQ(RamScan::CountEne(entries), 2);
    for (const auto& e : entries) {
        if (e.address == 0x70 || e.address == 0x72) {
            EXPECT_TRUE(e.eneSignature);
        } else if (e.address == 0x73) {
            EXPECT_TRUE(e.responds);
            EXPECT_FALSE(e.eneSignature);
        } else {
            EXPECT_FALSE(e.responds);
        }
    }
    for (int a = 0x50; a <= 0x57; ++a) EXPECT_EQ(bus.touched.count(static_cast<uint8_t>(a)), 0u);
    const std::string report = RamScan::Format(bus.Name(), entries);
    EXPECT_NE(report.find("0x70: ENE"), std::string::npos);
    EXPECT_NE(report.find("0x73: other"), std::string::npos);
    EXPECT_NE(report.find("ENE controllers found: 2"), std::string::npos);
}

TEST(RamScan, FallsBackToReadByteData) {
    FakeBus bus;
    bus.answerReceiveByte = false;
    bus.AddEne(0x77);
    EXPECT_EQ(RamScan::CountEne(RamScan::Scan(bus)), 1);
}

TEST(RamScan, EmptyBusReportsNothing) {
    FakeBus bus;
    const auto entries = RamScan::Scan(bus);
    EXPECT_EQ(RamScan::CountEne(entries), 0);
    EXPECT_NE(RamScan::Format("fake", entries).find("nothing answered"), std::string::npos);
}

TEST(RamScan, NonWindowsHasNoBus) {
#ifndef _WIN32
    std::string err;
    EXPECT_EQ(OpenPawnIOPiix4(0, err), nullptr);
    EXPECT_FALSE(err.empty());
#endif
}
