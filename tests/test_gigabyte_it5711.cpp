#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <thread>
#include <vector>

#include "HardwareOutput.h"
#include "controllers/Fusion2Protocol.h"
#include "controllers/GigabyteIT5711.h"

namespace F2 = Fusion2;

// ---------------------------------------------------------------------------
// Fake IT5711: records feature reports and answers the info request.
// ---------------------------------------------------------------------------
struct FakeIt5711State {
    std::vector<std::vector<uint8_t>> sent;
    int opens = 0;
    bool failWrites = false;
    bool answerInfo = true;
    uint8_t supportFlags = F2::kSupportsLampArray;
};

static std::vector<uint8_t> InfoReply(uint8_t flags) {
    std::vector<uint8_t> r(F2::kPacketSize, 0);
    r[0] = F2::kReportId;
    r[1] = 0x01;
    r[4] = 3; r[5] = 5; r[6] = 0; r[7] = 4;  // firmware 3.5.0.4
    r[11] = flags;
    const char name[] = "IT5711-GIGABYTE V3.5.0.4";
    for (size_t i = 0; i + 1 < sizeof(name); ++i) r[12 + i] = static_cast<uint8_t>(name[i]);
    r[56] = 0x00; r[57] = 0xC0; r[58] = 0x11; r[59] = 0x57;  // chip id 0x5711C000
    return r;
}

class FakeIt5711 : public HidTransport {
public:
    explicit FakeIt5711(std::shared_ptr<FakeIt5711State> st) : st_(std::move(st)) {}
    bool Write(const std::vector<uint8_t>&) override {
        ADD_FAILURE() << "IT5711 must only receive feature reports";
        return false;
    }
    int Read(std::vector<uint8_t>& out, size_t, int) override {
        out.clear();
        return 0;
    }
    bool SendFeature(const std::vector<uint8_t>& p) override {
        if (st_->failWrites) return false;
        EXPECT_EQ(p.size(), F2::kPacketSize);
        EXPECT_EQ(p[0], F2::kReportId);
        st_->sent.push_back(p);
        return true;
    }
    int GetFeature(uint8_t id, std::vector<uint8_t>& out, size_t maxLen) override {
        EXPECT_EQ(id, F2::kReportId);
        EXPECT_GE(maxLen, F2::kPacketSize);
        if (!st_->answerInfo || st_->sent.empty()) {
            out.clear();
            return -1;
        }
        if (st_->sent.back()[1] == F2::kCmdGetInfo) {
            out = InfoReply(st_->supportFlags);
        } else if (st_->sent.back()[1] == F2::kCmdGetCalibration) {
            out.assign(F2::kPacketSize, 0);
            out[0] = F2::kReportId;
            // strip4 (I/O cover): G,R,B  -> r at 1, g at 0, b at 2
            out[12] = 0x02; out[13] = 0x00; out[14] = 0x01;
            // strip5: invalid (all zero) -> default R,G,B
        } else {
            out.clear();
            return -1;
        }
        return static_cast<int>(out.size());
    }

private:
    std::shared_ptr<FakeIt5711State> st_;
};

static GigabyteIT5711::TransportFactory FactoryFor(std::shared_ptr<FakeIt5711State> st) {
    return [st] {
        ++st->opens;
        return std::make_unique<FakeIt5711>(st);
    };
}

