#pragma once

#include "RGBDevice.h"
#include "SystemStats.h"
#include "ScreenLayout.h"
#include "controllers/HidTransport.h"
#include "controllers/RyujinIIProtocol.h"
#include "sensors/HostSensors.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// ASUS ROG Ryujin II / Ryujin III family LCD (owner's: Ryujin III WB 0B05:1B51).
//
// Hardware: the screen's built-in hardware-monitor (text) mode. Off unless
// the settings file ryujin-lcd.txt says "text" (another program, e.g.
// AIDA64, may own the screen). Then, while HardwareOutput::Enabled(), a
// background thread sends CPU / GPU temperature (HostSensors) and the
// cooler's own readings every 2 s as 3 (III) or 4 (II) text lines; the
// firmware draws them in its dark theme. Only the commands RyujinII::
// AllowedFrame() permits are sent: never pump/fan duty, display power,
// media/flash or firmware commands. Pump and fans stay with Armoury Crate.
//
// The preview (UpdateScreen / GetLastFrame) is a software rendering for the
// GUI and is not sent to the cooler.
class RyujinLCDController : public RGBDevice {
public:
    using TransportFactory = std::function<std::unique_ptr<HidTransport>()>;

    RyujinLCDController();
    // For tests: skip USB enumeration and use this factory.
    explicit RyujinLCDController(TransportFactory factory, RyujinII::Gen gen = RyujinII::Gen::II);
    ~RyujinLCDController() override;

    bool Detect() override;
    bool IsSimulated() const override { return simulated_; }

    struct HwStatus {
        bool live = false;  // text mode set and lines accepted
        HostReadings host;  // last PC temperatures
        std::string model;
        std::string firmware;
        // Raw replies read when the device was opened (diagnostics).
        std::string rawFirmware, rawSupport, rawCooler;
        RyujinII::Cooler cooler;
        bool haveCooler = false;
        int updates = 0;
        std::vector<RyujinII::Line> lines;  // last lines sent
        std::string lastError;
    };
    HwStatus GetHwStatus() const;

    // One pass of the hardware thread (tests call it directly).
    void Tick();

    // Lines shown for the given readings (pure; tested). III (and the WB,
    // which has no pump or liquid sensor): CPU, GPU, Fan. II: CPU, GPU,
    // Liquid, Pump.
    static std::vector<RyujinII::Line> BuildLines(RyujinII::Gen gen, const RyujinII::Cooler& cooler, bool haveCooler,
                                                  const HostReadings& host);

    // Text mode on/off (default: the settings file; on in the test constructor).
    void SetTextOutput(bool on);
    static bool TextOutputConfigured();  // ryujin-lcd.txt first line == "text"
    void SetHostSensors(std::shared_ptr<HostSensors> sensors);

    static constexpr std::chrono::milliseconds kUpdate{2000};
    static constexpr std::chrono::milliseconds kReopen{5000};

    std::string GetName() const override { return "ASUS Ryujin LCD"; }
    std::string GetType() const override { return "Display"; }

    void SetColor(uint8_t r, uint8_t g, uint8_t b) override;
    void SetMode(const std::string& mode) override;

    void UpdateScreen();
    const std::vector<uint8_t>& GetLastFrame() const { return lastFrame_; }

    void SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider);
    void SetLayout(ScreenLayout layout);
    ScreenLayout GetLayout() const { return currentLayout_; }
    void SetCustomText(const std::string& text);
    void SetSelectedMetrics(const std::set<Metric>& metrics);
    const std::set<Metric>& GetSelectedMetrics() const { return selectedMetrics_; }
    void SetStyle(const ScreenStyle& style);
    ScreenStyle GetStyle() const { return style_; }

private:
    bool OpenLocked();
    void CloseLocked(const std::string& error);
    bool SendLocked(const std::vector<uint8_t>& frame);
    bool RequestLocked(uint8_t cmd, std::vector<uint8_t>& reply);
    void PublishLocked();
    void ThreadMain();

    TransportFactory factory_;
    bool simulated_ = true;
    RyujinII::Gen gen_ = RyujinII::Gen::II;
    std::string modelName_;

    mutable std::mutex ioMutex_;
    std::unique_ptr<HidTransport> transport_;
    bool textModeSet_ = false;
    bool textOutput_ = true;
    std::shared_ptr<HostSensors> hostSensors_;
    HwStatus hw_;  // working copy, under ioMutex_
    std::chrono::steady_clock::time_point lastUpdate_{};
    std::chrono::steady_clock::time_point lastOpenAttempt_{};
    mutable std::mutex stateMutex_;
    HwStatus published_;  // under stateMutex_

    std::thread thread_;
    std::mutex threadMutex_;
    std::condition_variable cv_;
    bool stop_ = false;

    std::shared_ptr<SystemStatsProvider> statsProvider_;
    std::vector<uint8_t> lastFrame_;
    ScreenLayout currentLayout_ = ScreenLayout::Stats;
    std::string customText_;
    std::set<Metric> selectedMetrics_;
    ScreenStyle style_;
};
