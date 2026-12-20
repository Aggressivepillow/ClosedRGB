#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <map>
#include <memory>

#include "HardwareOutput.h"
#include "controllers/CommanderCoreXTProtocol.h"
#include "controllers/CommanderCoreXTSession.h"
#include "controllers/CorsairCommanderCoreXT.h"

namespace CC = CommanderCoreXT;

// ---------------------------------------------------------------------------
// Fake Commander Core XT: understands the command set the session uses and
// keeps endpoint contents, so tests can check what would reach the device.
// ---------------------------------------------------------------------------
struct FakeDeviceState {
    std::vector<std::vector<uint8_t>> written;        // every packet received
    std::map<uint16_t, std::vector<uint8_t>> store;   // endpoint -> payload
    std::map<uint16_t, std::vector<uint8_t>> writes;  // endpoint -> last written payload
    std::vector<uint16_t> writeOrder;                 // endpoints in write order
    bool awake = false;
    int wakeCount = 0;
    int sleepCount = 0;
    bool failWrites = false;
};

static uint16_t Key(uint8_t a, uint8_t b) { return static_cast<uint16_t>(a << 8 | b); }

class FakeTransport : public HidTransport {
public:
    explicit FakeTransport(std::shared_ptr<FakeDeviceState> st) : st_(std::move(st)) {}

    bool Write(const std::vector<uint8_t>& p) override {
        if (st_->failWrites) return false;
        EXPECT_EQ(p.size(), CC::kPacketSize);
        EXPECT_EQ(p[0], 0x00);
        EXPECT_EQ(p[1], 0x08);
        st_->written.push_back(p);

        std::vector<uint8_t> r(CC::kPacketSize - 1, 0x00);
        r[0] = 0x00;
        r[1] = p[2];
        const uint8_t c0 = p[2], c1 = p[3];
        if (c0 == 0x02 && c1 == 0x13) {
            r[3] = 1; r[4] = 4; r[5] = 62;
        } else if (c0 == 0x01 && c1 == 0x03) {
            if (p[5] == 0x02) { st_->awake = true; ++st_->wakeCount; }
            if (p[5] == 0x01) { st_->awake = false; ++st_->sleepCount; }
        } else if (c0 == 0x0D) {
            endpoint_ = Key(p[4], p[5]);
        } else if (c0 == 0x08) {
            auto type = DataType(endpoint_);
            r[3] = type.first; r[4] = type.second;
            const auto& data = st_->store[endpoint_];
            std::copy(data.begin(), data.end(), r.begin() + 5);
        } else if (c0 == 0x06) {
            pendingLen_ = static_cast<size_t>(p[4] | (p[5] << 8)) - 2;
            pending_.assign(p.begin() + 10, p.begin() + 10 + std::min(pendingLen_, CC::kPacketSize - 10));
        } else if (c0 == 0x07) {
            const size_t n = std::min(pendingLen_ - pending_.size(), CC::kPacketSize - 4);
            pending_.insert(pending_.end(), p.begin() + 4, p.begin() + 4 + n);
        } else if (c0 == 0x05) {
            if (pendingLen_ > 0) {
                EXPECT_EQ(pending_.size(), pendingLen_);
                st_->writes[endpoint_] = pending_;
                st_->writeOrder.push_back(endpoint_);
                if (endpoint_ == Key(0x60, 0x6D) || endpoint_ == Key(0x61, 0x6D)) {
                    st_->store[endpoint_] = pending_;
                }
            }
            pending_.clear();
            pendingLen_ = 0;
        }
        queue_.push_back(r);
        return true;
    }

    int Read(std::vector<uint8_t>& out, size_t, int timeoutMs) override {
        // timeoutMs == 0 is the "drain stale reports" call: this fake never
        // leaves stale reports, so report nothing pending.
        if (queue_.empty() || timeoutMs == 0) {
            out.clear();
            return 0;
        }
        out = queue_.front();
        queue_.pop_front();
        return static_cast<int>(out.size());
    }

private:
    static std::pair<uint8_t, uint8_t> DataType(uint16_t ep) {
        switch (ep) {
            case 0x1700: return {0x06, 0x00};
            case 0x1A00: return {0x09, 0x00};
            case 0x2100: return {0x10, 0x00};
            case 0x606D: return {0x03, 0x00};
            case 0x616D: return {0x04, 0x00};
            default: return {0xEE, 0xEE};
        }
    }