// Header bytes a packet may legally carry: info, lamp array, beat, strip mode,
// apply, zone resets (all effect registers but LED_C's) and the direct headers
// of the driven zones. Anything else (LED_C 0x24, D_LED4 0x63, flash save
// 0x5E, calibration 0x33, LED counts 0x34) must never be sent.
static bool AllowedHeader(uint8_t h) {
    if (h == 0x24) return false;
    if ((h >= 0x20 && h <= 0x27) || (h >= 0x90 && h <= 0x92)) return true;
    if (h == F2::kCmdGetInfo || h == F2::kCmdGetCalibration || h == F2::kCmdLampArray ||
        h == F2::kCmdBeat || h == F2::kCmdStripMode || h == F2::kCmdApply)
        return true;
    for (const auto& z : F2::LightingZones()) {
        const int effectHeader = z.ledIndex < 8 ? 0x20 + z.ledIndex : 0x90 + (z.ledIndex - 8);
        if (h == effectHeader || h == z.directHeader) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Protocol
// ---------------------------------------------------------------------------
TEST(Fusion2Protocol, StaticEffectLayoutMatchesOpenRGB) {
    auto p = F2::BuildStaticEffect(9, Color(0x11, 0x22, 0x33));
    ASSERT_EQ(p.size(), F2::kPacketSize);
    EXPECT_EQ(p[0], 0xCC);
    EXPECT_EQ(p[1], 0x91);                       // LED10 -> 0x90 + 1
    EXPECT_EQ(p[2], 0x00); EXPECT_EQ(p[3], 0x02);  // zone mask 1 << 9, little endian
    EXPECT_EQ(p[4], 0x00); EXPECT_EQ(p[5], 0x00);
    EXPECT_EQ(p[11], F2::kEffectStatic);
    EXPECT_EQ(p[12], 0xFF);                      // max brightness
    EXPECT_EQ(p[14], 0x33); EXPECT_EQ(p[15], 0x22); EXPECT_EQ(p[16], 0x11);  // B, G, R
    for (size_t i = 17; i < p.size(); ++i) EXPECT_EQ(p[i], 0) << "byte " << i;

    auto low = F2::BuildStaticEffect(4, Color(1, 2, 3));
    EXPECT_EQ(low[1], 0x24);
    EXPECT_EQ(low[2], 0x10);
    EXPECT_TRUE(F2::BuildStaticEffect(11, Color()).empty());
    EXPECT_TRUE(F2::BuildStaticEffect(-1, Color()).empty());
}

TEST(Fusion2Protocol, ApplyAndCommands) {
    auto a = F2::BuildApply(0x0600);
    EXPECT_EQ(a[0], 0xCC); EXPECT_EQ(a[1], 0x28);
    EXPECT_EQ(a[2], 0x00); EXPECT_EQ(a[3], 0x06); EXPECT_EQ(a[4], 0x00); EXPECT_EQ(a[5], 0x00);
    auto c = F2::BuildCommand(0x60);
    EXPECT_EQ(c.size(), 64u); EXPECT_EQ(c[1], 0x60); EXPECT_EQ(c[2], 0);
}

TEST(Fusion2Protocol, ZonesAreArgbHeadersAndOnboardButNotLedC) {
    // D_LED1-3 (idx 5-7), I/O cover (idx 9), chipset accent (idx 10); never LED_C (idx 4).
    EXPECT_EQ(F2::ZoneMask(F2::LightingZones()), (1u << 5) | (1u << 6) | (1u << 7) | (1u << 9) | (1u << 10));
    for (const auto& z : F2::LightingZones()) {
        EXPECT_NE(z.ledIndex, 4);
        EXPECT_GE(z.calSlot, 0);
        EXPECT_LT(z.calSlot, 6);
        EXPECT_GT(z.directLeds, 0);
        EXPECT_LE(z.directLeds, 256);  // IT57xx strings top out at 256 LEDs
    }
}

TEST(Fusion2Protocol, ParsesInfo) {
    F2::Info info;
    ASSERT_TRUE(F2::ParseInfo(InfoReply(0x02), info));
    EXPECT_EQ(info.firmware, "3.5.0.4");
    EXPECT_EQ(info.productName, "IT5711-GIGABYTE V3.5.0.4");
    EXPECT_EQ(info.supportFlags, 0x02);
    EXPECT_EQ(info.chipId, 0x5711C000u);
    EXPECT_FALSE(F2::ParseInfo(std::vector<uint8_t>(10, 0xCC), info));
    auto wrongId = InfoReply(0);
    wrongId[0] = 0x01;
    EXPECT_FALSE(F2::ParseInfo(wrongId, info));
}

TEST(Fusion2Protocol, DirectColorPacketsMatchOpenRGB) {
    F2::ByteOrder grb;
    ASSERT_TRUE(F2::DecodeByteOrder(0x00000102, grb));  // r = byte 2 = 0, g = 1, b = 2
    EXPECT_EQ(grb.r, 0); EXPECT_EQ(grb.g, 1); EXPECT_EQ(grb.b, 2);
    ASSERT_TRUE(F2::DecodeByteOrder(0x00010002, grb));
    EXPECT_EQ(grb.r, 1); EXPECT_EQ(grb.g, 0); EXPECT_EQ(grb.b, 2);
    F2::ByteOrder keep;
    EXPECT_FALSE(F2::DecodeByteOrder(0, keep));
    EXPECT_FALSE(F2::DecodeByteOrder(0x00030102, keep));
    EXPECT_EQ(keep.r, 0); EXPECT_EQ(keep.g, 1); EXPECT_EQ(keep.b, 2);

    auto pkts = F2::BuildDirectColor(0x64, Color(1, 2, 3), 32, grb);
    ASSERT_EQ(pkts.size(), 2u);
    EXPECT_EQ(pkts[0][0], 0xCC); EXPECT_EQ(pkts[0][1], 0x64);
    EXPECT_EQ(pkts[0][2], 0); EXPECT_EQ(pkts[0][3], 0); EXPECT_EQ(pkts[0][4], 57);
    EXPECT_EQ(pkts[0][5], 2); EXPECT_EQ(pkts[0][6], 1); EXPECT_EQ(pkts[0][7], 3);  // G,R,B
    EXPECT_EQ(pkts[0][59], 2); EXPECT_EQ(pkts[0][61], 3); EXPECT_EQ(pkts[0][62], 0);
    EXPECT_EQ(pkts[1][2], 57); EXPECT_EQ(pkts[1][3], 0); EXPECT_EQ(pkts[1][4], 39);  // 13 LEDs
    EXPECT_EQ(pkts[1][5 + 39], 0);
    EXPECT_TRUE(F2::BuildDirectColor(0x65, Color(), 0, grb).empty());
}

TEST(Fusion2Protocol, ChoosesLightingInterface) {
    std::vector<HidInterfaceInfo> ifaces = {
        {"kbd", 0, 0x0001, 0x0006},
        {"other", 0, 0xFF89, 0x0010},
        {"light", 2, 0xFF89, 0x00CC},  // interface number not 0: still chosen
    };
    EXPECT_EQ(F2::ChooseInterface(ifaces), 2);
    ifaces.pop_back();
    EXPECT_EQ(F2::ChooseInterface(ifaces), 1);  // same vendor page, other usage
    ifaces.pop_back();
    EXPECT_EQ(F2::ChooseInterface(ifaces), -1);
    EXPECT_EQ(F2::DescribeInterfaces(ifaces), "interface 0, page 0x0001, usage 0x0006");
    EXPECT_EQ(F2::DescribeInterfaces({}), "none");
}

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------
TEST(GigabyteIT5711Device, DryRunNeverOpensDevice) {
    HardwareOutput::SetEnabled(false);
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        dev.SetColor(255, 0, 0);
        dev.Tick();
    }
    EXPECT_EQ(st->opens, 0);
    EXPECT_TRUE(st->sent.empty());
}

TEST(GigabyteIT5711Device, LiveSendsColorToHeadersAndOnboardButNotLedC) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(10, 20, 30);
        dev.Tick();
        auto status = dev.GetStatus();
        EXPECT_TRUE(status.live);
        EXPECT_EQ(status.firmware, "3.5.0.4");
        EXPECT_EQ(status.colorsSent, 1);
        EXPECT_EQ(status.lastColor, Color(10, 20, 30).ToHex());
        HardwareOutput::SetEnabled(false);
        dev.Tick();
        EXPECT_FALSE(dev.GetStatus().live);
    }
    HardwareOutput::SetEnabled(false);

    // info, calibration, lamp array off, beat off, 10 zone resets + apply,
    // strips direct, 5 effects, apply, direct data
    ASSERT_GE(st->sent.size(), 22u);
    EXPECT_EQ(st->sent[0][1], F2::kCmdGetInfo);
    EXPECT_EQ(st->sent[1][1], F2::kCmdGetCalibration);
    EXPECT_EQ(st->sent[2][1], F2::kCmdLampArray);
    EXPECT_EQ(st->sent[2][2], 0);
    EXPECT_EQ(st->sent[3][1], F2::kCmdBeat);
    EXPECT_EQ(st->sent[3][2], 0);
    const uint8_t resets[] = {0x20, 0x21, 0x22, 0x23, 0x25, 0x26, 0x27, 0x90, 0x91, 0x92};
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(st->sent[4 + i][1], resets[i]);
        for (size_t k = 2; k < F2::kPacketSize; ++k) EXPECT_EQ(st->sent[4 + i][k], 0);
    }
    EXPECT_EQ(st->sent[14][1], F2::kCmdApply);
    EXPECT_EQ(st->sent[14][2], 0xEF);  // OpenRGB's FF 07 without LED_C (bit 4)
    EXPECT_EQ(st->sent[14][3], 0x07);
    EXPECT_EQ(st->sent[15][1], F2::kCmdStripMode);
    EXPECT_EQ(st->sent[15][2], 0x7B);  // OpenRGB's all-strips mask for 048D:5711
    const uint8_t effects[] = {0x25, 0x26, 0x27, 0x91, 0x92};
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(st->sent[16 + i][1], effects[i]);
        EXPECT_EQ(st->sent[16 + i][16], 10);  // red
        EXPECT_EQ(st->sent[16 + i][15], 20);  // green
        EXPECT_EQ(st->sent[16 + i][14], 30);  // blue
    }
    EXPECT_EQ(st->sent[21][1], F2::kCmdApply);
    EXPECT_EQ(st->sent[21][2], 0xE0);  // idx 5, 6, 7
    EXPECT_EQ(st->sent[21][3], 0x06);  // idx 9, 10

    // Direct data: 120 LEDs = 7 packets per header, 32 LEDs = 2 per onboard strip.
    std::map<uint8_t, int> direct;
    std::map<uint8_t, std::vector<uint8_t>> first;
    for (size_t i = 22; i < st->sent.size(); ++i) {
        const uint8_t h = st->sent[i][1];
        if (!direct[h]++) first[h] = st->sent[i];
    }
    EXPECT_EQ(direct[0x58], 7); EXPECT_EQ(direct[0x59], 7); EXPECT_EQ(direct[0x62], 7);
    EXPECT_EQ(direct[0x64], 2); EXPECT_EQ(direct[0x65], 2);
    EXPECT_EQ(st->sent.size(), 22u + 7 * 3 + 2 * 2);
    // I/O cover uses its calibration (G,R,B); D_LED1 uses the default (R,G,B).
    EXPECT_EQ(first[0x64][5], 20); EXPECT_EQ(first[0x64][6], 10); EXPECT_EQ(first[0x64][7], 30);
    EXPECT_EQ(first[0x58][5], 10); EXPECT_EQ(first[0x58][6], 20); EXPECT_EQ(first[0x58][7], 30);
    for (const auto& p : st->sent) EXPECT_TRUE(AllowedHeader(p[1])) << "header " << int(p[1]);
}

