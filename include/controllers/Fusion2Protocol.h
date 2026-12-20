#pragma once

// Gigabyte RGB Fusion 2 USB (ITE IT5711) packet building and parsing.
//
// Ported from OpenRGB's GigabyteRGBFusion2USBController (jackun, megadjc and
// contributors), SPDX-License-Identifier: GPL-2.0-or-later. Pure functions so
// they can be unit-tested without hardware.
//
// Every packet is a 64-byte HID feature report starting with report id 0xCC.

#include "Color.h"
#include "controllers/HidTransport.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Fusion2 {

constexpr uint8_t kReportId = 0xCC;
constexpr size_t kPacketSize = 64;
constexpr int kInterface = 0;
constexpr uint16_t kUsagePage = 0xFF89;
constexpr uint16_t kUsage = 0x00CC;

// Commands (second byte of a packet).
constexpr uint8_t kCmdApply = 0x28;
constexpr uint8_t kCmdBeat = 0x31;       // hardware audio-sync mode
constexpr uint8_t kCmdLampArray = 0x48;  // Windows Dynamic Lighting control
constexpr uint8_t kCmdGetInfo = 0x60;
constexpr uint8_t kCmdGetCalibration = 0x61;  // IT5711: byte order of strips 2-5

constexpr uint8_t kEffectStatic = 1;
constexpr uint8_t kSupportsLampArray = 0x02;  // bit in Info::supportFlags

// One lighting zone, identified by its LED index (0..10). Onboard zones on the
// IT5711 are also small addressable strips: `directHeader` is the packet
// header for per-LED ("direct") colours, 0 if there is none.
struct Zone {
    const char* name;
    int ledIndex;
    uint8_t directHeader;
};

// Where R, G and B go inside each 3-byte LED of a direct packet.
struct ByteOrder {
    uint8_t r = 0, g = 1, b = 2;
};

// Decode a calibration word (OpenRGB: r = byte 2, g = byte 1, b = byte 0).
// False unless it is a permutation of 0, 1, 2.
bool DecodeByteOrder(uint32_t word, ByteOrder& out);

// Onboard (non-header) zones of the X870E AORUS PRO X3D ICE, from OpenRGB's
// layout 11 for 048D:5711. ARGB headers (D_LED1..3) and the 12 V header
// (LED_C) are deliberately not listed: ClosedRGB never writes to them.
const std::vector<Zone>& OnboardZones();

// Bit mask (1 << ledIndex) of the given zones.
uint32_t ZoneMask(const std::vector<Zone>& zones);

// 64-byte packet: CC <cmd> <a> <b> 00...
std::vector<uint8_t> BuildCommand(uint8_t cmd, uint8_t a = 0, uint8_t b = 0);

// Static colour for one LED index at full brightness.
std::vector<uint8_t> BuildStaticEffect(int ledIndex, const Color& c, uint8_t brightness = 0xFF);

// Apply the effects written for the zones in `mask` (and only those).
std::vector<uint8_t> BuildApply(uint32_t mask);

// Pick the lighting interface among a device's HID interfaces: usage page
// 0xFF89 with usage 0xCC first, then any usage on page 0xFF89. The interface
// number is not checked (Windows can report it differently). Returns the
// index into `ifaces`, or -1 if none fits.
int ChooseInterface(const std::vector<HidInterfaceInfo>& ifaces);

// "interface 0, page 0xFF89, usage 0x00CC; ..." for log messages.
std::string DescribeInterfaces(const std::vector<HidInterfaceInfo>& ifaces);

// Direct (per-LED) colour packets: every LED in `ledCount` set to `c`.
// 19 LEDs per packet: [0] report id, [1] header, [2..3] byte offset LE,
// [4] byte count, [5..61] LED bytes.
std::vector<std::vector<uint8_t>> BuildDirectColor(uint8_t header, const Color& c, int ledCount,
                                                   const ByteOrder& order);

// Byte orders for the two onboard strips from the kCmdGetCalibration reply
// (cal_strip4 at [12..15], cal_strip5 at [16..19]). Each one that is missing
// or invalid keeps its default (R, G, B).
void ParseOnboardCalibration(const std::vector<uint8_t>& report, ByteOrder& onboard1,
                             ByteOrder& onboard2);

struct Info {
    uint8_t product = 0;
    uint8_t deviceNum = 0;
    uint8_t supportFlags = 0;
    std::string firmware;  // "a.b.c.d"
    std::string productName;
    uint32_t chipId = 0;
};

// Parse the reply to kCmdGetInfo. False if it is too short or not ours.
bool ParseInfo(const std::vector<uint8_t>& report, Info& out);

} // namespace Fusion2
