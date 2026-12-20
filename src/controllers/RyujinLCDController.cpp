#include "controllers/RyujinLCDController.h"
#include "Logger.h"
#include "HardwareOutput.h"
#include "Config.h"

#include <fstream>

RyujinLCDController::RyujinLCDController() {
    statsProvider_ = std::make_shared<StubSystemStatsProvider>();
    selectedMetrics_ = {
        Metric::CpuTemp, Metric::CpuClock,
        Metric::GpuTemp, Metric::GpuClock,
        Metric::RamUsage, Metric::Fps
    };
    style_.fontScale = 1.0f;
    LOG_INFO("Ryujin LCD controller created");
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

RyujinLCDController::RyujinLCDController(TransportFactory factory, RyujinII::Gen gen) : RyujinLCDController() {
    factory_ = std::move(factory);
    gen_ = gen;
    modelName_ = gen == RyujinII::Gen::III ? "test Ryujin III" : "test Ryujin II";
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
        for (const auto& m : RyujinII::Models()) {
            const std::string path = FindHidPath(RyujinII::kVid, m.pid, RyujinII::kInterface, 0, 0);
            if (path.empty()) continue;
            factory_ = [path] { return OpenHidTransport(path); };
            gen_ = m.gen;
            modelName_ = m.name;
            simulated_ = false;
            textOutput_ = TextOutputConfigured();
            LOG_INFO(m.name << " found (0B05:" << std::hex << m.pid << std::dec << "). LCD text mode "
                            << (textOutput_ ? "on" : "off (ryujin-lcd.txt: text to enable)")
                            << "; pump and fans are never touched.");
            break;
        }
        if (simulated_) LOG_INFO("No Ryujin cooler found: LCD preview only");
    }
    hw_.model = modelName_;
    published_.model = modelName_;
    if (!simulated_ && !hostSensors_) hostSensors_ = HostSensors::Open();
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
        hw_.lastError = "could not open the Ryujin";
        PublishLocked();
        return false;
    }
    textModeSet_ = false;
    std::vector<uint8_t> reply;
    if (RequestLocked(RyujinII::kGetFirmware, reply)) {
        hw_.firmware = RyujinII::ParseFirmware(reply);
        hw_.rawFirmware = RyujinII::Hex(reply);
        LOG_INFO("Ryujin firmware " << hw_.firmware);
    }
    if (gen_ == RyujinII::Gen::III && RequestLocked(RyujinII::kCheckSupport, reply)) {
        hw_.rawSupport = RyujinII::Hex(reply);
        LOG_INFO("Ryujin support reply: " << hw_.rawSupport);
    }
    return transport_ != nullptr;
}

void RyujinLCDController::CloseLocked(const std::string& error) {
    if (!error.empty() && error != hw_.lastError) LOG_WARN("Ryujin: " << error);
    transport_.reset();
    textModeSet_ = false;
    hw_.live = false;
    hw_.lastError = error;
    PublishLocked();
}

bool RyujinLCDController::SendLocked(const std::vector<uint8_t>& frame) {
    if (!RyujinII::AllowedFrame(frame)) {
        LOG_ERROR("Ryujin: refused to send command 0x" << std::hex << int(frame.size() > 1 ? frame[1] : 0));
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

std::vector<RyujinII::Line> RyujinLCDController::BuildLines(RyujinII::Gen gen, const RyujinII::Cooler& c, bool have,
                                                            const HostReadings& host) {
    using namespace RyujinII;
    const std::string na = "N/A";
    const std::string cpu = host.cpuC ? FormatTemp(*host.cpuC) : na + kUnitCelsius;
    const std::string gpu = host.gpuC ? FormatTemp(*host.gpuC) : na + kUnitCelsius;
    if (gen == Gen::III) {
        return {{"CPU", cpu}, {"GPU", gpu}, {"Fan", have ? FormatRpm(c.pumpFanRpm) : na + kUnitRpm}};
    }
    return {
        {"CPU", cpu},
        {"GPU", gpu},
        {"Liquid", have ? FormatTemp(c.liquidC) : na + kUnitCelsius},
        {"Pump", have ? FormatRpm(c.pumpRpm) : na + kUnitRpm},
    };
}

bool RyujinLCDController::TextOutputConfigured() {
    std::ifstream f(Config::ResolveForRead("ryujin-lcd.txt"));
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    return line == "text";
}

void RyujinLCDController::SetTextOutput(bool on) {
    std::lock_guard<std::mutex> io(ioMutex_);
    textOutput_ = on;
}

void RyujinLCDController::SetHostSensors(std::shared_ptr<HostSensors> sensors) {
    std::lock_guard<std::mutex> io(ioMutex_);
    hostSensors_ = std::move(sensors);
}

void RyujinLCDController::Tick() {
    std::lock_guard<std::mutex> io(ioMutex_);
    if (!HardwareOutput::Enabled() || !textOutput_) {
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
    if (!reply.empty()) hw_.rawCooler = RyujinII::Hex(reply);
    RyujinII::Cooler cooler;
    const bool parsed = gen_ == RyujinII::Gen::III ? RyujinII::ParseCoolerIII(reply, cooler)
                                                   : RyujinII::ParseCooler(reply, cooler);
    if (parsed) {
        hw_.cooler = cooler;
        hw_.haveCooler = true;
    }
    if (hostSensors_) hw_.host = hostSensors_->Read();
    auto lines = BuildLines(gen_, hw_.cooler, hw_.haveCooler, hw_.host);
    if (lines.size() > static_cast<size_t>(RyujinII::MaxLines(gen_))) lines.resize(RyujinII::MaxLines(gen_));
    const int n = static_cast<int>(lines.size());

    bool ok = true;
    if (gen_ == RyujinII::Gen::III) {
        // Ryujin III: begin, lines, commit, mode (zaclanzon/ryujin-iii-lcd-linux).
        // Later updates: lines only (begin/commit redraw and flicker).
        if (!textModeSet_) ok = SendLocked(RyujinII::BuildLayoutBeginIII());
        for (int i = 0; i < n && ok; ++i) ok = SendLocked(RyujinII::BuildLineIII(i, lines[i]));
        if (ok && !textModeSet_) {
            ok = SendLocked(RyujinII::BuildLayoutCommitIII(n)) && SendLocked(RyujinII::BuildMonitorMode());
        }
    } else {
        // Ryujin II, Armoury Crate's order: lines, layout, then hardware-monitor
        // mode. After that only the lines are refreshed.
        for (int i = 0; i < n && ok; ++i) ok = SendLocked(RyujinII::BuildLine(i, lines[i]));
        if (ok && !textModeSet_) {
            ok = SendLocked(RyujinII::BuildLayout(n, RyujinII::Group::Temperature)) &&
                 SendLocked(RyujinII::BuildMonitorMode());
        }
    }
    if (ok && !textModeSet_) LOG_INFO("Ryujin LCD: hardware-monitor text mode set (" << n << " lines)");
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