TEST(GigabyteIT5711Device, SkipsLampArrayWhenUnsupportedAndDedupesColors) {
    auto st = std::make_shared<FakeIt5711State>();
    st->supportFlags = 0;
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(1, 2, 3);
        dev.Tick();
        const size_t after = st->sent.size();
        dev.SetColor(1, 2, 3);  // same colour: nothing new sent
        dev.Tick();
        EXPECT_EQ(st->sent.size(), after);
        HardwareOutput::SetEnabled(false);
    }
    for (const auto& p : st->sent) EXPECT_NE(p[1], F2::kCmdLampArray);
}

TEST(GigabyteIT5711Device, ThrottledColorIsFlushedLater) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(255, 0, 0);
        dev.SetColor(0, 0, 255);  // within the throttle window
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        EXPECT_EQ(dev.GetStatus().lastColor, Color(0, 0, 255).ToHex());
        HardwareOutput::SetEnabled(false);
    }
}

TEST(Fusion2Protocol, DirectPatternRepeatsAlongTheStrip) {
    const std::vector<Color> pat = {Color(1, 2, 3), Color(4, 5, 6), Color(7, 8, 9)};
    const auto packets = F2::BuildDirectPattern(0x58, pat, 120, F2::ByteOrder{});
    ASSERT_EQ(packets.size(), 7u);
    // LEDs 0..3 of the first packet: pattern[0], [1], [2], [0]
    const auto& p = packets[0];
    EXPECT_EQ(p[5], 1); EXPECT_EQ(p[8], 4); EXPECT_EQ(p[11], 7); EXPECT_EQ(p[14], 1);
    // Second packet starts at LED 19: 19 % 3 = 1 -> pattern[1]
    EXPECT_EQ(packets[1][5], 4);
}

