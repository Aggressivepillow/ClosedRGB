#pragma once

#include <cstdint>
#include <string>
#include <vector>

// ASUS ROG Ryujin II and Ryujin III family LCDs (the namespace keeps its first
// name). Ryujin II: USB 0B05:1988. Ryujin III: 0B05:1AA2 / 1ADA / 1ADE / 1BCB
// and the Ryujin III WB water block 0B05:1B51 (owner's; same device class,
// assumed to share the protocol). Commands go to HID interface 1. 65-byte reports, report id 0xEC; responses echo the command
// with bit 7 cleared. Reverse-engineered by others; sources:
//  - liquidctl asus_ryujin driver and protocol notes (GPL-3.0-or-later)
//  - github.com/marzliak/asus-rog-protocol-notes docs/ryujin-ii.md
//    (CC BY 4.0), tested on firmware AURJ1-S750-0104
//  - github.com/zaclanzon/ryujin-iii-lcd-linux docs/protocol.md (MIT), Ryujin
//    III, firmware AURJ2-S750-0108
//
// ClosedRGB only uses the LCD's built-in hardware-monitor (text) mode and
// sensor reads. Pump/fan duty (0x1A, 0x21), display power (0x5C), media
// upload / flash (0x70-0x7F, bulk endpoint) and firmware commands are never
// sent: AllowedFrame() refuses them.
namespace RyujinII {

constexpr uint16_t kVid = 0x0B05;
constexpr uint16_t kPid = 0x1988;  // Ryujin II
constexpr int kInterface = 1;

enum class Gen { II, III };
struct Model {
    uint16_t pid;
    const char* name;
    Gen gen;
};
const std::vector<Model>& Models();
int MaxLines(Gen gen);
constexpr uint16_t kUsagePage = 0xFF72;
constexpr uint16_t kUsage = 0x00A1;
constexpr size_t kReportSize = 65;
constexpr uint8_t kReportId = 0xEC;

// Reads (bit 7 set).
constexpr uint8_t kGetFirmware = 0x82;
constexpr uint8_t kGetCooler = 0x99;   // liquid temp, pump rpm, pump-head fan rpm
constexpr uint8_t kGetDuties = 0x9A;
constexpr uint8_t kGetFanRpm = 0xA0;
constexpr uint8_t kGetFanDuty = 0xA1;
constexpr uint8_t kCheckSupport = 0xD0;  // Ryujin III
// LCD hardware-monitor text mode.
constexpr uint8_t kSetMode = 0x51;
constexpr uint8_t kModeHardwareMonitor = 0x21;
constexpr uint8_t kSetLayout = 0x52;
constexpr uint8_t kSetLine = 0x53;

constexpr int kMaxLines = 4;
constexpr size_t kLabelMax = 11;   // what Armoury Crate sends
constexpr size_t kLabelOffset = 3;
constexpr size_t kValueOffset = 39;

// Sensor group of line 0 (decides its icon). Wire numbering.
enum class Group : uint8_t { Voltage = 0, Fan = 1, Temperature = 2, Frequency = 3, WaterFlow = 4 };

// Units the firmware draws as its own glyphs (UTF-8).
extern const char* const kUnitCelsius;  // U+2103
extern const char* const kUnitGHz;      // U+338F
extern const char* const kUnitRpm;      // U+218C

struct Line {
    std::string label;
    std::string value;  // number + one unit character, e.g. "31.5" + kUnitCelsius
};

std::vector<uint8_t> BuildRead(uint8_t cmd);
std::vector<uint8_t> BuildMonitorMode();
// Dark theme, `lines` lines (1-4), group of line 0.
std::vector<uint8_t> BuildLayout(int lines, Group group0);
std::vector<uint8_t> BuildLine(int slot, const Line& line);
// Ryujin III: page begin (black background, white text), line (18-byte label
// at b3, value at b21), commit (line count - 1). Max 3 lines.
std::vector<uint8_t> BuildLayoutBeginIII();
std::vector<uint8_t> BuildLineIII(int slot, const Line& line);
std::vector<uint8_t> BuildLayoutCommitIII(int lines);

// Live picture stream (what AIDA64 uses; reported for the Ryujin II in
// zaclanzon/ryujin-iii-lcd-linux docs/protocol.md, unverified on the III):
// EC 51 20 00 00, then EC 7F 03 <frame size u32 LE>, then raw 320x240 BGR888
// frames on the vendor interface's bulk OUT endpoint 0x01. Nothing is stored
// on the cooler (no 72/73 file commands are ever sent).
constexpr uint8_t kModeLiveStream = 0x20;
constexpr uint8_t kModeDefaultAnimation = 0x14;  // the ROG animation
constexpr uint8_t kStreamTransfer = 0x7F;
constexpr uint8_t kStreamLive = 0x03;
constexpr int kStreamWidth = 320;
constexpr int kStreamHeight = 240;
constexpr uint32_t kStreamFrameBytes = kStreamWidth * kStreamHeight * 3;  // 230400
constexpr size_t kBulkChunk = 4096;
std::vector<uint8_t> BuildLiveStreamMode();
std::vector<uint8_t> BuildStreamStart(uint32_t frameBytes = kStreamFrameBytes);
std::vector<uint8_t> BuildDefaultAnimation();

// True only for frames ClosedRGB may send (see above).
bool AllowedFrame(const std::vector<uint8_t>& frame);

// True if `msg` is the response to read command `cmd`.
bool IsResponse(const std::vector<uint8_t>& msg, uint8_t cmd);

struct Cooler {
    float liquidC = 0;
    int pumpRpm = 0;
    int pumpFanRpm = 0;
};
bool ParseCooler(const std::vector<uint8_t>& msg, Cooler& out);
bool ParseCoolerIII(const std::vector<uint8_t>& msg, Cooler& out);  // liquidctl offsets
std::string Hex(const std::vector<uint8_t>& msg, size_t maxBytes = 24);
std::string ParseFirmware(const std::vector<uint8_t>& msg);

std::string FormatTemp(float c);  // "31.5℃"
std::string FormatRpm(int rpm);   // "2640↌"

}  // namespace RyujinII
