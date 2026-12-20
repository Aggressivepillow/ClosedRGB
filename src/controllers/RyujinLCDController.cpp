#include "controllers/RyujinLCDController.h"
#include "Logger.h"
#include "HardwareOutput.h"

RyujinLCDController::RyujinLCDController() {
    statsProvider_ = std::make_shared<StubSystemStatsProvider>();
    selectedMetrics_ = {
        Metric::CpuTemp, Metric::CpuClock,
        Metric::GpuTemp, Metric::GpuClock,
        Metric::RamUsage, Metric::Fps
    };
    style_.fontScale = 1.0f;
    LOG_INFO("Ryujin II LCD controller created");
}

void RyujinLCDController::SetColor(uint8_t, uint8_t, uint8_t) {
    LOG_DEBUG("Ryujin LCD SetColor (ignored for display)");
}

void RyujinLCDController::SetMode(const std::string& mode) {
    LOG_INFO("Ryujin LCD SetMode '" << mode << "'");
}

void RyujinLCDController::SetStatsProvider(std::shared_ptr<SystemStatsProvider> provider) {
    statsProvider_ = provider;
}

void RyujinLCDController::SetLayout(ScreenLayout layout) {
    currentLayout_ = layout;
    LOG_INFO("Ryujin layout set to " << ScreenLayoutManager::GetName(layout));
}

void RyujinLCDController::SetCustomText(const std::string& text) {
    customText_ = text;
}

void RyujinLCDController::SetSelectedMetrics(const std::set<Metric>& metrics) {
    selectedMetrics_ = metrics;
}

void RyujinLCDController::SetStyle(const ScreenStyle& style) {
    style_ = style;
}

void RyujinLCDController::UpdateScreen() {
    if (!statsProvider_) return;
    auto stats = statsProvider_->GetStats();
    lastFrame_ = ScreenLayoutManager::Render(currentLayout_, stats, customText_, selectedMetrics_, style_);
    LOG_DEBUG("Ryujin LCD frame updated (" << lastFrame_.size() << " bytes)");
    // TODO: push lastFrame_ to the actual device once protocol is known
    // Note: FPS should be game FPS (foreground process), not desktop/second monitor FPS.
}

// ---------------------------------------------------------------------------
// Hardware: Ryujin II built-in hardware-monitor text mode
// ---------------------------------------------------------------------------

RyujinLCDController::RyujinLCDController(TransportFactory factory) : RyujinLCDController() {
    factory_ = std::move(factory);
}

