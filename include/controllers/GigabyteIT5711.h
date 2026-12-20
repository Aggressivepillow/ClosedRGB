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
#include <vector>

// Gigabyte X870E AORUS PRO X3D ICE, ITE IT5711 RGB Fusion 2 controller
// VID:PID 048D:5711
//
// Lighting only: the three ARGB headers, the I/O cover and the chipset
// accent, all set to one colour or one repeating per-LED pattern. Each colour is sent both as a static effect
// and as direct per-LED data, because each strip shows one or the other
// depending on the mode another app (such as Gigabyte Control Center) left it
// in; ClosedRGB never switches that mode. The 12 V RGB header is never
// written, and nothing is saved to the controller's flash.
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
    // Per-LED pattern on every addressable strip (headers, onboard strips);
    // the single-colour effect path gets the first colour.
    void SetPattern(const std::vector<Color>& colors) override;
    bool SupportsPattern() const override { return true; }
    void SetMode(const std::string& mode) override;
    void SetEffect(const Effect& effect) override;
    bool IsSimulated() const override { return simulated_; }

    struct Status {
        bool live = false;
        std::string firmware;
        std::string productName;
        int colorsSent = 0;
        std::string lastColor;  // hex of the last colour(s) the board accepted
        std::string lastError;
    };
    Status GetStatus() const;

    // Send any pending colour now (normally done by the background thread,
    // which SetColor wakes).
    void Tick();

    static constexpr uint16_t VID = 0x048D;
    static constexpr uint16_t PID = 0x5711;

private:
    bool OpenLocked();
    void CloseLocked();
    bool SendLocked(const std::vector<Color>& pattern);
    bool EffectDueLocked(const Color& first) const;
    void PublishLocked();
    void ThreadMain();

    TransportFactory factory_;
    bool connected_ = false;
    bool simulated_ = false;

    // mutex_: device I/O and the thread. stateMutex_: pending colour and
    // published_ only, so SetColor and GetStatus never wait on USB.
    mutable std::mutex mutex_;
    std::unique_ptr<HidTransport> transport_;
    Fusion2::ByteOrder order_[6];
    Status status_;     // working copy, under mutex_
    mutable std::mutex stateMutex_;
    Status published_;  // under stateMutex_
    std::vector<Color> pending_;  // one entry = solid colour
    bool havePending_ = false;
    bool pendingDirty_ = false;
    std::chrono::steady_clock::time_point lastSend_{};
    // Effect packets (for strips in effect mode) go out at most once a second
    // so animations only stream direct data; under mutex_.
    bool effectSent_ = false;
    Color lastEffectColor_;
    std::chrono::steady_clock::time_point lastEffectSend_{};
    std::chrono::steady_clock::time_point lastOpenAttempt_{};

    std::thread thread_;
    std::condition_variable cv_;
    bool stop_ = false;
};
