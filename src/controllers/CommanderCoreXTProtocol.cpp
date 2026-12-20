// Portions adapted from OpenRGB's CorsairCommanderCoreController
// (Jeff P., Nikola Jurkovic), SPDX-License-Identifier: GPL-2.0-or-later

#include "controllers/CommanderCoreXTProtocol.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace CommanderCoreXT {

Packet BuildCommand(uint8_t cmd0, uint8_t cmd1, const std::vector<uint8_t>& data) {
    Packet buf(kPacketSize, 0x00);
    buf[0] = 0x00;  // report id
    buf[1] = 0x08;
    buf[2] = cmd0;
    buf[3] = cmd1;
    const size_t n = std::min(data.size(), kPacketSize - 4);
    std::copy(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(n), buf.begin() + 4);
    return buf;
}

Packet BuildWake()        { return BuildCommand(0x01, 0x03, {0x00, 0x02}); }
Packet BuildSleep()       { return BuildCommand(0x01, 0x03, {0x00, 0x01}); }
Packet BuildGetFirmware() { return BuildCommand(0x02, 0x13); }

static Packet BuildOpenEndpoint(const uint8_t endpoint[2]) {
    return BuildCommand(0x0D, 0x00, {endpoint[0], endpoint[1]});
}

static Packet BuildCloseEndpoint() {
    return BuildCommand(0x05, 0x01);
}

std::vector<Packet> BuildWriteSequence(const uint8_t endpoint[2], const uint8_t dataType[2],
                                       const std::vector<uint8_t>& data) {
    std::vector<Packet> packets;
    packets.push_back(BuildOpenEndpoint(endpoint));

    const size_t total = data.size();
    size_t index = 0;

    // First packet: [len lo][len hi][00][00][type0][type1][data...]
    // where len counts the data plus the 2 data-type bytes.
    {
        const size_t firstCap = kPacketSize - 10;
        const size_t n = std::min(total, firstCap);
        const size_t realLen = total + 2;
        std::vector<uint8_t> body;
        body.reserve(n + 6);
        body.push_back(static_cast<uint8_t>(realLen & 0xFF));
        body.push_back(static_cast<uint8_t>((realLen >> 8) & 0xFF));
        body.push_back(0x00);
        body.push_back(0x00);
        body.push_back(dataType[0]);
        body.push_back(dataType[1]);
        body.insert(body.end(), data.begin(), data.begin() + static_cast<std::ptrdiff_t>(n));
        packets.push_back(BuildCommand(0x06, 0x00, body));
        index = n;
    }

    // Continuation packets carry raw data.
    const size_t moreCap = kPacketSize - 4;
    while (index < total) {
        const size_t n = std::min(total - index, moreCap);
        std::vector<uint8_t> body(data.begin() + static_cast<std::ptrdiff_t>(index),
                                  data.begin() + static_cast<std::ptrdiff_t>(index + n));
        packets.push_back(BuildCommand(0x07, 0x00, body));
        index += n;
    }

    packets.push_back(BuildCloseEndpoint());
    return packets;
}

std::vector<Packet> BuildReadSequence(const uint8_t endpoint[2]) {
    return {BuildOpenEndpoint(endpoint), BuildCommand(0x08, 0x00), BuildCloseEndpoint()};
}

std::vector<uint8_t> BuildFanModeConfig(bool externalPort) {
    // Mirrors OpenRGB SetFanMode() for the XT.
    std::vector<uint8_t> buf(15, 0x00);
    buf[0] = 0x07;
    size_t index = 3, maxIndex = 15;
    if (externalPort) {
        buf[1] = 0x01;
        buf[2] = 0x01;
    } else {
        buf[1] = 0x00;
        buf[2] = 0x00;
        index = 2;
        maxIndex = 14;
    }
    for (size_t i = index; i < maxIndex; i += 2) {
        buf[i] = 0x01;
        buf[i + 1] = 0x06;
    }
    return buf;
}

std::vector<uint8_t> BuildLedAmountConfig(int externalLeds) {
    std::vector<uint8_t> buf(15, 0x00);
    buf[0] = 0x07;
    buf[1] = static_cast<uint8_t>(std::max(0, std::min(kMaxExternalLeds, externalLeds)));
    return buf;
}

std::vector<uint8_t> BuildSolidColorRgb(Color color, int externalLeds) {
    externalLeds = std::max(0, std::min(kMaxExternalLeds, externalLeds));
    const int totalLeds = externalLeds + kFanPorts * kLedsPerFanPort;
    std::vector<uint8_t> data;
    data.reserve(static_cast<size_t>(totalLeds) * 3);
    for (int i = 0; i < totalLeds; ++i) {
        data.push_back(color.r);
        data.push_back(color.g);
        data.push_back(color.b);
    }
    return data;
}