    std::shared_ptr<FakeDeviceState> st_;
    std::deque<std::vector<uint8_t>> queue_;
    uint16_t endpoint_ = 0;
    std::vector<uint8_t> pending_;
    size_t pendingLen_ = 0;
};

static std::shared_ptr<FakeDeviceState> MakeDevice(uint8_t mode, uint8_t pct) {
    auto st = std::make_shared<FakeDeviceState>();
    // 6 fans: 1 and 2 spinning and connected (fan 1 could be the pump).
    st->store[0x1700] = {6, 0xDC, 0x05, 0xDC, 0x05, 0, 0, 0, 0, 0, 0, 0, 0};  // 1500 rpm x2
    st->store[0x1A00] = {6, 0x07, 0x07, 0x01, 0x01, 0x01, 0x01};
    st->store[0x2100] = {2, 0x00, 0x3B, 0x01, 0x01, 0x00, 0x00};               // 31.5 C, none
    st->store[0x606D] = {6, mode, mode, mode, mode, mode, mode};
    st->store[0x616D] = {6, pct, 0, pct, 0, pct, 0, pct, 0, pct, 0, pct, 0};
    return st;
}

// ---------------------------------------------------------------------------
// Protocol
// ---------------------------------------------------------------------------

TEST(CommanderCoreXTProtocol, CommandLayout) {
    auto p = CC::BuildCommand(0x0D, 0x00, {0x22, 0x00});
    ASSERT_EQ(p.size(), 385u);
    EXPECT_EQ(p[0], 0x00);
    EXPECT_EQ(p[1], 0x08);
    EXPECT_EQ(p[2], 0x0D);
    EXPECT_EQ(p[3], 0x00);
    EXPECT_EQ(p[4], 0x22);
    EXPECT_EQ(p[6], 0x00);
    auto sleep = CC::BuildSleep();
    EXPECT_EQ(sleep[2], 0x01); EXPECT_EQ(sleep[3], 0x03); EXPECT_EQ(sleep[5], 0x01);
    auto wake = CC::BuildWake();
    EXPECT_EQ(wake[5], 0x02);
}

TEST(CommanderCoreXTProtocol, RgbWriteSplitsAcrossPackets) {
    auto data = CC::BuildSolidColorRgb(Color(1, 2, 3), 0);
    ASSERT_EQ(data.size(), 6u * 34u * 3u);  // 612
    auto seq = CC::BuildWriteSequence(CC::kEndpointRgb, CC::kDataTypeRgb, data);
    ASSERT_EQ(seq.size(), 4u);  // open, write(375), write-more(237), close
    EXPECT_EQ(seq[0][2], 0x0D);
    EXPECT_EQ(seq[0][4], 0x22);
    EXPECT_EQ(seq[1][2], 0x06);
    EXPECT_EQ(seq[1][4] | (seq[1][5] << 8), 614);  // data + 2 type bytes
    EXPECT_EQ(seq[1][8], 0x12);
    EXPECT_EQ(seq[1][10], 1);
    EXPECT_EQ(seq[1][11], 2);
    EXPECT_EQ(seq[1][12], 3);
    EXPECT_EQ(seq[2][2], 0x07);
    EXPECT_EQ(seq[3][2], 0x05);
    EXPECT_EQ(seq[3][3], 0x01);
}

TEST(CommanderCoreXTProtocol, FanModeConfigMatchesOpenRGB) {
    std::vector<uint8_t> expected = {0x07, 0x00, 0x01, 0x06, 0x01, 0x06, 0x01, 0x06,
                                     0x01, 0x06, 0x01, 0x06, 0x01, 0x06, 0x00};
    EXPECT_EQ(CC::BuildFanModeConfig(false), expected);
    auto ext = CC::BuildFanModeConfig(true);
    EXPECT_EQ(ext[1], 0x01);
    EXPECT_EQ(ext[2], 0x01);
    EXPECT_EQ(ext[3], 0x01);
    EXPECT_EQ(ext[4], 0x06);
}

TEST(CommanderCoreXTProtocol, ParsesReadouts) {
    EXPECT_EQ(CC::ParseSpeeds({2, 0xDC, 0x05, 0x00, 0x00}), (std::vector<int>{1500, 0}));
    EXPECT_EQ(CC::ParseConnected({3, 0x07, 0x01, 0x07}), (std::vector<bool>{true, false, true}));
    auto t = CC::ParseTemps({2, 0x00, 0x3B, 0x01, 0x01, 0x00, 0x00});
    ASSERT_EQ(t.size(), 2u);
    EXPECT_FLOAT_EQ(t[0], 31.5f);
    EXPECT_NE(t[1], t[1]);  // NaN: probe 2 not connected
    EXPECT_TRUE(CC::ParseSpeeds({}).empty());
    EXPECT_EQ(CC::ParseSpeeds({5, 1, 0}).size(), 1u);  // truncated payload is bounded
}

