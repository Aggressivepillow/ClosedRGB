// Ryujin II protocol, from liquidctl (asus_ryujin) and
// github.com/marzliak/asus-rog-protocol-notes. See RyujinIIProtocol.h.

#include "controllers/RyujinIIProtocol.h"

#include <cstdio>
#include <initializer_list>

namespace RyujinII {

const char* const kUnitCelsius = "\xE2\x84\x83";
const char* const kUnitGHz = "\xE3\x8E\x8F";
const char* const kUnitRpm = "\xE2\x86\x8C";

const std::vector<Model>& Models() {
    static const std::vector<Model> models = {
        {0x1988, "ROG Ryujin II", Gen::II},
        {0x1B51, "ROG Ryujin III WB", Gen::III},
        {0x1AA2, "ROG Ryujin III 360", Gen::III},
        {0x1ADA, "ROG Ryujin III White", Gen::III},
        {0x1ADE, "ROG Ryujin III EVA", Gen::III},
        {0x1BCB, "ROG Ryujin III Extreme", Gen::III},
    };
    return models;
}

int MaxLines(Gen gen) { return gen == Gen::III ? 3 : kMaxLines; }

static std::vector<uint8_t> Frame(uint8_t cmd) {
    std::vector<uint8_t> f(kReportSize, 0);
    f[0] = kReportId;
    f[1] = cmd;
    return f;
}

static std::vector<uint8_t> Frame(uint8_t cmd, std::initializer_list<uint8_t> args) {
    auto f = Frame(cmd);
    size_t i = 2;
    for (uint8_t b : args) f[i++] = b;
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

std::vector<uint8_t> BuildLiveStreamMode() { return Frame(kSetMode, {kModeLiveStream, 0x00, 0x00}); }

std::vector<uint8_t> BuildDefaultAnimation() { return Frame(kSetMode, {kModeDefaultAnimation, 0x00, 0x00}); }

std::vector<uint8_t> BuildStreamStart(uint32_t n) {
    return Frame(kStreamTransfer, {kStreamLive, static_cast<uint8_t>(n), static_cast<uint8_t>(n >> 8),
                                   static_cast<uint8_t>(n >> 16), static_cast<uint8_t>(n >> 24)});
}

std::vector<uint8_t> BuildLayoutBeginIII() {
    auto f = Frame(kSetLayout);
    f[2] = 0x82;  // begin
    f[3] = 0x00;
    f[4] = f[5] = 0x02;
    // background 00 00 00 (b6..b8), then per line 00 + text FF FF FF
    for (int line = 0; line < 3; ++line) {
        const size_t at = 9 + static_cast<size_t>(line) * 4;
        f[at] = 0x00;
        f[at + 1] = f[at + 2] = f[at + 3] = 0xFF;
    }
    return f;
}

std::vector<uint8_t> BuildLineIII(int slot, const Line& line) {
    auto f = Frame(kSetLine);
    f[2] = static_cast<uint8_t>(slot < 0 ? 0 : (slot > 2 ? 2 : slot));
    size_t n = 0;
    for (char c : line.label) {
        if (n >= 18) break;
        const unsigned char u = static_cast<unsigned char>(c);
        f[3 + n++] = (u >= 0x20 && u < 0x7F) ? u : '?';
    }
    if (line.value.size() < kReportSize - 21) {
        for (size_t i = 0; i < line.value.size(); ++i) f[21 + i] = static_cast<uint8_t>(line.value[i]);
    }
    return f;
}

std::vector<uint8_t> BuildLayoutCommitIII(int lines) {
    if (lines < 1) lines = 1;
    if (lines > 3) lines = 3;
    auto f = Frame(kSetLayout);
    f[2] = 0x02;  // commit
    f[3] = static_cast<uint8_t>(lines - 1);
    f[4] = f[5] = 0x02;
    for (size_t i = 9; i < 9 + 17; ++i) f[i] = 0xFF;  // after the 00 00 00 background
    return f;
}

std::string Hex(const std::vector<uint8_t>& m, size_t maxBytes) {
    static const char* d = "0123456789ABCDEF";
    std::string s;
    for (size_t i = 0; i < m.size() && i < maxBytes; ++i) {
        if (i) s += ' ';
        s += d[m[i] >> 4];
        s += d[m[i] & 15];
    }
    return s;
}

bool AllowedFrame(const std::vector<uint8_t>& f) {
    if (f.size() != kReportSize || f[0] != kReportId) return false;
    switch (f[1]) {
        case kGetFirmware:
        case kGetCooler:
        case kGetDuties:
        case kGetFanRpm:
        case kGetFanDuty:
        case kCheckSupport:
            return true;
        case kSetMode:
            return f[2] == kModeHardwareMonitor ||
                   ((f[2] == kModeLiveStream || f[2] == kModeDefaultAnimation) && f[3] == 0 && f[4] == 0);
        case kStreamTransfer:
            // Only the live-stream announcement with exactly one 320x240 frame;
            // never sub-code 02 (file upload into the cooler's storage).
            return f[2] == kStreamLive && (f[3] | (f[4] << 8) | (f[5] << 16) | (uint32_t(f[6]) << 24)) ==
                                              kStreamFrameBytes;
        case kSetLayout:
            // II: theme 02; III: 82 begin / 02 commit. Line count < 4, group <= 4.
            return (f[2] == 0x02 || f[2] == 0x82) && f[3] < kMaxLines && f[4] <= 4 && f[4] == f[5];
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

bool ParseCoolerIII(const std::vector<uint8_t>& m, Cooler& out) {
    if (!IsResponse(m, kGetCooler) || m.size() < 12) return false;
    out.liquidC = static_cast<float>(m[5]) + static_cast<float>(m[6]) / 10.0f;
    out.pumpRpm = m[7] | (m[8] << 8);
    out.pumpFanRpm = m[10] | (m[11] << 8);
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
