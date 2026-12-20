#pragma once

#include "RGBDevice.h"
#include "controllers/Fusion2Protocol.h"
#include "controllers/HidTransport.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// Gigabyte X870E AORUS PRO X3D ICE, ITE IT5711 RGB Fusion 2 controller
// VID:PID 048D:5711
//
// Lighting only, onboard zones only (I/O cover and chipset accent). Each colour
// is sent both as a static effect and as direct per-LED data, because the
// onboard strips show one or the other depending on the mode another app
// (such as Gigabyte Control Center) left them in. The ARGB and 12 V RGB
// headers are never written, so whatever is plugged into them
// keeps its current lighting. Nothing is saved to the controller's flash.
//
// Nothing is sent unless HardwareOutput::Enabled() (CLI --live, GUI checkbox).
class GigabyteIT5711 : public RGBDevice {
public:
    using TransportFactory = std::function<std::unique_ptr<HidTransport>()>;

    GigabyteIT5711();
    // For tests: skip USB enumeration and use this factory to open the device.
    explicit GigabyteIT5711(TransportFactory factory);
    ~GigabyteIT5711() override;

    std::string GetName() const override { return "X870E AORUS PRO X3D ICE"; }
    std::string GetType() const override { return "Motherboard"; }

    bool Detect() override;
    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }

    struct Status {
        bool live = false;
        std::string firmware;
        std::string productName;
        int colorsSent = 0;
        std::string lastColor;  // hex of the last colour the board accepted
        std::string lastError;
    };
    Status GetStatus() const;

    // Send any pending colour now (normally done by the background thread).
    void Tick();

    static constexpr uint16_t VID = 0x048D;
    static constexpr uint16_t PID = 0x5711;

private:
    bool OpenLocked();
    void CloseLocked();
    bool SendColorLocked(const Color& c);
    void ThreadMain();

    TransportFactory factory_;
    bool connected_ = false;
    bool simulated_ = false;

    mutable std::mutex mutex_;
    std::unique_ptr<HidTransport> transport_;
    Fusion2::ByteOrder onboardOrder_[2];
    Status status_;
    Color pending_;
    bool havePending_ = false;
    bool pendingDirty_ = false;
    std::chrono::steady_clock::time_point lastSend_{};
    std::chrono::steady_clock::time_point lastOpenAttempt_{};

    std::thread thread_;
    std::condition_variable cv_;
    bool stop_ = false;
};
