// Gigabyte RGB Fusion 2 USB packets.
// Ported from OpenRGB's GigabyteRGBFusion2USBController,
// SPDX-License-Identifier: GPL-2.0-or-later.

#include "controllers/Fusion2Protocol.h"

#include <cstdio>

namespace Fusion2 {

namespace {
void PutLE32(std::vector<uint8_t>& p, size_t at, uint32_t v) {
    p[at] = static_cast<uint8_t>(v);
    p[at + 1] = static_cast<uint8_t>(v >> 8);
    p[at + 2] = static_cast<uint8_t>(v >> 16);
    p[at + 3] = static_cast<uint8_t>(v >> 24);
}
uint32_t GetLE32(const std::vector<uint8_t>& p, size_t at) {
    return static_cast<uint32_t>(p[at]) | (static_cast<uint32_t>(p[at + 1]) << 8) |
           (static_cast<uint32_t>(p[at + 2]) << 16) | (static_cast<uint32_t>(p[at + 3]) << 24);
}
} // namespace

const std::vector<Zone>& LightingZones() {
    // name, LED index, direct header, calibration slot, direct LEDs
    static const std::vector<Zone> zones = {
        {"D_LED1 header", 5, 0x58, 0, 120},
        {"D_LED2 header", 6, 0x59, 1, 120},
        {"D_LED3 header", 7, 0x62, 2, 120},
        {"I/O Cover", 9, 0x64, 4, 32},        // OpenRGB LED10 / ONBOARD1_ARGB
        {"Chipset Accent", 10, 0x65, 5, 32},  // OpenRGB LED11 / ONBOARD2_ARGB
    };
    return zones;
}

uint32_t ZoneMask(const std::vector<Zone>& zones) {
    uint32_t mask = 0;
    for (const auto& z : zones) {
        if (z.ledIndex >= 0 && z.ledIndex < 32) mask |= 1u << z.ledIndex;
    }
    return mask;
}

std::vector<uint8_t> BuildCommand(uint8_t cmd, uint8_t a, uint8_t b) {
    std::vector<uint8_t> p(kPacketSize, 0);
    p[0] = kReportId;
    p[1] = cmd;
    p[2] = a;
    p[3] = b;
    return p;
}

// Layout (OpenRGB PktEffect): [0] report id, [1] header, [2..5] zone mask,
// [6..9] zone mask hi, [10] reserved, [11] effect type, [12] max brightness,
// [13] min brightness, [14..17] colour 0 as B,G,R,0, [18..21] colour 1,
// [22..29] four 16-bit periods, [30..33] effect params.
std::vector<uint8_t> BuildStaticEffect(int ledIndex, const Color& c, uint8_t brightness) {
    std::vector<uint8_t> p(kPacketSize, 0);
    p[0] = kReportId;
    if (ledIndex >= 0 && ledIndex < 8) {
        p[1] = static_cast<uint8_t>(0x20 + ledIndex);
    } else if (ledIndex >= 8 && ledIndex < 11) {
        p[1] = static_cast<uint8_t>(0x90 + (ledIndex - 8));
    } else {
        return {};  // not a valid single-colour LED index
    }
    PutLE32(p, 2, 1u << ledIndex);
    p[11] = kEffectStatic;
    p[12] = brightness;
    p[13] = 0;
    p[14] = c.b;
    p[15] = c.g;
    p[16] = c.r;
    return p;
}

std::vector<std::vector<uint8_t>> BuildZoneResets() {
    std::vector<std::vector<uint8_t>> out;
    for (int idx = 0; idx <= 10; ++idx) {
        if (idx == kLedCIndex) continue;
        const uint8_t reg = static_cast<uint8_t>(idx < 8 ? 0x20 + idx : 0x90 + (idx - 8));
        out.push_back(BuildCommand(reg, 0, 0));
    }
    return out;
}

std::vector<uint8_t> BuildApply(uint32_t mask) {
    std::vector<uint8_t> p(kPacketSize, 0);
    p[0] = kReportId;
    p[1] = kCmdApply;
    PutLE32(p, 2, mask);
    return p;
}

int ChooseInterface(const std::vector<HidInterfaceInfo>& ifaces) {
    for (size_t i = 0; i < ifaces.size(); ++i) {
        if (ifaces[i].usagePage == kUsagePage && ifaces[i].usage == kUsage && !ifaces[i].path.empty())
            return static_cast<int>(i);
    }
    for (size_t i = 0; i < ifaces.size(); ++i) {
        if (ifaces[i].usagePage == kUsagePage && !ifaces[i].path.empty()) return static_cast<int>(i);
    }
    return -1;
}

std::string DescribeInterfaces(const std::vector<HidInterfaceInfo>& ifaces) {
    std::string s;
    for (const auto& i : ifaces) {
        char text[80];
        std::snprintf(text, sizeof(text), "%sinterface %d, page 0x%04X, usage 0x%04X",
                      s.empty() ? "" : "; ", i.interfaceNumber, i.usagePage, i.usage);
        s += text;
    }
    return s.empty() ? "none" : s;
}

bool DecodeByteOrder(uint32_t word, ByteOrder& out) {
    const uint8_t r = static_cast<uint8_t>(word >> 16), g = static_cast<uint8_t>(word >> 8),
                  b = static_cast<uint8_t>(word);
    if (r > 2 || g > 2 || b > 2 || r == g || g == b || r == b) return false;
    out.r = r;
    out.g = g;
    out.b = b;
    return true;
}

std::vector<std::vector<uint8_t>> BuildDirectColor(uint8_t header, const Color& c, int ledCount,
                                                   const ByteOrder& order) {
    return BuildDirectPattern(header, {c}, ledCount, order);
}

std::vector<std::vector<uint8_t>> BuildDirectPattern(uint8_t header, const std::vector<Color>& pattern,
                                                     int ledCount, const ByteOrder& order) {
    constexpr int kLedsPerPacket = 19;
    std::vector<std::vector<uint8_t>> out;
    if (pattern.empty()) return out;
    int offset = 0;  // in bytes
    int led = 0;
    for (int left = ledCount; left > 0;) {
        const int n = left < kLedsPerPacket ? left : kLedsPerPacket;
        std::vector<uint8_t> p(kPacketSize, 0);
        p[0] = kReportId;
        p[1] = header;
        p[2] = static_cast<uint8_t>(offset);
        p[3] = static_cast<uint8_t>(offset >> 8);
        p[4] = static_cast<uint8_t>(n * 3);
        for (int i = 0; i < n; ++i, ++led) {
            const Color& c = pattern[static_cast<size_t>(led) % pattern.size()];
            const size_t at = 5 + static_cast<size_t>(i) * 3;
            p[at + order.r] = c.r;
            p[at + order.g] = c.g;
            p[at + order.b] = c.b;
        }
        out.push_back(std::move(p));
        offset += n * 3;
        left -= n;
    }
    return out;
}

void ParseInfoCalibration(const std::vector<uint8_t>& r, ByteOrder (&slots)[6]) {
    if (r.size() < kPacketSize || r[0] != kReportId) return;
    DecodeByteOrder(GetLE32(r, 44), slots[0]);
    DecodeByteOrder(GetLE32(r, 48), slots[1]);
}

void ParseExtraCalibration(const std::vector<uint8_t>& r, ByteOrder (&slots)[6]) {
    if (r.size() < 20 || r[0] != kReportId) return;
    for (int i = 0; i < 4; ++i) DecodeByteOrder(GetLE32(r, 4 + 4 * static_cast<size_t>(i)), slots[2 + i]);
}

// Layout (OpenRGB IT8297Report): [0] report id, [1] product, [2] device num,
// [3] strip detect, [4..7] firmware, [8..10] ARGB LED counts, [11] support
// flags, [12..39] product string, [40..63] calibration and chip id.
bool ParseInfo(const std::vector<uint8_t>& r, Info& out) {
    if (r.size() < kPacketSize || r[0] != kReportId) return false;
    out.product = r[1];
    out.deviceNum = r[2];
    out.supportFlags = r[11];
    const uint32_t fw = GetLE32(r, 4);
    char text[24];
    std::snprintf(text, sizeof(text), "%u.%u.%u.%u", fw & 0xFF, (fw >> 8) & 0xFF,
                  (fw >> 16) & 0xFF, (fw >> 24) & 0xFF);
    out.firmware = text;
    out.productName.clear();
    for (size_t i = 12; i < 40 && r[i] != 0; ++i) {
        const char ch = static_cast<char>(r[i]);
        out.productName += (ch >= 0x20 && ch < 0x7F) ? ch : '?';
    }
    out.chipId = GetLE32(r, 56);
    return true;
}

} // namespace Fusion2