TEST(CommanderCoreXTProtocol, MaxSpeedPayloads) {
    std::vector<uint8_t> modes = {2, 0x02, 0x00};
    std::vector<uint8_t> pcts = {2, 40, 0, 100, 0};
    EXPECT_FALSE(CC::AllPortsAtMax(modes, pcts));
    EXPECT_EQ(CC::BuildAllFixedMode(modes), (std::vector<uint8_t>{2, 0, 0}));
    EXPECT_EQ(CC::BuildAll100Percent(pcts), (std::vector<uint8_t>{2, 100, 0, 100, 0}));
    EXPECT_TRUE(CC::AllPortsAtMax(CC::BuildAllFixedMode(modes), CC::BuildAll100Percent(pcts)));
    EXPECT_TRUE(CC::BuildAllFixedMode({}).empty());
    EXPECT_TRUE(CC::BuildAll100Percent({3, 1}).empty());  // too short
    EXPECT_FALSE(CC::AllPortsAtMax({2, 0, 0}, {3, 100, 0, 100, 0, 100, 0}));  // count mismatch
}

// ---------------------------------------------------------------------------
// Session against the fake device
// ---------------------------------------------------------------------------

TEST(CommanderCoreXTSession, OpenSetsAllFansToFixed100PercentFirst) {
    auto dev = MakeDevice(/*curve*/ 0x02, /*pct*/ 40);
    CommanderCoreXTSession s(std::make_unique<FakeTransport>(dev));
    ASSERT_TRUE(s.Open()) << s.LastError();
    EXPECT_TRUE(s.FansAtMax());
    EXPECT_TRUE(dev->awake);
    EXPECT_EQ(s.Firmware(), "v1.4.62");

    // Percent table written before the mode switch, then both are at max.
    auto pctPos = std::find(dev->writeOrder.begin(), dev->writeOrder.end(), 0x616D);
    auto modePos = std::find(dev->writeOrder.begin(), dev->writeOrder.end(), 0x606D);
    ASSERT_NE(pctPos, dev->writeOrder.end());
    ASSERT_NE(modePos, dev->writeOrder.end());
    EXPECT_LT(pctPos, modePos);
    EXPECT_TRUE(CC::AllPortsAtMax(dev->store[0x606D], dev->store[0x616D]));

    // Readouts
    ASSERT_GE(s.FanRpm().size(), 2u);
    EXPECT_EQ(s.FanRpm()[0], 1500);
    ASSERT_FALSE(s.ProbeTempsC().empty());
    EXPECT_FLOAT_EQ(s.ProbeTempsC()[0], 31.5f);

    // Never a curve write.
    EXPECT_EQ(dev->writes.count(0x626D), 0u);
}

TEST(CommanderCoreXTSession, NoSpeedWriteWhenAlreadyAtMax) {
    auto dev = MakeDevice(0x00, 100);
    CommanderCoreXTSession s(std::make_unique<FakeTransport>(dev));
    ASSERT_TRUE(s.Open());
    EXPECT_TRUE(s.FansAtMax());
    EXPECT_EQ(dev->writes.count(0x606D), 0u);
    EXPECT_EQ(dev->writes.count(0x616D), 0u);
}

TEST(CommanderCoreXTSession, SendColorWritesRgbAndCloseReturnsToHardwareMode) {
    auto dev = MakeDevice(0x00, 100);
    {
        CommanderCoreXTSession s(std::make_unique<FakeTransport>(dev));
        ASSERT_TRUE(s.Open());
        ASSERT_TRUE(s.SendColor(Color(10, 20, 30)));
        const auto& rgb = dev->writes[0x2200];
        ASSERT_EQ(rgb.size(), 612u);
        EXPECT_EQ(rgb[0], 10);
        EXPECT_EQ(rgb[611], 30);
        ASSERT_TRUE(s.Keepalive());
    }  // destructor closes
    EXPECT_FALSE(dev->awake);
    EXPECT_EQ(dev->sleepCount, 1);
    auto last = dev->written.back();
    EXPECT_EQ(last[2], 0x01);
    EXPECT_EQ(last[5], 0x01);  // sleep is the final packet
}