bool IsResponseTo(const std::vector<uint8_t>& response, uint8_t cmd0) {
    return response.size() >= 3 && response[0] == 0x00 && response[1] == cmd0;
}

bool ExtractReadPayload(const std::vector<uint8_t>& response, const uint8_t dataType[2],
                        std::vector<uint8_t>& payload) {
    if (response.size() < 6) return false;
    if (response[3] != dataType[0] || response[4] != dataType[1]) return false;
    payload.assign(response.begin() + 5, response.end());
    return true;
}

std::vector<int> ParseLedCounts(const std::vector<uint8_t>& response) {
    std::vector<int> counts;
    if (response.size() < 6) return counts;
    const size_t n = response[5];
    for (size_t i = 0; i < n && i < 16; ++i) {
        const size_t lo = i * 4 + 8;
        if (lo + 1 >= response.size()) break;
        counts.push_back(response[lo] | (response[lo + 1] << 8));
    }
    return counts;
}

std::string ParseFirmware(const std::vector<uint8_t>& response) {
    if (response.size() < 6) return "";
    return "v" + std::to_string(response[3]) + "." + std::to_string(response[4]) + "." +
           std::to_string(response[5]);
}

std::vector<int> ParseSpeeds(const std::vector<uint8_t>& payload) {
    std::vector<int> speeds;
    if (payload.empty()) return speeds;
    const size_t count = payload[0];
    for (size_t i = 0; i < count && 2 + i * 2 < payload.size(); ++i) {
        speeds.push_back(payload[1 + i * 2] | (payload[2 + i * 2] << 8));
    }
    return speeds;
}

std::vector<bool> ParseConnected(const std::vector<uint8_t>& payload) {
    std::vector<bool> connected;
    if (payload.empty()) return connected;
    const size_t count = payload[0];
    for (size_t i = 0; i < count && 1 + i < payload.size(); ++i) {
        connected.push_back(payload[1 + i] == 0x07);
    }
    return connected;
}

std::vector<float> ParseTemps(const std::vector<uint8_t>& payload) {
    std::vector<float> temps;
    if (payload.empty()) return temps;
    const size_t count = payload[0];
    for (size_t i = 0; i < count && 3 + i * 3 < payload.size(); ++i) {
        const size_t at = 1 + i * 3;
        if (payload[at] == 0x00) {
            const int tenths = payload[at + 1] | (payload[at + 2] << 8);
            temps.push_back(static_cast<float>(tenths) / 10.0f);
        } else {
            temps.push_back(std::numeric_limits<float>::quiet_NaN());
        }
    }
    return temps;
}

namespace {
// Port count, if the payload is long enough for `bytesPerPort` per port.
bool PortCount(const std::vector<uint8_t>& payload, size_t bytesPerPort, size_t& count) {
    if (payload.empty()) return false;
    count = payload[0];
    return count > 0 && count <= 16 && payload.size() >= 1 + count * bytesPerPort;
}
}

bool AllPortsAtMax(const std::vector<uint8_t>& modePayload, const std::vector<uint8_t>& pctPayload) {
    size_t modes, pcts;
    if (!PortCount(modePayload, 1, modes) || !PortCount(pctPayload, 2, pcts) || modes != pcts) {
        return false;
    }
    for (size_t i = 0; i < modes; ++i) {
        if (modePayload[1 + i] != kSpeedModeFixed) return false;
        const int pct = pctPayload[1 + i * 2] | (pctPayload[2 + i * 2] << 8);
        if (pct != 100) return false;
    }
    return true;
}

std::vector<uint8_t> BuildAllFixedMode(const std::vector<uint8_t>& modePayload) {
    size_t count;
    if (!PortCount(modePayload, 1, count)) return {};
    std::vector<uint8_t> out(1 + count, kSpeedModeFixed);
    out[0] = static_cast<uint8_t>(count);
    return out;
}

std::vector<uint8_t> BuildAll100Percent(const std::vector<uint8_t>& pctPayload) {
    size_t count;
    if (!PortCount(pctPayload, 2, count)) return {};
    std::vector<uint8_t> out(1 + count * 2, 0x00);
    out[0] = static_cast<uint8_t>(count);
    for (size_t i = 0; i < count; ++i) {
        out[1 + i * 2] = 100;
        out[2 + i * 2] = 0;
    }
    return out;
}

} // namespace CommanderCoreXT
