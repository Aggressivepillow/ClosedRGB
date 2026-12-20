#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Color.h"
#include "controllers/HidTransport.h"

// One open connection to a Commander Core XT. Not thread-safe: the owner
// (CorsairCommanderCoreXT) serializes calls.
//
// Lifecycle: Open() -> SendColor()/Keepalive()/Poll() ... -> Close().
// Close() returns the device to hardware mode, where it runs its own saved
// lighting and fan settings again.
class CommanderCoreXTSession {
public:
    explicit CommanderCoreXTSession(std::unique_ptr<HidTransport> transport, int externalLeds = 0);
    ~CommanderCoreXTSession();

    // Read firmware, set the RGB port layout, enter software mode, make sure
    // every fan port is saved as fixed 100%, and record which fans are
    // spinning. False on any I/O error (session unusable).
    bool Open();

    bool SendColor(Color color);
    bool Keepalive();  // resend the last color so the device stays in software mode

    // Read fan speeds and probe temperatures. Returns false on I/O error or if
    // a fan that was spinning at Open() now reads 0 RPM; check SafetyTripped().
    bool Poll();

    void Close();

    bool IsOpen() const { return open_; }
    bool SafetyTripped() const { return safetyTripped_; }
    const std::string& Firmware() const { return firmware_; }
    const std::vector<int>& FanRpm() const { return rpm_; }
    const std::vector<bool>& FanConnected() const { return connected_; }
    const std::vector<float>& ProbeTempsC() const { return tempsC_; }
    const std::string& LastError() const { return lastError_; }
    bool FansAtMax() const { return fansAtMax_; }

private:
    bool Exchange(const std::vector<uint8_t>& packet, std::vector<uint8_t>* response = nullptr);
    bool WriteEndpoint(const uint8_t endpoint[2], const uint8_t dataType[2],
                       const std::vector<uint8_t>& data);
    bool ReadEndpoint(const uint8_t endpoint[2], const uint8_t dataType[2],
                      std::vector<uint8_t>& payload);
    bool Fail(const std::string& message);
    void LogLedCounts();
    bool EnsureAllFansAtMax();

    std::unique_ptr<HidTransport> transport_;
    int externalLeds_;
    bool open_ = false;
    bool safetyTripped_ = false;
    bool haveColor_ = false;
    bool fansAtMax_ = false;
    Color lastColor_;
    std::string firmware_;
    std::string lastError_;
    std::vector<int> rpm_;
    std::vector<bool> connected_;
    std::vector<bool> spinningAtStart_;
    std::vector<float> tempsC_;
};
