// Gigabyte IT5711 (RGB Fusion 2 USB) lighting.
// Protocol ported from OpenRGB's GigabyteRGBFusion2USBController,
// SPDX-License-Identifier: GPL-2.0-or-later.

#include "controllers/GigabyteIT5711.h"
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
    // mode, as OpenRGB does. Neither changes any colour by itself. Unlike
    // OpenRGB there is no reset of all zones: the headers are left alone.
    if (info.supportFlags & Fusion2::kSupportsLampArray) {
        t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdLampArray, 0));
    }
    t->SendFeature(Fusion2::BuildCommand(Fusion2::kCmdBeat, 0));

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
    effectSent_ = false;
}

bool GigabyteIT5711::EffectDueLocked(const Color& first) const {
    if (!effectSent_) return true;
    return first != lastEffectColor_ && Clock::now() - lastEffectSend_ >= kEffectInterval;
}

bool GigabyteIT5711::SendLocked(const std::vector<Color>& pattern) {
    const auto& zones = Fusion2::LightingZones();
    const Color& first = pattern.front();
    if (EffectDueLocked(first)) {
        for (const auto& z : zones) {
            if (!transport_->SendFeature(Fusion2::BuildStaticEffect(z.ledIndex, first))) return false;
        }
        if (!transport_->SendFeature(Fusion2::BuildApply(Fusion2::ZoneMask(zones)))) return false;
        effectSent_ = true;
        lastEffectColor_ = first;
        lastEffectSend_ = Clock::now();
    }

    // Same colours as direct per-LED data, for strips left in direct mode.
    for (const auto& z : zones) {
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
    if (!HardwareOutput::Enabled()) {
        if (transport_) {
            CloseLocked();
            PublishLocked();
        }
        return;
    }
    if (Clock::now() - lastSend_ < kMinSendInterval) return;

    std::vector<Color> c;
    {
        std::lock_guard<std::mutex> state(stateMutex_);
        if (!havePending_ || pending_.empty()) return;
        c = pending_;
        // Nothing new, unless a throttled effect colour is still to send.
        if (!pendingDirty_ && !(transport_ && EffectDueLocked(c.front()))) return;
    }
    if (!OpenLocked()) {
        PublishLocked();
        return;
    }

    lastSend_ = Clock::now();
    if (SendLocked(c)) {
        {
            std::lock_guard<std::mutex> state(stateMutex_);
            if (pending_ == c) pendingDirty_ = false;  // a newer colour stays pending
        }
        status_.colorsSent += 1;
        status_.lastColor.clear();
        for (const auto& col : c) status_.lastColor += (status_.lastColor.empty() ? "" : " ") + col.ToHex();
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
    if (!HardwareOutput::Enabled() || simulated_) {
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
