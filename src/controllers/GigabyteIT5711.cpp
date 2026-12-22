// Gigabyte IT5711 (RGB Fusion 2 USB) lighting.
// Protocol ported from OpenRGB's GigabyteRGBFusion2USBController,
// SPDX-License-Identifier: GPL-2.0-or-later.

#include "controllers/GigabyteIT5711.h"

#include <chrono>
#include <thread>
#include "controllers/HidProbe.h"
#include "HardwareOutput.h"
#include "Logger.h"

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

namespace {
constexpr auto kMinSendInterval = 33ms;  // ~30 updates per second at most
constexpr auto kReopenDelay = 5s;        // after a failed open
constexpr auto kTickInterval = 50ms;
constexpr auto kEffectInterval = 1s;     // effect packets at most this often

}

GigabyteIT5711::GigabyteIT5711() = default;

GigabyteIT5711::GigabyteIT5711(TransportFactory factory) : factory_(std::move(factory)) {}

GigabyteIT5711::~GigabyteIT5711() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    CloseLocked();
}

bool GigabyteIT5711::Detect() {
    if (factory_) {
        connected_ = true;
        simulated_ = false;
    } else {
        switch (ProbeHid(VID, PID)) {
            case HidPresence::Found: {
                const auto ifaces = ListHidInterfaces(VID, PID);
                const int pick = Fusion2::ChooseInterface(ifaces);
                if (pick < 0) {
                    LOG_WARN("Gigabyte IT5711 found, but not its lighting interface. Interfaces: "
                             << Fusion2::DescribeInterfaces(ifaces));
                    connected_ = false;
                    return false;
                }
                const std::string path = ifaces[pick].path;
                LOG_INFO("Gigabyte IT5711 lighting interface: "
                         << Fusion2::DescribeInterfaces({ifaces[pick]}));
                factory_ = [path] { return OpenHidTransport(path); };
                connected_ = true;
                simulated_ = false;
                LOG_INFO("Gigabyte IT5711 found (048D:5711). Nothing is sent until hardware "
                         "output is on.");
                break;
            }
            case HidPresence::NotFound:
                connected_ = false;
                LOG_INFO("Gigabyte IT5711 not found");
                return false;
            case HidPresence::Unavailable:
            default:
                connected_ = true;
                simulated_ = true;
                LOG_WARN("Gigabyte IT5711: built without hidapi, using a simulated device");
                return true;
        }
    }
    if (!thread_.joinable()) {
        thread_ = std::thread(&GigabyteIT5711::ThreadMain, this);
    }
    return true;
}

bool GigabyteIT5711::OpenLocked() {
    if (transport_) return true;
    if (!factory_) return false;
    const auto now = Clock::now();
    if (lastOpenAttempt_ != Clock::time_point{} && now - lastOpenAttempt_ < kReopenDelay) return false;
    lastOpenAttempt_ = now;

    auto t = factory_();
    if (!t) {
        status_.lastError = "could not open the device (is another RGB app using it?)";
        LOG_ERROR("Gigabyte IT5711: " << status_.lastError);
        return false;
    }

    // Read the controller info, as RGB Fusion and OpenRGB do first.
    std::vector<uint8_t> reply;
    Fusion2::Info info;
    if (!t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdGetInfo)) ||
        t->GetFeature(Fusion2::kReportId, reply, Fusion2::kPacketSize) <
            static_cast<int>(Fusion2::kPacketSize) ||
        !Fusion2::ParseInfo(reply, info)) {
        status_.lastError = "the controller did not answer the info request";
        LOG_ERROR("Gigabyte IT5711: " << status_.lastError);
        return false;
    }

    // R/G/B order of each strip (optional; defaults to R, G, B).
    for (auto& o : order_) o = Fusion2::ByteOrder{};
    Fusion2::ParseInfoCalibration(reply, order_);
    std::vector<uint8_t> cal;
    if (t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdGetCalibration)) &&
        t->GetFeature(Fusion2::kReportId, cal, Fusion2::kPacketSize) >= 20) {
        Fusion2::ParseExtraCalibration(cal, order_);
    }

    // Take the lights back from Windows Dynamic Lighting and the audio-sync
    // mode, as OpenRGB does. Neither changes any colour by itself.
    if (info.supportFlags & Fusion2::kSupportsLampArray) {
        t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdLampArray, 0));
    }
    t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdBeat, 0));

    // Clear every stored effect except LED_C's, as OpenRGB does on start. A
    // cold boot can bring back a whole-board rainbow wave (idx 2) that
    // overrides the header colours; the static effects ClosedRGB writes next
    // cannot replace it. Live state only, nothing is saved.
    for (const auto& p : Fusion2::BuildZoneResets()) t->SendFeature(p);
    t->SendFeature(Fusion2::BuildApply(Fusion2::kResetApplyMask));

    // Switch the addressable strips to direct (per-LED) mode, as OpenRGB does
    // before every direct write. After a cold boot with no Gigabyte software
    // the strips run their built-in rainbow and ignore direct colours. This
    // only changes the live mode (nothing is saved to flash) and does not
    // touch the 12 V LED_C header, which is not an addressable strip.
    t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdStripMode, Fusion2::kDirectModeAllStrips));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    transport_ = std::move(t);
    status_.live = true;
    status_.firmware = info.firmware;
    status_.productName = info.productName;
    status_.lastError.clear();
    LOG_INFO("Gigabyte IT5711 " << info.productName << " firmware " << info.firmware
                                << " ready (headers, I/O cover, chipset)");
    return true;
}

