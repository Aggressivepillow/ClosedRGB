#pragma once

#include "Color.h"
#include "smbus/EneController.h"
#include "smbus/SmbusBus.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Live RAM lighting for the ENE chips on the RAM SMBus, shared by the four
// ENE_DRAM devices (one per stick).
//
// - Create() only reads (the ENE signature check at 0x70-0x73). Nothing is
//   written until HardwareOutput::Enabled(); then each stick is read once
//   (version, LED count), switched to direct mode and given its colours.
// - Writes go through EneBus, so only verified ENE chips in 0x70-0x73 can be
//   written, never the SPD hub. Nothing is saved on the sticks.
// - A background thread sends at most 4 frames a second, only when colours
//   change, plus a refresh every few seconds (in case another program or a
//   sleep/resume reset the sticks).
// - When output is turned off, or this object is destroyed, the sticks are
//   handed back to their own effect.
class RamLighting {
public:
    static constexpr uint8_t kFirstAddress = 0x70;
    static constexpr uint8_t kLastAddress = 0x73;
    static constexpr std::chrono::milliseconds kFrame{250};
    static constexpr std::chrono::seconds kRefresh{5};
    static constexpr std::chrono::seconds kRetry{2};

    // Scans 0x70-0x73 (read-only) and keeps the bus. Returns nullptr, with a
    // reason in `info`, if no ENE chip is found. startThread=false is for
    // tests, which call Tick() themselves.
    static std::shared_ptr<RamLighting> Create(std::unique_ptr<SmbusWriteBus> bus, std::string& info,
                                               bool startThread = true);
    ~RamLighting();

    RamLighting(const RamLighting&) = delete;
    RamLighting& operator=(const RamLighting&) = delete;

    // Verified ENE addresses, ascending.
    std::vector<uint8_t> Addresses() const;
    bool Has(uint8_t address) const;

    // Colours for one stick: LED i gets colors[i % size]. Never blocks on the bus.
    void SetColors(uint8_t address, const std::vector<Color>& colors);

    struct Status {
        bool live = false;  // in direct mode, showing our colours
        std::string version;
        int leds = 0;
        int framesSent = 0;
        std::string lastError;
    };
    Status GetStatus(uint8_t address) const;

    // One pass: send what is due (normally done by the thread).
    void Tick();

private:
    struct Stick {
        uint8_t address = 0;
        std::unique_ptr<EneController> ctrl;
        // Under stateMutex_:
        std::vector<Color> pending;
        Status published;
        // Under ioMutex_:
        bool initTried = false;
        bool supported = false;
        bool direct = false;
        std::vector<Color> sent;
        Status status;
        std::chrono::steady_clock::time_point lastSend{};
        std::chrono::steady_clock::time_point retryAt{};
    };

    RamLighting(std::unique_ptr<SmbusWriteBus> bus, const std::vector<uint8_t>& verified);
    Stick* Find(uint8_t address);
    const Stick* Find(uint8_t address) const;
    void TickStick(Stick& s, bool live, std::chrono::steady_clock::time_point now);
    void Publish(Stick& s);
    void ThreadMain();

    std::unique_ptr<SmbusWriteBus> bus_;
    std::unique_ptr<EneBus> ene_;
    std::vector<Stick> sticks_;

    std::mutex ioMutex_;
    mutable std::mutex stateMutex_;

    std::thread thread_;
    std::mutex threadMutex_;
    std::condition_variable cv_;
    bool stop_ = false;
};

// Windows: opens the RAM SMBus through PawnIO when running as Administrator
// and returns the shared RAM lighting, or nullptr (with a reason logged) so
// the RAM shows as simulated. Elsewhere always nullptr.
std::shared_ptr<RamLighting> OpenRamLighting();
