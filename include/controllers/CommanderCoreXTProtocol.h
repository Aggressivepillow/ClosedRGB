#pragma once

// Corsair Commander Core XT (1B1C:0C2A) USB HID protocol: packet building and
// response parsing only. No I/O happens here, so everything is unit-testable.
//
// Protocol adapted from OpenRGB's CorsairCommanderCoreController
// (Jeff P., Nikola Jurkovic; GPL-2.0-or-later) and liquidctl's protocol notes
// (docs/developer/protocol/commander_core.md).
//
// SAFETY: the only speed write this module can build is "fixed 100% on every
// port" (owner's choice: all fans and pump always at maximum). There is no way
// to build a lower speed or a curve. Curves (0x62 0x6d) are never written.

#include <cstdint>
#include <string>
#include <vector>
#include "Color.h"

namespace CommanderCoreXT {

using Packet = std::vector<uint8_t>;

// Output report size including the leading report-ID byte (0x00).
constexpr size_t kPacketSize = 385;
constexpr int kFanPorts = 6;
constexpr int kLedsPerFanPort = 34;     // ports are forced to 34-LED (QL) mode
constexpr int kMaxExternalLeds = 204;
// LEDs declared on the separate "RGB LED" port, where Hydro X parts (such
// as an XD5 pump/res) are chained. More than are fitted is harmless: data
// for missing LEDs is ignored. 0 would switch the port off.
constexpr int kDefaultExternalLeds = 64;

// HID interface that carries the protocol.
constexpr uint16_t kUsagePage = 0xFF42;
constexpr uint16_t kUsage = 0x01;
constexpr int kInterface = 0;

// Endpoints ("modes") and their data types.
constexpr uint8_t kEndpointFanMode[2]     = {0x1E, 0x00};
constexpr uint8_t kDataTypeFanMode[2]     = {0x0D, 0x00};
constexpr uint8_t kEndpointLedAmount[2]   = {0x1D, 0x00};
constexpr uint8_t kEndpointLedCount[2]    = {0x20, 0x00};  // LEDs detected per RGB port (read)
constexpr uint8_t kDataTypeLedAmount[2]   = {0x0C, 0x00};
constexpr uint8_t kEndpointRgb[2]         = {0x22, 0x00};
constexpr uint8_t kDataTypeRgb[2]         = {0x12, 0x00};
constexpr uint8_t kEndpointSpeeds[2]      = {0x17, 0x00};
constexpr uint8_t kDataTypeSpeeds[2]      = {0x06, 0x00};
constexpr uint8_t kEndpointConnected[2]   = {0x1A, 0x00};
constexpr uint8_t kDataTypeConnected[2]   = {0x09, 0x00};
constexpr uint8_t kEndpointTemps[2]       = {0x21, 0x00};
constexpr uint8_t kDataTypeTemps[2]       = {0x10, 0x00};
constexpr uint8_t kEndpointSpeedMode[2]   = {0x60, 0x6D};
constexpr uint8_t kDataTypeSpeedMode[2]   = {0x03, 0x00};
constexpr uint8_t kEndpointFixedPct[2]    = {0x61, 0x6D};
constexpr uint8_t kDataTypeFixedPct[2]    = {0x04, 0x00};
constexpr uint8_t kSpeedModeFixed = 0x00;

// One command packet: [0x00 report id][0x08][cmd0][cmd1][data...] zero-padded.
Packet BuildCommand(uint8_t cmd0, uint8_t cmd1, const std::vector<uint8_t>& data = {});

Packet BuildWake();        // software mode ("wake")
Packet BuildSleep();       // back to hardware mode ("sleep")
Packet BuildGetFirmware(); // also used as keep-alive

// Packets that write `data` to an endpoint: open, write (+ write-more), close.
std::vector<Packet> BuildWriteSequence(const uint8_t endpoint[2], const uint8_t dataType[2],
                                       const std::vector<uint8_t>& data);

// Packets that read an endpoint: open, read, close. The response to the
// second packet (index 1) carries the data.
std::vector<Packet> BuildReadSequence(const uint8_t endpoint[2]);

// 15-byte payload for endpoint 0x1E that puts all six fan RGB ports into
// 34-LED mode (and enables the external RGB header if externalPort is true).
std::vector<uint8_t> BuildFanModeConfig(bool externalPort);

// 15-byte payload for endpoint 0x1D: LED count on the external RGB header.
std::vector<uint8_t> BuildLedAmountConfig(int externalLeds);

// RGB payload for endpoint 0x22: `externalLeds` LEDs on the external header
// (no padding), then 34 LEDs for each of the 6 fan ports, all one color.
std::vector<uint8_t> BuildSolidColorRgb(Color color, int externalLeds);

// ---- Responses ------------------------------------------------------------
// A response (as returned by hid_read) starts 0x00, <cmd0 echo>, <status>,
// then for endpoint reads <data type 2 bytes>, <payload...>.

// True if `response` answers a command starting with `cmd0`.
bool IsResponseTo(const std::vector<uint8_t>& response, uint8_t cmd0);

// Payload of an endpoint read, or false if the data type does not match.
bool ExtractReadPayload(const std::vector<uint8_t>& response, const uint8_t dataType[2],
                        std::vector<uint8_t>& payload);

// Firmware "v1.4.62" from a get-firmware response (empty if malformed).
// LED counts per RGB port from the full response to a read of
// kEndpointLedCount (as OpenRGB GetLedCounts). Empty if malformed.
std::vector<int> ParseLedCounts(const std::vector<uint8_t>& response);
std::string ParseFirmware(const std::vector<uint8_t>& response);

// Fan speeds in RPM, one per port, from a 0x17 payload.
std::vector<int> ParseSpeeds(const std::vector<uint8_t>& payload);

// Connected flags, one per port, from a 0x1A payload (0x07 = connected).
std::vector<bool> ParseConnected(const std::vector<uint8_t>& payload);

// Probe temperatures in °C (NaN when the probe is not connected), from a 0x21 payload.
std::vector<float> ParseTemps(const std::vector<uint8_t>& payload);

// ---- Fixed 100% speed ------------------------------------------------------
// Payloads read from 0x60 0x6d (count, mode per port) and 0x61 0x6d
// (count, 16-bit percent per port).

// True if every port is in fixed mode at 100%.
bool AllPortsAtMax(const std::vector<uint8_t>& modePayload, const std::vector<uint8_t>& pctPayload);

// Write payloads that set every port (same count as read) to fixed / 100%.
// Empty if the read payload is malformed.
std::vector<uint8_t> BuildAllFixedMode(const std::vector<uint8_t>& modePayload);
std::vector<uint8_t> BuildAll100Percent(const std::vector<uint8_t>& pctPayload);

} // namespace CommanderCoreXT