TEST(CommanderCoreXTSession, StoppedFanTripsSafetyAndReturnsToHardwareMode) {
    auto dev = MakeDevice(0x00, 100);
    CommanderCoreXTSession s(std::make_unique<FakeTransport>(dev));
    ASSERT_TRUE(s.Open());
    ASSERT_TRUE(s.Poll());

    dev->store[0x1700][1] = 0;  // fan 1 now reads 0 rpm
    dev->store[0x1700][2] = 0;
    EXPECT_FALSE(s.Poll());
    EXPECT_TRUE(s.SafetyTripped());
    EXPECT_FALSE(s.IsOpen());
    EXPECT_FALSE(dev->awake);
    EXPECT_FALSE(s.Open());  // stays stopped
}

TEST(CommanderCoreXTSession, WriteFailureFailsOpen) {
    auto dev = MakeDevice(0x00, 100);
    dev->failWrites = true;
    CommanderCoreXTSession s(std::make_unique<FakeTransport>(dev));
    EXPECT_FALSE(s.Open());
    EXPECT_FALSE(s.LastError().empty());
}

// ---------------------------------------------------------------------------
// Device wrapper and the hardware-output switch
// ---------------------------------------------------------------------------

TEST(CorsairCommanderCoreXTDevice, DryRunNeverOpensDevice) {
    HardwareOutput::SetEnabled(false);
    int opens = 0;
    auto dev = MakeDevice(0x00, 100);
    CorsairCommanderCoreXT c([&] { ++opens; return std::make_unique<FakeTransport>(dev); });
    ASSERT_TRUE(c.Detect());
    c.SetColor(1, 2, 3);
    c.Tick();
    EXPECT_EQ(opens, 0);
    EXPECT_TRUE(dev->written.empty());
}

TEST(CorsairCommanderCoreXTDevice, LiveSendsColorAndTurningOffRestoresHardwareMode) {
    auto dev = MakeDevice(0x02, 50);
    {
        CorsairCommanderCoreXT c([&] { return std::make_unique<FakeTransport>(dev); });
        ASSERT_TRUE(c.Detect());
        HardwareOutput::SetEnabled(true);
        c.SetColor(200, 100, 50);
        auto st = c.GetStatus();
        EXPECT_TRUE(st.live) << st.lastError;
        EXPECT_TRUE(st.fansAtMax);
        // RGB LED port (where the pump is chained) on, with 64 LEDs, plus
        // 6 fan ports x 34 LEDs.
        EXPECT_EQ(dev->writes[0x1E00].size() > 2 ? dev->writes[0x1E00][1] : 0, 0x01);
        EXPECT_EQ(dev->writes[0x1D00].size() > 1 ? dev->writes[0x1D00][1] : 0, 64);
        EXPECT_EQ(dev->writes[0x2200].size(), (64u + 204u) * 3u);
        EXPECT_EQ(dev->writes[0x2200].empty() ? 0 : dev->writes[0x2200][0], 200);

        HardwareOutput::SetEnabled(false);
        c.Tick();
        EXPECT_FALSE(c.GetStatus().live);
        EXPECT_FALSE(dev->awake);
    }
    HardwareOutput::SetEnabled(false);
}

// ---------------------------------------------------------------------------
// Self-test (dry run) must pass on any machine.
// ---------------------------------------------------------------------------
#include "SelfTest.h"
#include <sstream>

TEST(SelfTest, DryRunPasses) {
    std::ostringstream out;
    EXPECT_EQ(RunSelfTest(false, out), 0) << out.str();
    EXPECT_NE(out.str().find("RESULT: PASS"), std::string::npos);
    EXPECT_FALSE(HardwareOutput::Enabled());
}

TEST(CommanderCoreXTProtocol, ParsesLedCounts) {
    // [00][cmd][?][type0][type1][count][..][..] then 4 bytes per port, LE16 at +0.
    std::vector<uint8_t> r(CC::kPacketSize, 0);
    r[5] = 3;
    r[8] = 22;            // port 0
    r[12] = 0x22;         // port 1: 34
    r[16] = 0x2C; r[17] = 0x01;  // port 2: 300
    EXPECT_EQ(CC::ParseLedCounts(r), (std::vector<int>{22, 34, 300}));
    EXPECT_TRUE(CC::ParseLedCounts({0, 1, 2}).empty());
}
