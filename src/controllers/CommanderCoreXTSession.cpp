// Portions adapted from OpenRGB's CorsairCommanderCoreController
// (Jeff P., Nikola Jurkovic), SPDX-License-Identifier: GPL-2.0-or-later

#include "controllers/CommanderCoreXTSession.h"
#include "controllers/CommanderCoreXTProtocol.h"
#include "Logger.h"

namespace CC = CommanderCoreXT;

namespace {
constexpr int kReadTimeoutMs = 500;
constexpr int kMaxReadsPerCommand = 8;
}

CommanderCoreXTSession::CommanderCoreXTSession(std::unique_ptr<HidTransport> transport, int externalLeds)
    : transport_(std::move(transport)), externalLeds_(externalLeds) {}

CommanderCoreXTSession::~CommanderCoreXTSession() {
    Close();
}

bool CommanderCoreXTSession::Fail(const std::string& message) {
    lastError_ = message;
    LOG_ERROR("Commander Core XT: " << message);
    return false;
}

bool CommanderCoreXTSession::Exchange(const std::vector<uint8_t>& packet, std::vector<uint8_t>* response) {
    if (!transport_) return Fail("no device handle");

    // Drop stale input reports so the next read answers this command.
    std::vector<uint8_t> scratch;
    for (int i = 0; i < 16 && transport_->Read(scratch, CC::kPacketSize, 0) > 0; ++i) {}

    if (!transport_->Write(packet)) return Fail("USB write failed");

    const uint8_t cmd0 = packet[2];
    for (int i = 0; i < kMaxReadsPerCommand; ++i) {
        std::vector<uint8_t> buf;
        const int n = transport_->Read(buf, CC::kPacketSize, kReadTimeoutMs);
        if (n < 0) return Fail("USB read failed");
        if (n == 0) return Fail("device did not answer");
        if (CC::IsResponseTo(buf, cmd0)) {
            if (response) *response = std::move(buf);
            return true;
        }
    }
    return Fail("no matching response");
}

bool CommanderCoreXTSession::WriteEndpoint(const uint8_t endpoint[2], const uint8_t dataType[2],
                                           const std::vector<uint8_t>& data) {
    for (const auto& p : CC::BuildWriteSequence(endpoint, dataType, data)) {
        if (!Exchange(p)) return false;
    }
    return true;
}

bool CommanderCoreXTSession::ReadEndpoint(const uint8_t endpoint[2], const uint8_t dataType[2],
                                          std::vector<uint8_t>& payload) {
    const auto seq = CC::BuildReadSequence(endpoint);
    std::vector<uint8_t> response;
    if (!Exchange(seq[0])) return false;
    if (!Exchange(seq[1], &response)) return false;
    if (!Exchange(seq[2])) return false;
    if (!CC::ExtractReadPayload(response, dataType, payload)) {
        return Fail("unexpected data type in response");
    }
    return true;
}

bool CommanderCoreXTSession::Open() {
    if (open_) return true;
    if (safetyTripped_) return Fail("safety stop is active; restart ClosedRGB to retry");

    std::vector<uint8_t> response;
    if (!Exchange(CC::BuildGetFirmware(), &response)) return false;
    firmware_ = CC::ParseFirmware(response);

    // Same start-up as OpenRGB: RGB port layout, then wake (software mode).
    if (!WriteEndpoint(CC::kEndpointFanMode, CC::kDataTypeFanMode,
                       CC::BuildFanModeConfig(externalLeds_ > 0))) {
        return false;
    }
    if (externalLeds_ > 0 &&
        !WriteEndpoint(CC::kEndpointLedAmount, CC::kDataTypeLedAmount,
                       CC::BuildLedAmountConfig(externalLeds_))) {
        return false;
    }
    if (!Exchange(CC::BuildWake())) return false;
    open_ = true;

    if (!EnsureAllFansAtMax()) {
        Close();
        return false;
    }

    // Baseline: which fans are spinning right now.
    if (!Poll()) {
        Close();
        return false;
    }
    spinningAtStart_.assign(rpm_.size(), false);
    for (size_t i = 0; i < rpm_.size(); ++i) {
        const bool isConnected = i < connected_.size() ? connected_[i] : true;
        spinningAtStart_[i] = isConnected && rpm_[i] > 0;
    }

    std::string fans;
    for (size_t i = 0; i < rpm_.size(); ++i) {
        fans += (i ? ", " : "") + std::to_string(rpm_[i]);
    }
    LOG_INFO("Commander Core XT " << firmware_ << " in software mode. Fan RPM: " << fans);
    LogLedCounts();
    return true;
}

