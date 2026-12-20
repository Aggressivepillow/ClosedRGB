#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <thread>
#include <vector>

#include "HardwareOutput.h"
#include "controllers/RyujinIIProtocol.h"
#include "controllers/RyujinLCDController.h"

namespace R = RyujinII;

namespace {
struct FakeRyujinState {
    std::vector<std::vector<uint8_t>> sent;
    std::vector<std::vector<uint8_t>> queued;  // replies waiting to be read
    bool failWrites = false;
    bool foreignReplyFirst = false;  // simulate Armoury Crate's reply sneaking in
    int opens = 0;
};

std::vector<uint8_t> Reply(uint8_t cmd) {
    std::vector<uint8_t> r(R::kReportSize, 0);
    r[0] = R::kReportId;
    r[1] = cmd & 0x7F;
    return r;
}

class FakeRyujin : public HidTransport {
public:
    explicit FakeRyujin(std::shared_ptr<FakeRyujinState> st) : st_(std::move(st)) {}
    bool Write(const std::vector<uint8_t>& f) override {
        if (st_->failWrites) return false;
        st_->sent.push_back(f);
        if (st_->foreignReplyFirst) st_->queued.push_back(Reply(R::kGetDuties));
        if (f[1] == R::kGetFirmware) {
            auto r = Reply(f[1]);
            const char fw[] = "AURJ1-S750-0104";
            for (size_t i = 0; i + 1 < sizeof(fw); ++i) r[3 + i] = static_cast<uint8_t>(fw[i]);
            st_->queued.push_back(r);
        } else if (f[1] == R::kGetCooler) {
            auto r = Reply(f[1]);
            r[3] = 31; r[4] = 5;                // 31.5 C
            r[5] = 0x50; r[6] = 0x0A;           // 2640 rpm
            r[7] = 0x9E; r[8] = 0x07;           // 1950 rpm
            st_->queued.push_back(r);
        }
        return true;
    }
    int Read(std::vector<uint8_t>& out, size_t, int) override {
        if (st_->queued.empty()) {
            out.clear();
            return 0;
        }
        out = st_->queued.front();
        st_->queued.erase(st_->queued.begin());
        return static_cast<int>(out.size());
    }

private:
    std::shared_ptr<FakeRyujinState> st_;
};

struct LiveOutput {
    explicit LiveOutput(bool on) { HardwareOutput::SetEnabled(on); }
    ~LiveOutput() { HardwareOutput::SetEnabled(false); }
};

std::unique_ptr<RyujinLCDController> MakeLcd(std::shared_ptr<FakeRyujinState> st) {
    return std::make_unique<RyujinLCDController>([st]() -> std::unique_ptr<HidTransport> {
        ++st->opens;
        return std::make_unique<FakeRyujin>(st);
    });
}
}  // namespace

TEST(RyujinIIProtocol, OnlyLcdAndReadCommandsAreAllowed) {
    for (uint8_t cmd : {R::kGetFirmware, R::kGetCooler, R::kGetDuties, R::kGetFanRpm, R::kGetFanDuty})
        EXPECT_TRUE(R::AllowedFrame(R::BuildRead(cmd))) << int(cmd);
    EXPECT_TRUE(R::AllowedFrame(R::BuildMonitorMode()));
    EXPECT_TRUE(R::AllowedFrame(R::BuildLayout(3, R::Group::Temperature)));
    EXPECT_TRUE(R::AllowedFrame(R::BuildLine(2, {"Pump", "1"})));
    // Pump/fan duty, display power, media/flash and anything else: refused.
    for (int cmd : {0x1A, 0x21, 0x5C, 0x5D, 0x70, 0x71, 0x72, 0x73, 0x7F, 0x00, 0xFF}) {
        auto f = R::BuildRead(0x82);
        f[1] = static_cast<uint8_t>(cmd);
        EXPECT_FALSE(R::AllowedFrame(f)) << cmd;
    }
    auto otherMode = R::BuildMonitorMode();
    otherMode[2] = 0x20;  // live streaming mode
    EXPECT_FALSE(R::AllowedFrame(otherMode));
    auto shortFrame = R::BuildRead(0x99);
    shortFrame.resize(10);
    EXPECT_FALSE(R::AllowedFrame(shortFrame));
}

