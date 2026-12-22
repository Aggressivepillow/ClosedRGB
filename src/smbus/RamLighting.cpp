#include "smbus/RamLighting.h"

#include "HardwareOutput.h"
#include "Logger.h"
#include "Platform.h"
#include "smbus/RamScan.h"

#include <set>
#include <sstream>

namespace {
std::string Hex(uint8_t a) {
    std::ostringstream os;
    os << "0x" << std::hex << int(a);
    return os.str();
}
}  // namespace

std::shared_ptr<RamLighting> RamLighting::Create(std::unique_ptr<SmbusWriteBus> bus, std::string& info,
                                                 bool startThread) {
    if (!bus) {
        info = "no SMBus";
        return nullptr;
    }
    std::vector<uint8_t> range;
    for (int a = kFirstAddress; a <= kLastAddress; ++a) range.push_back(static_cast<uint8_t>(a));
    std::vector<uint8_t> verified;
    for (const auto& e : RamScan::Scan(*bus, range)) {
        if (e.eneSignature) verified.push_back(e.address);
    }
    if (verified.empty()) {
        info = "no ENE RAM lighting chip at 0x70-0x73";
        return nullptr;
    }
    std::shared_ptr<RamLighting> ram(new RamLighting(std::move(bus), verified));
    std::ostringstream os;
    os << "ENE RAM lighting chips at";
    for (uint8_t a : verified) os << " " << Hex(a);
    info = os.str();
    if (startThread) ram->thread_ = std::thread(&RamLighting::ThreadMain, ram.get());
    return ram;
}

RamLighting::RamLighting(std::unique_ptr<SmbusWriteBus> bus, const std::vector<uint8_t>& verified)
    : bus_(std::move(bus)) {
    ene_ = std::make_unique<EneBus>(*bus_, std::set<uint8_t>(verified.begin(), verified.end()));
    for (uint8_t a : verified) {
        if (!ene_->Allowed(a)) continue;  // EneBus re-checks the approved range
        Stick s;
        s.address = a;
        s.ctrl = std::make_unique<EneController>(*ene_, a);
        sticks_.push_back(std::move(s));
    }
}

RamLighting::~RamLighting() {
    {
        std::lock_guard<std::mutex> lk(threadMutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();

    // Hand the sticks back to their own effect (nothing was saved on them).
    std::lock_guard<std::mutex> io(ioMutex_);
    for (auto& s : sticks_) {
        if (s.direct) s.ctrl->SetDirect(false);
        s.direct = false;
    }
}

std::vector<uint8_t> RamLighting::Addresses() const {
    std::vector<uint8_t> out;
    for (const auto& s : sticks_) out.push_back(s.address);
    return out;
}

bool RamLighting::Has(uint8_t address) const { return Find(address) != nullptr; }

RamLighting::Stick* RamLighting::Find(uint8_t address) {
    for (auto& s : sticks_)
        if (s.address == address) return &s;
    return nullptr;
}

const RamLighting::Stick* RamLighting::Find(uint8_t address) const {
    for (const auto& s : sticks_)
        if (s.address == address) return &s;
    return nullptr;
}

void RamLighting::SetColors(uint8_t address, const std::vector<Color>& colors) {
    Stick* s = Find(address);
    if (!s || colors.empty()) return;
    std::lock_guard<std::mutex> lk(stateMutex_);
    s->pending = colors;
}

RamLighting::Status RamLighting::GetStatus(uint8_t address) const {
    const Stick* s = Find(address);
    if (!s) return {};
    std::lock_guard<std::mutex> lk(stateMutex_);
    return s->published;
}

void RamLighting::Publish(Stick& s) {
    std::lock_guard<std::mutex> lk(stateMutex_);
    s.published = s.status;
}

void RamLighting::Tick() {
    std::lock_guard<std::mutex> io(ioMutex_);
    const bool live = HardwareOutput::Enabled();
    const auto now = std::chrono::steady_clock::now();
    for (auto& s : sticks_) TickStick(s, live, now);
}

void RamLighting::TickStick(Stick& s, bool live, std::chrono::steady_clock::time_point now) {
    if (!live) {
        if (s.direct) {
            s.ctrl->SetDirect(false);
            s.direct = false;
            s.sent.clear();
            s.status.live = false;
            Publish(s);
            LOG_INFO("RAM " << Hex(s.address) << ": output off, returned to the stick's own effect");
        }
        return;
    }

    std::vector<Color> pending;
    {
        std::lock_guard<std::mutex> lk(stateMutex_);
        pending = s.pending;
    }
    if (pending.empty()) return;  // nothing asked for yet
    if (now < s.retryAt) return;

    if (!s.initTried) {
        // First write of this run: read the version and LED count. Only
        // versions on EneController's known list are written to.
        s.initTried = true;
        s.supported = s.ctrl->Init();
        s.status.version = s.ctrl->Version();
        s.status.leds = s.ctrl->LedCount();
        if (s.supported) {
            LOG_INFO("RAM " << Hex(s.address) << ": " << s.status.version << ", " << s.status.leds << " LEDs");
        } else {
            const bool first = s.status.lastError.empty();
            s.status.lastError = s.ctrl->Error();
            if (s.ctrl->ReadFailed()) {
                // The bus may just be busy (e.g. right after login): try again.
                s.initTried = false;
                s.retryAt = now + kRetry;
            }
            if (first) LOG_WARN("RAM " << Hex(s.address) << ": not driven: " << s.status.lastError);
        }
        Publish(s);
    }
    if (!s.supported) return;

    const bool refresh = now - s.lastSend >= kRefresh;
    if (s.direct && pending == s.sent && !refresh) return;

    bool ok = true;
    if (!s.direct || refresh) ok = s.ctrl->SetDirect(true);
    ok = ok && s.ctrl->SetColors(pending);
    s.lastSend = now;
    if (ok) {
        s.direct = true;
        s.sent = pending;
        s.status.live = true;
        ++s.status.framesSent;
        if (!s.status.lastError.empty()) LOG_INFO("RAM " << Hex(s.address) << ": writes working again");
        s.status.lastError.clear();
    } else {
        const bool first = s.status.lastError.empty();
        s.direct = false;  // set direct mode again next time
        s.status.live = false;
        s.status.lastError = "SMBus write failed";
        s.retryAt = now + kRetry;
        if (first) LOG_WARN("RAM " << Hex(s.address) << ": SMBus write failed, retrying every few seconds");
    }
    Publish(s);
}

void RamLighting::ThreadMain() {
    std::unique_lock<std::mutex> lk(threadMutex_);
    while (!stop_) {
        cv_.wait_for(lk, kFrame, [this] { return stop_; });
        if (stop_) break;
        lk.unlock();
        Tick();
        lk.lock();
    }
}

std::shared_ptr<RamLighting> OpenRamLighting() {
#ifdef _WIN32
    if (!Platform::IsElevated()) {
        LOG_INFO("RAM lighting needs Administrator rights (PawnIO): RAM shown as simulated.");
        return nullptr;
    }
    std::string error;
    auto bus = OpenPawnIOPiix4Writable(0, error);
    if (!bus) {
        LOG_INFO("RAM lighting unavailable (" << error << "): RAM shown as simulated.");
        return nullptr;
    }
    std::string info;
    auto ram = RamLighting::Create(std::move(bus), info);
    if (!ram) {
        LOG_INFO("RAM lighting: " << info << ". RAM shown as simulated.");
        return nullptr;
    }
    LOG_INFO("RAM lighting: " << info << " (nothing is written until output is on).");
    return ram;
#else
    return nullptr;
#endif
}
