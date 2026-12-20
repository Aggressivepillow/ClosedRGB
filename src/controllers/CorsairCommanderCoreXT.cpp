#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/CommanderCoreXTProtocol.h"
#include "controllers/HidProbe.h"
#include "HardwareOutput.h"
#include "Logger.h"

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

namespace {
constexpr auto kMinSendInterval = 33ms;   // ~30 updates per second at most
constexpr auto kKeepaliveInterval = 3s;   // device leaves software mode if idle
constexpr auto kPollInterval = 5s;        // fan speed / temperature check
constexpr auto kReopenDelay = 5s;         // after a failed open
constexpr auto kTickInterval = 100ms;  // smooth enough for slow fades
}

CorsairCommanderCoreXT::CorsairCommanderCoreXT() = default;

CorsairCommanderCoreXT::CorsairCommanderCoreXT(TransportFactory factory)
    : factory_(std::move(factory)) {}

CorsairCommanderCoreXT::~CorsairCommanderCoreXT() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    CloseSessionLocked();
}

bool CorsairCommanderCoreXT::Detect() {
    if (factory_) {
        // Test mode: device "present", opened through the injected factory.
        connected_ = true;
        simulated_ = false;
    } else {
        switch (ProbeHid(VID, PID)) {
            case HidPresence::Found: {
                const std::string path = FindHidPath(VID, PID, CommanderCoreXT::kInterface,
                                                     CommanderCoreXT::kUsagePage,
                                                     CommanderCoreXT::kUsage);
                if (path.empty()) {
                    LOG_WARN("Corsair Commander Core XT found, but not its control interface");
                    connected_ = false;
                    return false;
                }
                factory_ = [path] { return OpenHidTransport(path); };
                connected_ = true;
                simulated_ = false;
                LOG_INFO("Corsair Commander Core XT found (1B1C:0C2A). Nothing is sent until "
                         "hardware output is on.");
                break;
            }
            case HidPresence::NotFound:
                connected_ = false;
                LOG_INFO("Corsair Commander Core XT not found");
                return false;
            case HidPresence::Unavailable:
            default:
                connected_ = true;
                simulated_ = true;
                LOG_WARN("Corsair Commander Core XT: built without hidapi, using a simulated device");
                return true;
        }
    }

    if (!thread_.joinable()) {
        thread_ = std::thread(&CorsairCommanderCoreXT::ThreadMain, this);
    }
    return true;
}

void CorsairCommanderCoreXT::EnsureSessionLocked() {
    if (session_ && session_->IsOpen()) return;
    if (safetyTripped_ || !factory_) return;

    const auto now = Clock::now();
    if (lastOpenAttempt_ != Clock::time_point{} && now - lastOpenAttempt_ < kReopenDelay) return;
    lastOpenAttempt_ = now;

    session_.reset();
    auto transport = factory_();
    if (!transport) {
        status_.lastError = "could not open the device (is another RGB app using it?)";
        LOG_ERROR("Commander Core XT: " << status_.lastError);
        return;
    }
    // RGB LED port on, so lights chained there (the pump) get the colour too.
    auto session = std::make_unique<CommanderCoreXTSession>(std::move(transport),
                                                            CommanderCoreXT::kDefaultExternalLeds);
    if (!session->Open()) {
        safetyTripped_ = session->SafetyTripped();
        status_.lastError = session->LastError();
        return;
    }
    session_ = std::move(session);
    lastPoll_ = Clock::now();
    pendingDirty_ = havePending_;
    SnapshotLocked();
}

void CorsairCommanderCoreXT::CloseSessionLocked() {
    if (session_) {
        session_->Close();
        session_.reset();
    }
    status_.live = false;
}

void CorsairCommanderCoreXT::SnapshotLocked() {
    status_.live = session_ && session_->IsOpen();
    status_.safetyTripped = safetyTripped_;
    if (session_) {
        status_.firmware = session_->Firmware();
        status_.fanRpm = session_->FanRpm();
        status_.fanConnected = session_->FanConnected();
        status_.probeTempsC = session_->ProbeTempsC();
        status_.fansAtMax = session_->FansAtMax();
        if (!session_->LastError().empty()) status_.lastError = session_->LastError();
    }
}

void CorsairCommanderCoreXT::Tick() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!connected_ || simulated_) return;

    if (!HardwareOutput::LightingEnabled()) {
        if (session_) CloseSessionLocked();
        return;
    }
    if (!havePending_ && !session_) return;  // nothing to show yet

    EnsureSessionLocked();
    if (!session_ || !session_->IsOpen()) {
        SnapshotLocked();
        return;
    }

    const auto now = Clock::now();
    bool ok = true;
    if (pendingDirty_ && now - lastSend_ >= kMinSendInterval) {
        ok = session_->SendColor(pending_);
        pendingDirty_ = false;
        lastSend_ = now;
    } else if (now - lastSend_ >= kKeepaliveInterval) {
        ok = session_->Keepalive();
        lastSend_ = now;
    }
    if (ok && now - lastPoll_ >= kPollInterval) {
        ok = session_->Poll();
        lastPoll_ = now;
    }
    if (!ok && session_->SafetyTripped()) {
        safetyTripped_ = true;
    }
    SnapshotLocked();
    if (!ok) session_.reset();
}

void CorsairCommanderCoreXT::ThreadMain() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_) {
        cv_.wait_for(lock, kTickInterval, [this] { return stop_; });
        if (stop_) break;
        lock.unlock();
        Tick();
        lock.lock();
    }
}

void CorsairCommanderCoreXT::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    if (!connected_) return;
    const Color c(r, g, b);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (havePending_ && pending_ == c) return;
        pending_ = c;
        havePending_ = true;
        pendingDirty_ = true;
    }
    if (!HardwareOutput::LightingEnabled() || simulated_) {
        LOG_DEBUG("Commander Core XT (dry run) color " << c.ToHex());
        return;
    }
    // Send promptly from the caller's thread when allowed; otherwise the
    // background thread picks it up within one tick.
    Tick();
}

void CorsairCommanderCoreXT::SetMode(const std::string& mode) {
    LOG_DEBUG("Commander Core XT set mode: " << mode << " (only Direct is supported)");
}

void CorsairCommanderCoreXT::SetEffect(const Effect& effect) {
    LOG_DEBUG("Commander Core XT set effect: " << effect.name << " (effects run in software)");
}

CorsairCommanderCoreXT::Status CorsairCommanderCoreXT::GetStatus() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}