TEST(GigabyteIT5711Device, AnimationStreamsDirectDataAndThrottlesEffectPackets) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetPattern({Color(1, 0, 0), Color(0, 1, 0)});
        dev.Tick();
        const size_t first = st->sent.size();
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        dev.SetPattern({Color(2, 0, 0), Color(0, 2, 0)});  // next animation frame
        dev.Tick();
        HardwareOutput::SetEnabled(false);
        // Frame 2 has only direct packets (7*3 + 2*2), no effects or apply.
        EXPECT_GE(dev.GetStatus().colorsSent, 2);
        size_t effects = 0;
        for (size_t i = first; i < st->sent.size(); ++i) {
            const uint8_t h = st->sent[i][1];
            if (h == F2::kCmdApply || (h >= 0x20 && h < 0x30) || (h >= 0x90 && h < 0x98)) ++effects;
        }
        // The background thread may also have ticked; any extra sends are
        // direct frames too, so no effect packets within the 1 s window.
        EXPECT_EQ(effects, 0u);
        EXPECT_GE(st->sent.size() - first, 25u);
    }
    for (const auto& p : st->sent) EXPECT_TRUE(AllowedHeader(p[1])) << "header " << int(p[1]);
}

TEST(GigabyteIT5711Device, NoInfoReplyMeansNoColorWrites) {
    auto st = std::make_shared<FakeIt5711State>();
    st->answerInfo = false;
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(255, 0, 0);
        dev.Tick();
        auto status = dev.GetStatus();
        EXPECT_FALSE(status.live);
        EXPECT_FALSE(status.lastError.empty());
        HardwareOutput::SetEnabled(false);
    }
    ASSERT_EQ(st->sent.size(), 1u);
    EXPECT_EQ(st->sent[0][1], F2::kCmdGetInfo);
}