TEST(RyujinIIProtocol, LayoutAndLineMatchCapturedFrames) {
    const auto layout = R::BuildLayout(4, R::Group::Temperature);
    // Dark theme frame from the protocol notes: EC 52 02 03 02 02 00 00 00 FF..FF (b9..b25)
    const std::vector<uint8_t> head = {0xEC, 0x52, 0x02, 0x03, 0x02, 0x02, 0x00, 0x00, 0x00};
    EXPECT_TRUE(std::equal(head.begin(), head.end(), layout.begin()));
    for (size_t i = 9; i <= 25; ++i) EXPECT_EQ(layout[i], 0xFF) << i;
    EXPECT_EQ(layout[26], 0x00);

    const auto line = R::BuildLine(1, {"Liquid temperature", R::FormatTemp(47.0f)});
    EXPECT_EQ(line[1], 0x53);
    EXPECT_EQ(line[2], 1);
    EXPECT_EQ(std::string(line.begin() + 3, line.begin() + 14), "Liquid temp");  // 11 chars
    EXPECT_EQ(line[14], 0);
    // "47.0℃" = 34 37 2E 30 E2 84 83
    const std::vector<uint8_t> value = {0x34, 0x37, 0x2E, 0x30, 0xE2, 0x84, 0x83};
    EXPECT_TRUE(std::equal(value.begin(), value.end(), line.begin() + 39));
    EXPECT_EQ(line[46], 0);
}

TEST(RyujinIIProtocol, ParsesCoolerAndFirmware) {
    auto r = Reply(R::kGetCooler);
    r[3] = 39; r[4] = 1; r[5] = 0x50; r[6] = 0x0A; r[7] = 0x9E; r[8] = 0x07;
    R::Cooler c;
    ASSERT_TRUE(R::ParseCooler(r, c));
    EXPECT_FLOAT_EQ(c.liquidC, 39.1f);
    EXPECT_EQ(c.pumpRpm, 2640);
    EXPECT_EQ(c.pumpFanRpm, 1950);
    EXPECT_FALSE(R::ParseCooler(Reply(R::kGetDuties), c));
    EXPECT_EQ(R::FormatRpm(2640), std::string("2640") + R::kUnitRpm);
}

TEST(RyujinLCD, NothingSentWhenOutputOff) {
    LiveOutput off(false);
    auto st = std::make_shared<FakeRyujinState>();
    auto lcd = MakeLcd(st);
    lcd->Tick();
    EXPECT_EQ(st->opens, 0);
    EXPECT_TRUE(st->sent.empty());
}

TEST(RyujinLCD, LiveSetsTextModeThenRefreshesOnlyLines) {
    LiveOutput on(true);
    auto st = std::make_shared<FakeRyujinState>();
    st->foreignReplyFirst = true;
    auto lcd = MakeLcd(st);
    lcd->Tick();

    const auto status = lcd->GetHwStatus();
    EXPECT_TRUE(status.live) << status.lastError;
    EXPECT_EQ(status.firmware, "AURJ1-S750-0104");
    ASSERT_TRUE(status.haveCooler);
    EXPECT_EQ(status.cooler.pumpRpm, 2640);
    ASSERT_EQ(status.lines.size(), 3u);
    EXPECT_EQ(status.lines[0].value, R::FormatTemp(31.5f));

    std::vector<uint8_t> cmds;
    for (const auto& f : st->sent) {
        EXPECT_TRUE(R::AllowedFrame(f));
        cmds.push_back(f[1]);
    }
    const std::vector<uint8_t> expected = {0x82, 0x99, 0x53, 0x53, 0x53, 0x52, 0x51};
    EXPECT_EQ(cmds, expected);

    // Next refresh (forced by waiting out the interval): read + lines only.
    st->sent.clear();
    std::this_thread::sleep_for(RyujinLCDController::kUpdate + std::chrono::milliseconds(50));
    lcd->Tick();
    cmds.clear();
    for (const auto& f : st->sent) cmds.push_back(f[1]);
    EXPECT_EQ(cmds, (std::vector<uint8_t>{0x99, 0x53, 0x53, 0x53}));
}

TEST(RyujinLCD, WriteFailureClosesAndRetriesLater) {
    LiveOutput on(true);
    auto st = std::make_shared<FakeRyujinState>();
    st->failWrites = true;
    auto lcd = MakeLcd(st);
    lcd->Tick();
    EXPECT_FALSE(lcd->GetHwStatus().live);
    EXPECT_FALSE(lcd->GetHwStatus().lastError.empty());
    lcd->Tick();  // inside the reopen delay
    EXPECT_EQ(st->opens, 1);
}