RyujinLCDController::~RyujinLCDController() {
    {
        std::lock_guard<std::mutex> lk(threadMutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    std::lock_guard<std::mutex> io(ioMutex_);
    transport_.reset();
}

bool RyujinLCDController::Detect() {
    if (factory_) {
        simulated_ = false;  // test mode
    } else {
        const std::string path =
            FindHidPath(RyujinII::kVid, RyujinII::kPid, -1, RyujinII::kUsagePage, RyujinII::kUsage);
        if (path.empty()) {
            simulated_ = true;
            LOG_INFO("Ryujin II not found (0B05:1988): LCD preview only");
        } else {
            factory_ = [path] { return OpenHidTransport(path); };
            simulated_ = false;
            LOG_INFO("Ryujin II found (0B05:1988). LCD text is sent only when hardware output is on; "
                     "pump and fans are never touched.");
        }
    }
    // Always registered: the preview works without the cooler.
    if (!simulated_) thread_ = std::thread(&RyujinLCDController::ThreadMain, this);
    return true;
}

RyujinLCDController::HwStatus RyujinLCDController::GetHwStatus() const {
    std::lock_guard<std::mutex> lk(stateMutex_);
    return published_;
}

void RyujinLCDController::PublishLocked() {
    std::lock_guard<std::mutex> lk(stateMutex_);
    published_ = hw_;
}

bool RyujinLCDController::OpenLocked() {
    if (transport_) return true;
    const auto now = std::chrono::steady_clock::now();
    if (lastOpenAttempt_ != std::chrono::steady_clock::time_point{} && now - lastOpenAttempt_ < kReopen)
        return false;
    lastOpenAttempt_ = now;
    if (!factory_) return false;
    transport_ = factory_();
    if (!transport_) {
        hw_.lastError = "could not open the Ryujin II";
        PublishLocked();
        return false;
    }
    textModeSet_ = false;
    std::vector<uint8_t> reply;
    if (RequestLocked(RyujinII::kGetFirmware, reply)) {
        hw_.firmware = RyujinII::ParseFirmware(reply);
        LOG_INFO("Ryujin II firmware " << hw_.firmware);
    }
    return transport_ != nullptr;
}

void RyujinLCDController::CloseLocked(const std::string& error) {
    if (!error.empty() && error != hw_.lastError) LOG_WARN("Ryujin II: " << error);
    transport_.reset();
    textModeSet_ = false;
    hw_.live = false;
    hw_.lastError = error;
    PublishLocked();
}

bool RyujinLCDController::SendLocked(const std::vector<uint8_t>& frame) {
    if (!RyujinII::AllowedFrame(frame)) {
        LOG_ERROR("Ryujin II: refused to send command 0x" << std::hex << int(frame.size() > 1 ? frame[1] : 0));
        return false;
    }
    return transport_ && transport_->Write(frame);
}

bool RyujinLCDController::RequestLocked(uint8_t cmd, std::vector<uint8_t>& reply) {
    if (!SendLocked(RyujinII::BuildRead(cmd))) return false;
    // Armoury Crate may share the device: skip replies to its requests.
    for (int i = 0; i < 8; ++i) {
        const int n = transport_->Read(reply, RyujinII::kReportSize, 250);
        if (n < 0) return false;
        if (n == 0) break;
        if (RyujinII::IsResponse(reply, cmd)) return true;
    }
    reply.clear();
    return true;  // no answer is not a transport error
}

std::vector<RyujinII::Line> RyujinLCDController::BuildLines(const RyujinII::Cooler& c, bool have) {
    using namespace RyujinII;
    const std::string na = "N/A";
    return {
        {"Liquid", have ? FormatTemp(c.liquidC) : na + kUnitCelsius},
        {"Pump", have ? FormatRpm(c.pumpRpm) : na + kUnitRpm},
        {"Pump Fan", have ? FormatRpm(c.pumpFanRpm) : na + kUnitRpm},
    };
}

void RyujinLCDController::Tick() {
    std::lock_guard<std::mutex> io(ioMutex_);
    if (!HardwareOutput::Enabled()) {
        // Stop sending; the screen keeps its last text until another program
        // (Armoury Crate) changes it.
        if (transport_) CloseLocked("");
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (textModeSet_ && now - lastUpdate_ < kUpdate) return;
    if (!OpenLocked()) return;
    lastUpdate_ = now;

    std::vector<uint8_t> reply;
    if (!RequestLocked(RyujinII::kGetCooler, reply)) {
        CloseLocked("read failed");
        return;
    }
    RyujinII::Cooler cooler;
    if (RyujinII::ParseCooler(reply, cooler)) {
        hw_.cooler = cooler;
        hw_.haveCooler = true;
    }
    const auto lines = BuildLines(hw_.cooler, hw_.haveCooler);

    // Armoury Crate's order: lines, layout, then hardware-monitor mode. After
    // that only the lines are refreshed.
    bool ok = true;
    for (size_t i = 0; i < lines.size() && ok; ++i)
        ok = SendLocked(RyujinII::BuildLine(static_cast<int>(i), lines[i]));
    if (ok && !textModeSet_) {
        ok = SendLocked(RyujinII::BuildLayout(static_cast<int>(lines.size()), RyujinII::Group::Temperature)) &&
             SendLocked(RyujinII::BuildMonitorMode());
        if (ok) LOG_INFO("Ryujin II LCD: hardware-monitor text mode set (" << lines.size() << " lines)");
    }
    if (!ok) {
        CloseLocked("write failed");
        return;
    }
    textModeSet_ = true;
    hw_.live = true;
    hw_.lines = lines;
    ++hw_.updates;
    hw_.lastError.clear();
    PublishLocked();
}

void RyujinLCDController::ThreadMain() {
    std::unique_lock<std::mutex> lk(threadMutex_);
    while (!stop_) {
        cv_.wait_for(lk, std::chrono::milliseconds(250), [this] { return stop_; });
        if (stop_) break;
        lk.unlock();
        Tick();
        lk.lock();
    }
}