void CommanderCoreXTSession::LogLedCounts() {
    // Diagnostic only: which RGB ports report LEDs. Read-only.
    const auto seq = CC::BuildReadSequence(CC::kEndpointLedCount);
    std::vector<uint8_t> response;
    if (!Exchange(seq[0]) || !Exchange(seq[1], &response) || !Exchange(seq[2])) {
        lastError_.clear();  // not needed for lighting; don't report it
        LOG_WARN("Commander Core XT: could not read the RGB port LED counts");
        return;
    }
    std::string text;
    for (int c : CC::ParseLedCounts(response)) text += (text.empty() ? "" : ", ") + std::to_string(c);
    LOG_INFO("Commander Core XT RGB ports, LEDs detected: " << (text.empty() ? "none reported" : text)
             << "; RGB LED port set to " << externalLeds_ << " LEDs");
}

bool CommanderCoreXTSession::EnsureAllFansAtMax() {
    std::vector<uint8_t> modes, pcts;
    if (!ReadEndpoint(CC::kEndpointSpeedMode, CC::kDataTypeSpeedMode, modes)) return false;
    if (!ReadEndpoint(CC::kEndpointFixedPct, CC::kDataTypeFixedPct, pcts)) return false;

    if (CC::AllPortsAtMax(modes, pcts)) {
        fansAtMax_ = true;
        LOG_INFO("Commander Core XT: all fan ports already saved as fixed 100%");
        return true;
    }

    const auto newPcts = CC::BuildAll100Percent(pcts);
    const auto newModes = CC::BuildAllFixedMode(modes);
    if (newPcts.empty() || newModes.empty()) {
        return Fail("could not read the saved fan settings");
    }
    // Percent first: it only takes effect in fixed mode, so the switch to
    // fixed mode lands straight on 100% and never on an old lower value.
    if (!WriteEndpoint(CC::kEndpointFixedPct, CC::kDataTypeFixedPct, newPcts)) return false;
    if (!WriteEndpoint(CC::kEndpointSpeedMode, CC::kDataTypeSpeedMode, newModes)) return false;

    // Verify.
    if (!ReadEndpoint(CC::kEndpointSpeedMode, CC::kDataTypeSpeedMode, modes)) return false;
    if (!ReadEndpoint(CC::kEndpointFixedPct, CC::kDataTypeFixedPct, pcts)) return false;
    if (!CC::AllPortsAtMax(modes, pcts)) {
        return Fail("fans did not confirm fixed 100% after writing it");
    }
    fansAtMax_ = true;
    LOG_INFO("Commander Core XT: all fan ports set to fixed 100% (saved on the device)");
    return true;
}

bool CommanderCoreXTSession::SendColor(Color color) {
    if (!open_) return false;
    lastColor_ = color;
    haveColor_ = true;
    if (!WriteEndpoint(CC::kEndpointRgb, CC::kDataTypeRgb, CC::BuildSolidColorRgb(color, externalLeds_))) {
        Close();
        return false;
    }
    return true;
}

bool CommanderCoreXTSession::Keepalive() {
    if (!open_) return false;
    if (haveColor_) return SendColor(lastColor_);
    if (!Exchange(CC::BuildGetFirmware())) {
        Close();
        return false;
    }
    return true;
}

bool CommanderCoreXTSession::Poll() {
    if (!open_) return false;

    std::vector<uint8_t> payload;
    if (!ReadEndpoint(CC::kEndpointSpeeds, CC::kDataTypeSpeeds, payload)) {
        Close();
        return false;
    }
    rpm_ = CC::ParseSpeeds(payload);

    if (ReadEndpoint(CC::kEndpointConnected, CC::kDataTypeConnected, payload)) {
        connected_ = CC::ParseConnected(payload);
    }
    if (ReadEndpoint(CC::kEndpointTemps, CC::kDataTypeTemps, payload)) {
        tempsC_ = CC::ParseTemps(payload);
    }

    for (size_t i = 0; i < spinningAtStart_.size() && i < rpm_.size(); ++i) {
        if (spinningAtStart_[i] && rpm_[i] == 0) {
            safetyTripped_ = true;
            Fail("fan " + std::to_string(i + 1) +
                 " stopped spinning. Returning control to the device and stopping.");
            Close();
            return false;
        }
    }
    return true;
}

void CommanderCoreXTSession::Close() {
    if (!transport_ || !open_) return;
    open_ = false;
    // Hardware mode: the device runs its own saved lighting and fan settings
    // again. Attempted even after errors; a failure here is only logged.
    if (Exchange(CC::BuildSleep())) {
        LOG_INFO("Commander Core XT returned to hardware mode");
    }
}