TEST(RyujinLCD, LinesShowNAWithoutReadings) {
    const auto lines = RyujinLCDController::BuildLines({}, false);
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].value, std::string("N/A") + R::kUnitCelsius);
}

TEST(RyujinIIIProtocol, FramesMatchRyujinIIILcdLinux) {
    const auto begin = R::BuildLayoutBeginIII();
    const std::vector<uint8_t> b = {0xEC, 0x52, 0x82, 0x00, 0x02, 0x02, 0x00, 0x00, 0x00,
                                    0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF};
    EXPECT_TRUE(std::equal(b.begin(), b.end(), begin.begin()));
    EXPECT_EQ(begin[21], 0);
    EXPECT_TRUE(R::AllowedFrame(begin));

    const auto commit = R::BuildLayoutCommitIII(3);
    const std::vector<uint8_t> c = {0xEC, 0x52, 0x02, 0x02, 0x02, 0x02, 0x00, 0x00, 0x00};
    EXPECT_TRUE(std::equal(c.begin(), c.end(), commit.begin()));
    for (size_t i = 9; i < 26; ++i) EXPECT_EQ(commit[i], 0xFF) << i;
    EXPECT_EQ(commit[26], 0);
    EXPECT_TRUE(R::AllowedFrame(commit));

    const auto line = R::BuildLineIII(2, {"Coolant temperature!", R::FormatTemp(40.9f)});
    EXPECT_EQ(line[2], 2);
    EXPECT_EQ(std::string(line.begin() + 3, line.begin() + 21), "Coolant temperatur");  // 18 chars
    const std::vector<uint8_t> v = {0x34, 0x30, 0x2E, 0x39, 0xE2, 0x84, 0x83};
    EXPECT_TRUE(std::equal(v.begin(), v.end(), line.begin() + 21));
    EXPECT_TRUE(R::AllowedFrame(line));
    EXPECT_TRUE(R::AllowedFrame(R::BuildRead(R::kCheckSupport)));
}

TEST(RyujinIIIProtocol, ParsesCoolerAtRyujinIIIOffsets) {
    auto r = Reply(R::kGetCooler);
    r[5] = 30; r[6] = 2; r[7] = 0x80; r[8] = 0x07; r[10] = 0xC4; r[11] = 0x09;
    R::Cooler c;
    ASSERT_TRUE(R::ParseCoolerIII(r, c));
    EXPECT_FLOAT_EQ(c.liquidC, 30.2f);
    EXPECT_EQ(c.pumpRpm, 1920);
    EXPECT_EQ(c.pumpFanRpm, 2500);
}

TEST(RyujinLCD, RyujinIIISendsBeginLinesCommitModeThenLinesOnly) {
    LiveOutput on(true);
    auto st = std::make_shared<FakeRyujinState>();
    RyujinLCDController lcd(
        [st]() -> std::unique_ptr<HidTransport> {
            ++st->opens;
            return std::make_unique<FakeRyujin>(st);
        },
        R::Gen::III);
    lcd.Tick();
    EXPECT_TRUE(lcd.GetHwStatus().live) << lcd.GetHwStatus().lastError;
    std::vector<std::pair<uint8_t, uint8_t>> cmds;
    for (const auto& f : st->sent) {
        EXPECT_TRUE(R::AllowedFrame(f));
        cmds.push_back({f[1], f[2]});
    }
    const std::vector<std::pair<uint8_t, uint8_t>> expected = {
        {0x82, 0}, {0xD0, 0}, {0x99, 0}, {0x52, 0x82}, {0x53, 0}, {0x53, 1}, {0x53, 2}, {0x52, 0x02}, {0x51, 0x21}};
    EXPECT_EQ(cmds, expected);
    EXPECT_FALSE(lcd.GetHwStatus().rawFirmware.empty());

    st->sent.clear();
    std::this_thread::sleep_for(RyujinLCDController::kUpdate + std::chrono::milliseconds(50));
    lcd.Tick();
    std::vector<uint8_t> next;
    for (const auto& f : st->sent) next.push_back(f[1]);
    EXPECT_EQ(next, (std::vector<uint8_t>{0x99, 0x53, 0x53, 0x53}));
}
