// Ryujin II protocol, from liquidctl (asus_ryujin) and
// github.com/marzliak/asus-rog-protocol-notes. See RyujinIIProtocol.h.

#include "controllers/RyujinIIProtocol.h"

#include <cstdio>

namespace RyujinII {

const char* const kUnitCelsius = "\xE2\x84\x83";
const char* const kUnitGHz = "\xE3\x8E\x8F";
const char* const kUnitRpm = "\xE2\x86\x8C";

static std::vector<uint8_t> Frame(uint8_t cmd) {
    std::vector<uint8_t> f(kReportSize, 0);
    f[0] = kReportId;
    f[1] = cmd;
    return f;
}

std::vector<uint8_t> BuildRead(uint8_t cmd) { return Frame(cmd); }

std::vector<uint8_t> BuildMonitorMode() {
    auto f = Frame(kSetMode);
    f[2] = kModeHardwareMonitor;
    return f;
}

std::vector<uint8_t> BuildLayout(int lines, Group group0) {
    if (lines < 1) lines = 1;
    if (lines > kMaxLines) lines = kMaxLines;
    auto f = Frame(kSetLayout);
    f[2] = 0x02;  // dark theme
    f[3] = static_cast<uint8_t>(lines - 1);
    f[4] = f[5] = static_cast<uint8_t>(group0);
    // Dark theme: b9..b25 = 0xFF (Armoury Crate's frame).
    for (size_t i = 9; i <= 25; ++i) f[i] = 0xFF;
    return f;
}

std::vector<uint8_t> BuildLine(int slot, const Line& line) {
    auto f = Frame(kSetLine);
    f[2] = static_cast<uint8_t>(slot < 0 ? 0 : (slot >= kMaxLines ? kMaxLines - 1 : slot));
    size_t n = 0;
    for (char c : line.label) {
        if (n >= kLabelMax) break;
        const unsigned char u = static_cast<unsigned char>(c);
        f[kLabelOffset + n++] = (u >= 0x20 && u < 0x7F) ? u : '?';
    }
    // Value: whole UTF-8 string if it fits (leave the last byte 0).
    if (line.value.size() < kReportSize - kValueOffset) {
        for (size_t i = 0; i < line.value.size(); ++i) f[kValueOffset + i] = static_cast<uint8_t>(line.value[i]);
    }
    return f;
}

bool AllowedFrame(const std::vector<uint8_t>& f) {
    if (f.size() != kReportSize || f[0] != kReportId) return false;
    switch (f[1]) {
        case kGetFirmware:
        case kGetCooler:
        case kGetDuties:
        case kGetFanRpm:
        case kGetFanDuty:
            return true;
        case kSetMode:
            return f[2] == kModeHardwareMonitor;
        case kSetLayout:
            return f[3] < kMaxLines && f[4] <= 4 && f[4] == f[5];
        case kSetLine:
            return f[2] < kMaxLines;
        default:
            return false;  // never pump/fan duty, display power, flash, firmware
    }
}

bool IsResponse(const std::vector<uint8_t>& m, uint8_t cmd) {
    return m.size() >= 10 && m[0] == kReportId && m[1] == static_cast<uint8_t>(cmd & 0x7F);
}

bool ParseCooler(const std::vector<uint8_t>& m, Cooler& out) {
    if (!IsResponse(m, kGetCooler)) return false;
    // liquidctl: temp at [3] + [4]/10, pump rpm u16le at [5], fan rpm at [7].
    out.liquidC = static_cast<float>(m[3]) + static_cast<float>(m[4]) / 10.0f;
    out.pumpRpm = m[5] | (m[6] << 8);
    out.pumpFanRpm = m[7] | (m[8] << 8);
    return true;
}

std::string ParseFirmware(const std::vector<uint8_t>& m) {
    if (!IsResponse(m, kGetFirmware)) return {};
    std::string s;
    for (size_t i = 3; i < m.size() && i < 18 && m[i] != 0; ++i) s.push_back(static_cast<char>(m[i]));
    return s;
}

std::string FormatTemp(float c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(c));
    return std::string(buf) + kUnitCelsius;
}

std::string FormatRpm(int rpm) { return std::to_string(rpm < 0 ? 0 : rpm) + kUnitRpm; }

}  // namespace RyujinII
