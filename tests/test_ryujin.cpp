#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <thread>
#include <vector>

#include "HardwareOutput.h"
#include "Handover.h"
#include "controllers/RyujinIIProtocol.h"
#include "controllers/RyujinLCDController.h"
#include "controllers/RyujinStream.h"
#include "sensors/HostSensors.h"

namespace R = RyujinII;

namespace {
struct FakeRyujinState {
    std::vector<std::vector<uint8_t>> sent;
    std::vector<std::vector<uint8_t>> queued;  // replies waiting to be read
    bool failWrites = false;
    bool foreignReplyFirst = false;  // simulate Armoury Crate's reply sneaking in
    bool silentStream = false;       // no answer to the stream announcement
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
        } else if (f[1] == R::kStreamTransfer && !st_->silentStream) {
            st_->queued.push_back(Reply(f[1]));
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

class FakeSensors : public HostSensors {
public:
    HostReadings Read() override {
        HostReadings r;
        r.cpuC = 45.0f;
        r.cpuFrom = "fake";
        r.gpuC = 51.5f;
        return r;
    }
};

std::unique_ptr<RyujinLCDController> MakeLcd(std::shared_ptr<FakeRyujinState> st) {
    auto lcd = std::make_unique<RyujinLCDController>([st]() -> std::unique_ptr<HidTransport> {
        ++st->opens;
        return std::make_unique<FakeRyujin>(st);
    });
    lcd->SetHostSensors(std::make_shared<FakeSensors>());
    return lcd;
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
    otherMode[2] = 0x10;  // play a stored GIF
    EXPECT_FALSE(R::AllowedFrame(otherMode));
    // Live picture stream: only mode 20 / 14 with zero arguments, and 7F 03
    // with exactly one 320x240 BGR frame. Never 7F 02 (file upload).
    EXPECT_TRUE(R::AllowedFrame(R::BuildLiveStreamMode()));
    EXPECT_TRUE(R::AllowedFrame(R::BuildDefaultAnimation()));
    EXPECT_TRUE(R::AllowedFrame(R::BuildStreamStart()));
    EXPECT_FALSE(R::AllowedFrame(R::BuildStreamStart(1000)));
    auto upload = R::BuildStreamStart();
    upload[2] = 0x02;
    EXPECT_FALSE(R::AllowedFrame(upload));
    auto liveArgs = R::BuildLiveStreamMode();
    liveArgs[3] = 1;
    EXPECT_FALSE(R::AllowedFrame(liveArgs));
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
    ASSERT_EQ(status.lines.size(), 4u);
    EXPECT_EQ(status.lines[0].label, "CPU");
    EXPECT_EQ(status.lines[0].value, R::FormatTemp(45.0f));
    EXPECT_EQ(status.lines[1].value, R::FormatTemp(51.5f));
    EXPECT_EQ(status.lines[2].value, R::FormatTemp(31.5f));
    EXPECT_EQ(status.lines[3].value, R::FormatRpm(2640));

    std::vector<uint8_t> cmds;
    for (const auto& f : st->sent) {
        EXPECT_TRUE(R::AllowedFrame(f));
        cmds.push_back(f[1]);
    }
    const std::vector<uint8_t> expected = {0x82, 0x99, 0x53, 0x53, 0x53, 0x53, 0x52, 0x51};
    EXPECT_EQ(cmds, expected);

    // Next refresh (forced by waiting out the interval): read + lines only.
    st->sent.clear();
    std::this_thread::sleep_for(RyujinLCDController::kUpdate + std::chrono::milliseconds(50));
    lcd->Tick();
    cmds.clear();
    for (const auto& f : st->sent) cmds.push_back(f[1]);
    EXPECT_EQ(cmds, (std::vector<uint8_t>{0x99, 0x53, 0x53, 0x53, 0x53}));
}

TEST(RyujinLCD, TextOutputOffSendsNothing) {
    LiveOutput on(true);
    auto st = std::make_shared<FakeRyujinState>();
    auto lcd = MakeLcd(st);
    lcd->SetTextOutput(false);
    lcd->Tick();
    EXPECT_EQ(st->opens, 0);
    EXPECT_TRUE(st->sent.empty());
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
    const auto lines = RyujinLCDController::BuildLines(R::Gen::III, {}, false, {});
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].label, "CPU");
    EXPECT_EQ(lines[0].value, std::string("N/A") + R::kUnitCelsius);
    EXPECT_EQ(lines[2].label, "Fan");
    EXPECT_EQ(lines[2].value, std::string("N/A") + R::kUnitRpm);
    HostReadings host;
    host.gpuC = 60.0f;
    R::Cooler wb;
    wb.pumpFanRpm = 5460;  // Ryujin III WB: only its fan reads non-zero
    const auto ok = RyujinLCDController::BuildLines(R::Gen::III, wb, true, host);
    EXPECT_EQ(ok[1].value, R::FormatTemp(60.0f));
    EXPECT_EQ(ok[2].value, R::FormatRpm(5460));
    EXPECT_EQ(RyujinLCDController::BuildLines(R::Gen::II, wb, true, host).size(), 4u);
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
    lcd.SetHostSensors(std::make_shared<FakeSensors>());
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

// --- Picture stream -------------------------------------------------------

namespace {
struct FakeBulkState {
    std::vector<size_t> writes;
    bool fail = false;
};
class FakeBulk : public BulkOut {
public:
    explicit FakeBulk(std::shared_ptr<FakeBulkState> st) : st_(std::move(st)) {}
    bool Write(const uint8_t*, size_t n) override {
        if (st_->fail) return false;
        st_->writes.push_back(n);
        return true;
    }

private:
    std::shared_ptr<FakeBulkState> st_;
};
}  // namespace

TEST(RyujinStream, AnnouncesEachFrameAndSendsExactChunks) {
    auto hidSt = std::make_shared<FakeRyujinState>();
    auto bulkSt = std::make_shared<FakeBulkState>();
    RyujinStream stream(std::make_unique<FakeRyujin>(hidSt), std::make_unique<FakeBulk>(bulkSt));
    std::string log;
    ASSERT_TRUE(stream.Start(log));
    EXPECT_NE(log.find("no reply"), std::string::npos);
    const auto frame = TestCard(45.0f, std::nullopt, 1).Bgr();
    ASSERT_EQ(frame.size(), R::kStreamFrameBytes);
    ASSERT_TRUE(stream.SendFrame(frame));
    ASSERT_TRUE(stream.SendFrame(frame));
    // 56 x 4096 + 1024 per frame.
    ASSERT_EQ(bulkSt->writes.size(), 2u * 57u);
    EXPECT_EQ(bulkSt->writes[0], 4096u);
    EXPECT_EQ(bulkSt->writes[56], 1024u);
    stream.Stop(log);
    std::vector<std::pair<uint8_t, uint8_t>> cmds;
    for (const auto& f : hidSt->sent) {
        EXPECT_TRUE(R::AllowedFrame(f));
        cmds.push_back({f[1], f[2]});
    }
    const std::vector<std::pair<uint8_t, uint8_t>> expected = {{0x51, 0x20}, {0x7F, 0x03}, {0x7F, 0x03}, {0x51, 0x14}};
    EXPECT_EQ(cmds, expected);
    // 230400 = 0x038400, little-endian at bytes 3..6.
    EXPECT_EQ(hidSt->sent[1][3], 0x00);
    EXPECT_EQ(hidSt->sent[1][4], 0x84);
    EXPECT_EQ(hidSt->sent[1][5], 0x03);
    EXPECT_EQ(hidSt->sent[1][6], 0x00);
}

TEST(RyujinStream, RefusesWrongSizeAndReportsBulkFailure) {
    auto hidSt = std::make_shared<FakeRyujinState>();
    auto bulkSt = std::make_shared<FakeBulkState>();
    RyujinStream stream(std::make_unique<FakeRyujin>(hidSt), std::make_unique<FakeBulk>(bulkSt));
    EXPECT_FALSE(stream.SendFrame(std::vector<uint8_t>(1000)));
    EXPECT_TRUE(hidSt->sent.empty());
    bulkSt->fail = true;
    std::string trace;
    hidSt->silentStream = true;  // no EC 7F answer: no bulk data is sent
    EXPECT_FALSE(stream.SendFrame(std::vector<uint8_t>(R::kStreamFrameBytes), {true, 0}, &trace));
    EXPECT_TRUE(bulkSt->writes.empty());
    EXPECT_NE(trace.find("no answer"), std::string::npos) << trace;
    hidSt->silentStream = false;
    trace.clear();
    EXPECT_FALSE(stream.SendFrame(std::vector<uint8_t>(R::kStreamFrameBytes), {true, 0}, &trace));
    EXPECT_NE(trace.find("chunk 0 failed"), std::string::npos) << trace;
    bulkSt->fail = false;
    trace.clear();
    EXPECT_TRUE(stream.SendFrame(std::vector<uint8_t>(R::kStreamFrameBytes), {false, 10}, &trace));
    EXPECT_NE(trace.find("frame complete"), std::string::npos) << trace;
}

TEST(RyujinStream, CanvasDrawsTextAndSwapsToBgr) {
    Canvas c;
    c.Fill(0, 0, 1, 1, 10, 20, 30);
    const auto bgr = c.Bgr();
    EXPECT_EQ(bgr[0], 30);
    EXPECT_EQ(bgr[1], 20);
    EXPECT_EQ(bgr[2], 10);
    c.Text(10, 10, "1", 1, 255, 255, 255);
    // '1' row 0 = 0x04: only column 2 lit.
    auto px = [&](int x, int y) { return c.Rgb()[(static_cast<size_t>(y) * Canvas::W + x) * 3]; };
    EXPECT_EQ(px(12, 10), 255);
    EXPECT_EQ(px(11, 10), 0);
    EXPECT_EQ(Canvas::TextWidth("AB", 2), 22);
    c.Fill(-5, -5, 1000, 1000, 1, 2, 3);  // clipped, no crash
    // Test card: red / green / blue bars in RGB order.
    const auto card = TestCard(std::nullopt, std::nullopt, 7);
    auto at = [&](int x, int y, int k) { return card.Rgb()[(static_cast<size_t>(y) * Canvas::W + x) * 3 + k]; };
    EXPECT_EQ(at(5, 205, 0), 255);
    EXPECT_EQ(at(110, 205, 1), 255);
    EXPECT_EQ(at(315, 205, 2), 255);
}

// --- PC temperatures --------------------------------------------------------

TEST(HostSensors, ParsesAida64SharedMemory) {
    const std::string xml =
        "<sys><id>SDATE</id><label>Date</label><value>20/12/2026</value></sys>"
        "<temp><id>TMOBO</id><label>Motherboard</label><value>33</value></temp>"
        "<temp><id>TCPU</id><label>CPU</label><value>41</value></temp>"
        "<temp><id>TCPUDIO</id><label>CPU Diode</label><value>47.5</value></temp>"
        "<temp><id>TGPU1</id><label>GPU1</label><value>38</value></temp>"
        "<temp><id>TGPU1HOT</id><label>GPU1 Hotspot</label><value>90</value></temp>"
        "<temp><id>TGPU2DIO</id><label>GPU2 Diode</label><value>55</value></temp>"
        "<fan><id>FCPU</id><label>CPU</label><value>1800</value></fan>";
    const auto s = Aida64::Parse(xml);
    ASSERT_EQ(s.size(), 8u);
    EXPECT_EQ(s[0].kind, "sys");
    EXPECT_EQ(s[0].value, "20/12/2026");
    EXPECT_EQ(s[7].kind, "fan");
    float c = 0;
    std::string from;
    ASSERT_TRUE(Aida64::PickCpuTemp(s, c, from));
    EXPECT_FLOAT_EQ(c, 47.5f);
    EXPECT_EQ(from, "AIDA64 TCPUDIO");
    ASSERT_TRUE(Aida64::PickGpuTemp(s, c, from));  // hottest GPU, hotspot skipped
    EXPECT_FLOAT_EQ(c, 55.0f);
    EXPECT_EQ(from, "AIDA64 TGPU2DIO");
    EXPECT_TRUE(Aida64::Parse("").empty());
    EXPECT_TRUE(Aida64::Parse("<temp><id>X</id>").empty());  // truncated
    EXPECT_FALSE(Aida64::PickCpuTemp({}, c, from));
}

TEST(HostSensors, DecodesAmdTctlLikeK10temp) {
    // 50.0 C: 400 eighths in bits 31:21.
    EXPECT_FLOAT_EQ(AmdTctl::Decode(400u << 21), 50.0f);
    // Range select (bit 19): offset by 49.
    EXPECT_FLOAT_EQ(AmdTctl::Decode((800u << 21) | (1u << 19)), 51.0f);
    EXPECT_FLOAT_EQ(AmdTctl::Decode((800u << 21) | (3u << 16)), 51.0f);
    EXPECT_FLOAT_EQ(AmdTctl::Decode((361u << 21) | (1u << 16)), 45.125f);
}

// --- Live screen in the background ---------------------------------------

TEST(RyujinLCD, ScreenModeParsesSettings) {
    RyujinLCDController::ScreenMode m;
    ASSERT_TRUE(RyujinLCDController::ParseScreenMode("stream\r\n", m));
    EXPECT_EQ(m, RyujinLCDController::ScreenMode::Stream);
    ASSERT_TRUE(RyujinLCDController::ParseScreenMode("text", m));
    EXPECT_EQ(m, RyujinLCDController::ScreenMode::Text);
    ASSERT_TRUE(RyujinLCDController::ParseScreenMode("off", m));
    EXPECT_EQ(m, RyujinLCDController::ScreenMode::Off);
    EXPECT_FALSE(RyujinLCDController::ParseScreenMode("gif", m));
}

TEST(RyujinLCD, StreamModeSendsFramesAndHandsBackOnExit) {
    LiveOutput on(true);
    auto hidSt = std::make_shared<FakeRyujinState>();
    auto bulkSt = std::make_shared<FakeBulkState>();
    {
        auto lcd = MakeLcd(hidSt);
        lcd->SetBulkFactory([bulkSt](std::string&) -> std::unique_ptr<BulkOut> {
            return std::make_unique<FakeBulk>(bulkSt);
        });
        lcd->SetScreenMode(RyujinLCDController::ScreenMode::Stream);
        lcd->Tick();
        EXPECT_TRUE(lcd->GetHwStatus().live) << lcd->GetHwStatus().lastError;
        EXPECT_EQ(lcd->GetHwStatus().updates, 1);
        EXPECT_EQ(bulkSt->writes.size(), 57u);
        lcd->Tick();  // inside the frame interval: nothing new
        EXPECT_EQ(bulkSt->writes.size(), 57u);
        std::this_thread::sleep_for(RyujinLCDController::kStreamInterval + std::chrono::milliseconds(20));
        lcd->Tick();
        EXPECT_EQ(lcd->GetHwStatus().updates, 2);
    }
    // Live mode, two announced frames, then the ROG animation on destruction.
    std::vector<std::pair<uint8_t, uint8_t>> cmds;
    for (const auto& f : hidSt->sent) {
        EXPECT_TRUE(R::AllowedFrame(f));
        cmds.push_back({f[1], f[2]});
    }
    const std::vector<std::pair<uint8_t, uint8_t>> expected = {{0x51, 0x20}, {0x7F, 0x03}, {0x7F, 0x03}, {0x51, 0x14}};
    EXPECT_EQ(cmds, expected);
}

TEST(RyujinLCD, StreamModeWaitsWhileAnotherProgramHoldsTheScreen) {
    LiveOutput on(true);
    auto hidSt = std::make_shared<FakeRyujinState>();
    auto lcd = MakeLcd(hidSt);
    int tries = 0;
    lcd->SetBulkFactory([&tries](std::string& error) -> std::unique_ptr<BulkOut> {
        ++tries;
        error = "another program is using the screen";
        return nullptr;
    });
    lcd->SetScreenMode(RyujinLCDController::ScreenMode::Stream);
    lcd->Tick();
    lcd->Tick();  // inside the retry delay
    EXPECT_EQ(tries, 1);
    EXPECT_FALSE(lcd->GetHwStatus().live);
    EXPECT_NE(lcd->GetHwStatus().lastError.find("another program"), std::string::npos);
    EXPECT_TRUE(hidSt->sent.empty());
}

TEST(RyujinStream, StatsScreenRendersWithAndWithoutReadings) {
    std::tm now{};
    now.tm_hour = 9;
    now.tm_min = 5;
    now.tm_mday = 20;
    now.tm_mon = 11;
    now.tm_wday = 0;
    HostReadings host;
    host.cpuC = 61.0f;
    host.cpuLoad = 23.0f;
    host.gpuC = 38.0f;
    host.ramUsed = 40.0f;
    host.ramUsedGB = 12.5f;
    host.cpuMHz = 5420.0f;
    const auto full = StatsScreen(host, now);
    const auto empty = StatsScreen({}, now);
    EXPECT_EQ(full.Rgb().size(), R::kStreamFrameBytes);
    EXPECT_NE(full.Rgb(), empty.Rgb());
    // Animated: the sweep band and blinking colon change between frames.
    EXPECT_NE(StatsScreen(host, now, 0).Rgb(), StatsScreen(host, now, 1).Rgb());
    EXPECT_EQ(StatsScreen(host, now, 3).Rgb(), StatsScreen(host, now, 3).Rgb());
    // Large frame numbers are safe.
    EXPECT_EQ(StatsScreen(host, now, 999999).Rgb().size(), R::kStreamFrameBytes);
}

TEST(RyujinStream, CanvasBlendShiftAndDim) {
    Canvas c;
    c.Fill(0, 0, 10, 1, 200, 100, 0);
    c.ShiftRows(0, 1, 5);
    EXPECT_EQ(c.At(0, 0), 0u);
    EXPECT_EQ(c.At(5, 0), 0xC86400u);
    EXPECT_EQ(c.At(14, 0), 0xC86400u);
    c.DimRow(0, 50);
    EXPECT_EQ(c.At(5, 0), 0x643200u);
    c.Blend(0, 1, 1, 1, 0xFFFFFF, 255);
    EXPECT_EQ(c.At(0, 1), 0xFFFFFFu);
    c.Blend(-5, -5, 1000, 1000, 0x000000, 0);  // clipped, no change
    EXPECT_EQ(c.At(0, 1), 0xFFFFFFu);
    EXPECT_EQ(c.At(-1, 0), 0u);
}

TEST(HostSensors, CpuLoadAndGpuLoad) {
    EXPECT_FLOAT_EQ(*CpuLoadPercent(100, 1000, 175, 1100), 25.0f);
    EXPECT_FALSE(CpuLoadPercent(100, 1000, 100, 1000).has_value());
    EXPECT_FALSE(CpuLoadPercent(100, 1000, 300, 1100).has_value());
    const auto s = Aida64::Parse(
        "<sys><id>SGPU1UTI</id><label>GPU1</label><value>12</value></sys>"
        "<sys><id>SGPU2UTI</id><label>GPU2</label><value>87</value></sys>"
        "<sys><id>SCPUUTI</id><label>CPU</label><value>5</value></sys>");
    float p = 0;
    ASSERT_TRUE(Aida64::PickGpuLoad(s, p));
    EXPECT_FLOAT_EQ(p, 87.0f);
    float mhz = 0;
    EXPECT_FALSE(Aida64::PickCpuClock(s, mhz));
    ASSERT_TRUE(Aida64::PickCpuClock(Aida64::Parse("<sys><id>SCPUCLK</id><label>CPU Clock</label><value>5225</value></sys>"), mhz));
    EXPECT_FLOAT_EQ(mhz, 5225.0f);
    EXPECT_FLOAT_EQ(*CpuSpeedMHz(4700.0, 115.0), 5405.0f);
    EXPECT_FALSE(CpuSpeedMHz(0.0, 100.0).has_value());
    EXPECT_FALSE(CpuSpeedMHz(4700.0, 0.0).has_value());
}

TEST(Handover, GuiPausesOnlyLighting) {
    HardwareOutput::SetEnabled(true);
    EXPECT_TRUE(HardwareOutput::LightingEnabled());
    HardwareOutput::SetLightingPaused(true);
    EXPECT_TRUE(HardwareOutput::Enabled());  // RAM and the Ryujin screen keep going
    EXPECT_FALSE(HardwareOutput::LightingEnabled());
    HardwareOutput::SetLightingPaused(false);
    HardwareOutput::SetEnabled(false);
    EXPECT_FALSE(HardwareOutput::LightingEnabled());

    EXPECT_FALSE(Handover::GuiHasLighting());
    Handover::SetGuiHasLighting(true);
    EXPECT_TRUE(Handover::GuiHasLighting());
    Handover::SetGuiHasLighting(false);
    EXPECT_FALSE(Handover::GuiHasLighting());
}
