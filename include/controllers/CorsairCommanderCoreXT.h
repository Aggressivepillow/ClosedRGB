#pragma once

#include "RGBDevice.h"
#include "controllers/CommanderCoreXTSession.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Corsair Commander Core XT
// VID:PID 1B1C:0C2A, firmware observed v1.4.62
//
// Lighting, plus one speed rule: every fan port (including a pump on a fan
// port) is kept saved as fixed 100%. Nothing lower can be written. While
// ClosedRGB drives the lights the device is in
// "software mode"; a background thread keeps it alive, reads fan speeds and
// probe temperatures, and hands control back to the device (hardware mode)
// if a fan that was spinning stops, or when ClosedRGB exits.
//
// Nothing is sent unless HardwareOutput::Enabled() (CLI --live, GUI checkbox).
class CorsairCommanderCoreXT : public RGBDevice {
public:
    using TransportFactory = std::function<std::unique_ptr<HidTransport>()>;

    CorsairCommanderCoreXT();
    // For tests: skip USB enumeration and use this factory to open the device.
    explicit CorsairCommanderCoreXT(TransportFactory factory);
    ~CorsairCommanderCoreXT() override;

    std::string GetName() const override { return "Corsair Commander Core XT"; }
    std::string GetType() const override { return "Cooler"; }

    bool Detect() override;
    bool IsSimulated() const override { return simulated_; }
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;

    // Readouts from the last poll (empty until hardware output is enabled).
    struct Status {
        bool live = false;
        bool safetyTripped = false;
        bool fansAtMax = false;
        std::string firmware;
        std::vector<int> fanRpm;
        std::vector<bool> fanConnected;
        std::vector<float> probeTempsC;
        std::string lastError;
    };
    Status GetStatus() const;

    // Run one keep-alive/poll step now (normally done by the background thread).
    void Tick();

    static constexpr uint16_t VID = 0x1B1C;
    static constexpr uint16_t PID = 0x0C2A;

private:
    void EnsureSessionLocked();
    void CloseSessionLocked();
    void SnapshotLocked();
    void ThreadMain();

    TransportFactory factory_;
    bool connected_ = false;
    bool simulated_ = false;

    mutable std::mutex mutex_;
    std::unique_ptr<CommanderCoreXTSession> session_;
    Status status_;
    bool safetyTripped_ = false;
    Color pending_;
    bool havePending_ = false;
    bool pendingDirty_ = false;
    std::chrono::steady_clock::time_point lastSend_{};
    std::chrono::steady_clock::time_point lastPoll_{};
    std::chrono::steady_clock::time_point lastOpenAttempt_{};

    std::thread thread_;
    std::condition_variable cv_;
    bool stop_ = false;
};