TEST(GigabyteIT5711Device, OnboardLedsCanHaveTheirOwnColour) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        GigabyteIT5711Onboard onboard(dev.Onboard(), dev.IsSimulated());
        EXPECT_EQ(onboard.GetName(), "X870E onboard LEDs (chipset)");
        EXPECT_TRUE(onboard.SupportsPattern());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(10, 0, 0);       // headers
        onboard.SetColor(0, 0, 200);  // I/O cover + chipset
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        HardwareOutput::SetEnabled(false);
    }
    bool sawHeader = false, sawOnboard = false;
    for (const auto& p : st->sent) {
        EXPECT_TRUE(AllowedHeader(p[1])) << int(p[1]);
        if (p[11] == 0) continue;  // zone reset at open, not an effect
        if (p[1] >= 0x25 && p[1] <= 0x27) {  // header effects: B,G,R at 14..16
            EXPECT_EQ(p[16], 10);
            EXPECT_EQ(p[14], 0);
            sawHeader = true;
        }
        if (p[1] == 0x91 || p[1] == 0x92) {  // I/O cover, chipset effects
            EXPECT_EQ(p[14], 200);
            EXPECT_EQ(p[16], 0);
            sawOnboard = true;
        }
    }
    EXPECT_TRUE(sawHeader);
    EXPECT_TRUE(sawOnboard);
}

TEST(GigabyteIT5711Device, OnboardFollowsHeadersUntilSetSeparately) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(0, 50, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        HardwareOutput::SetEnabled(false);
    }
    bool sawOnboard = false;
    for (const auto& p : st->sent) {
        if (p[11] == 0) continue;  // zone reset at open, not an effect
        if (p[1] == 0x91 || p[1] == 0x92) {
            EXPECT_EQ(p[15], 50);
            sawOnboard = true;
        }
    }
    EXPECT_TRUE(sawOnboard);
}

TEST(GigabyteIT5711Device, SameColourIsSentAgainAfterAPause) {
    auto st = std::make_shared<FakeIt5711State>();
    {
        GigabyteIT5711 dev(FactoryFor(st));
        ASSERT_TRUE(dev.Detect());
        HardwareOutput::SetEnabled(true);
        dev.SetColor(10, 20, 30);
        dev.Tick();
        ASSERT_TRUE(dev.GetStatus().live);
        const size_t before = st->sent.size();

        HardwareOutput::SetLightingPaused(true);  // the GUI takes over
        dev.Tick();
        EXPECT_FALSE(dev.GetStatus().live);
        HardwareOutput::SetLightingPaused(false);
        dev.SetColor(10, 20, 30);  // same colour as before
        // Reopening waits 5 s after the previous open.
        for (int i = 0; i < 80 && !dev.GetStatus().live; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        EXPECT_TRUE(dev.GetStatus().live);
        EXPECT_EQ(dev.GetStatus().colorsSent, 2);
        HardwareOutput::SetEnabled(false);
        dev.Tick();
        EXPECT_GT(st->sent.size(), before);
    }
    HardwareOutput::SetLightingPaused(false);
    HardwareOutput::SetEnabled(false);
}