void GigabyteIT5711::CloseLocked() {
    // The board keeps showing the last colour; nothing needs restoring.
    transport_.reset();
    status_.live = false;
    effectSent_[0] = effectSent_[1] = false;
    // Another program may change the lights meanwhile: send the wanted colours
    // again after reopening, even if they are the same as before.
    resend_ = true;
}

namespace {
// Headers have LED indexes 5-7; the onboard strips 9 and 10.
int GroupOf(const Fusion2::Zone& z) { return z.ledIndex < 8 ? 0 : 1; }
}  // namespace

bool GigabyteIT5711::EffectDueLocked(int group, const Color& first) const {
    if (!effectSent_[group]) return true;
    return first != lastEffectColor_[group] && Clock::now() - lastEffectSend_[group] >= kEffectInterval;
}

bool GigabyteIT5711::SendLocked(const std::vector<Color>& headers, const std::vector<Color>& onboard) {
    const auto& zones = Fusion2::LightingZones();
    const std::vector<Color>* patterns[2] = {&headers, &onboard};

    std::vector<Fusion2::Zone> applied;
    bool sentEffect[2] = {false, false};
    for (int g = 0; g < 2; ++g) {
        if (patterns[g]->empty() || !EffectDueLocked(g, patterns[g]->front())) continue;
        for (const auto& z : zones) {
            if (GroupOf(z) != g) continue;
            if (!transport_->SendFeature(Fusion2::BuildStaticEffect(z.ledIndex, patterns[g]->front()))) return false;
            applied.push_back(z);
        }
        sentEffect[g] = true;
    }
    if (!applied.empty()) {
        if (!transport_->SendFeature(Fusion2::BuildApply(Fusion2::ZoneMask(applied)))) return false;
        for (int g = 0; g < 2; ++g) {
            if (!sentEffect[g]) continue;
            effectSent_[g] = true;
            lastEffectColor_[g] = patterns[g]->front();
            lastEffectSend_[g] = Clock::now();
        }
    }

    // Same colours as direct per-LED data, for strips left in direct mode.
    for (const auto& z : zones) {
        const auto& pattern = *patterns[GroupOf(z)];
        if (pattern.empty()) continue;
        const auto& order = order_[z.calSlot >= 0 && z.calSlot < 6 ? z.calSlot : 0];
        for (const auto& p : Fusion2::BuildDirectPattern(z.directHeader, pattern, z.directLeds, order)) {
            if (!transport_->SendFeature(p)) return false;
        }
    }
    return true;
}

void GigabyteIT5711::Tick() {
    // mutex_ serialises device I/O; stateMutex_ guards only the pending colour
    // and the published status, so SetColor/GetStatus never wait for USB.
    std::lock_guard<std::mutex> lock(mutex_);
    if (!connected_ || simulated_) return;
    if (!HardwareOutput::LightingEnabled()) {
        if (transport_) {
            CloseLocked();
            PublishLocked();
        }
        return;
    }
    if (Clock::now() - lastSend_ < kMinSendInterval) return;

    std::vector<Color> c;  // headers
    bool headersDirty = false;
    {
        std::lock_guard<std::mutex> state(stateMutex_);
        if (havePending_) c = pending_;
        headersDirty = pendingDirty_;
    }
    std::vector<Color> o;  // onboard; empty = same as the headers
    bool onboardDirty = false;
    {
        std::lock_guard<std::mutex> lk(onboard_->mutex);
        o = onboard_->pending;
        onboardDirty = onboard_->dirty;
    }
    const bool onboardOwn = !o.empty();
    if (!onboardOwn) {
        o = c;
        onboardDirty = headersDirty;
    }
    if (c.empty() && o.empty()) return;
    // Nothing new, unless a throttled effect colour is still to send.
    const bool effectDue = transport_ && ((!c.empty() && EffectDueLocked(0, c.front())) ||
                                          (!o.empty() && EffectDueLocked(1, o.front())));
    if (!headersDirty && !onboardDirty && !effectDue && !resend_) return;
    if (!OpenLocked()) {
        PublishLocked();
        return;
    }

    lastSend_ = Clock::now();
    if (SendLocked(c, o)) {
        resend_ = false;
        {
            std::lock_guard<std::mutex> state(stateMutex_);
            if (pending_ == c) pendingDirty_ = false;  // a newer colour stays pending
        }
        if (onboardOwn) {
            std::lock_guard<std::mutex> lk(onboard_->mutex);
            if (onboard_->pending == o) onboard_->dirty = false;
        }
        status_.colorsSent += 1;
        status_.lastColor.clear();
        for (const auto& col : (c.empty() ? o : c)) status_.lastColor += (status_.lastColor.empty() ? "" : " ") + col.ToHex();
    } else {
        status_.lastError = "write to the controller failed";
        LOG_ERROR("Gigabyte IT5711: " << status_.lastError << "; will reconnect");
        CloseLocked();  // the colour stays pending, so it is retried after reopening
    }
    PublishLocked();
}

void GigabyteIT5711::PublishLocked() {
    std::lock_guard<std::mutex> state(stateMutex_);
    published_ = status_;
}

void GigabyteIT5711::ThreadMain() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_) {
        cv_.wait_for(lock, kTickInterval, [this] { return stop_; });
        if (stop_) break;
        lock.unlock();
        Tick();
        lock.lock();
    }
}

void GigabyteIT5711::SetColor(uint8_t r, uint8_t g, uint8_t b) {
    SetPattern({Color(r, g, b)});
}

void GigabyteIT5711::SetPattern(const std::vector<Color>& colors) {
    if (!connected_ || colors.empty()) return;
    {
        std::lock_guard<std::mutex> state(stateMutex_);
        if (havePending_ && pending_ == colors) return;
        pending_ = colors;
        havePending_ = true;
        pendingDirty_ = true;
    }
    if (!HardwareOutput::LightingEnabled() || simulated_) {
        LOG_DEBUG("IT5711 (dry run) " << colors.size() << " colour(s), first " << colors[0].ToHex());
    }
    // Sent by the background thread: one colour is ~35 USB reports (headers
    // and onboard strips, both formats), too slow for the caller's frame loop.
    cv_.notify_all();
}

void GigabyteIT5711::SetMode(const std::string& mode) {
    LOG_DEBUG("IT5711 set mode: " << mode << " (only Direct is supported)");
}

void GigabyteIT5711::SetEffect(const Effect& effect) {
    LOG_DEBUG("IT5711 set effect: " << effect.name << " (effects run in software)");
}

GigabyteIT5711::Status GigabyteIT5711::GetStatus() const {
    std::lock_guard<std::mutex> state(stateMutex_);
    return published_;
}

void GigabyteIT5711Onboard::SetPattern(const std::vector<Color>& colors) {
    if (colors.empty()) return;
    std::lock_guard<std::mutex> lk(sink_->mutex);
    if (sink_->pending == colors) return;
    sink_->pending = colors;
    sink_->dirty = true;
}
