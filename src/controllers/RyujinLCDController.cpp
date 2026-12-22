#include "controllers/RyujinLCDController.h"
#include "Logger.h"
#include "HardwareOutput.h"
#include "Config.h"

#include <ctime>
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
    // Preview only. The cooler shows StatsScreen (TickStreamLocked) instead.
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
    StopStreamLocked();  // hand the screen back to the ROG animation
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
            const uint16_t pid = m.pid;
            bulkFactory_ = [pid](std::string& error) { return OpenRyujinBulk(RyujinII::kVid, pid, error); };
            gen_ = m.gen;
            modelName_ = m.name;
            simulated_ = false;
            mode_ = ConfiguredScreenMode();
            followSettings_ = true;
            LOG_INFO(m.name << " found (0B05:" << std::hex << m.pid << std::dec << "). Screen: "
                            << (mode_ == ScreenMode::Stream ? "ClosedRGB live screen"
                                : mode_ == ScreenMode::Text ? "text page"
                                                            : "left to other programs (--lcd-mode to change)")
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

bool RyujinLCDController::ParseScreenMode(const std::string& text, ScreenMode& out) {
    std::string t = text;
    while (!t.empty() && (t.back() == '\r' || t.back() == ' ' || t.back() == '\n')) t.pop_back();
    if (t == "off") out = ScreenMode::Off;
    else if (t == "text") out = ScreenMode::Text;
    else if (t == "stream") out = ScreenMode::Stream;
    else return false;
    return true;
}

RyujinLCDController::ScreenMode RyujinLCDController::ConfiguredScreenMode() {
    std::ifstream f(Config::ResolveForRead("ryujin-lcd.txt"));
    std::string line;
    std::getline(f, line);
    ScreenMode m = ScreenMode::Off;
    ParseScreenMode(line, m);
    return m;
}

bool RyujinLCDController::SaveScreenMode(ScreenMode mode) {
    std::ofstream out(Config::PathFor("ryujin-lcd.txt"));
    out << (mode == ScreenMode::Stream ? "stream" : mode == ScreenMode::Text ? "text" : "off") << "\n";
    return static_cast<bool>(out);
}

void RyujinLCDController::SetFollowSettings(bool follow) {
    std::lock_guard<std::mutex> io(ioMutex_);
    followSettings_ = follow;
}

RyujinLCDController::ScreenMode RyujinLCDController::GetScreenMode() const {
    std::lock_guard<std::mutex> io(ioMutex_);
    return mode_;
}

void RyujinLCDController::SetScreenMode(ScreenMode mode) {
    std::lock_guard<std::mutex> io(ioMutex_);
    mode_ = mode;
}

void RyujinLCDController::SetBulkFactory(BulkFactory factory) {
    std::lock_guard<std::mutex> io(ioMutex_);
    bulkFactory_ = std::move(factory);
}

void RyujinLCDController::SetHostSensors(std::shared_ptr<HostSensors> sensors) {
    std::lock_guard<std::mutex> io(ioMutex_);
    hostSensors_ = std::move(sensors);
}

void RyujinLCDController::Tick() {
    std::lock_guard<std::mutex> io(ioMutex_);
    if (followSettings_) {
        const auto t = std::chrono::steady_clock::now();
        if (t - lastModeCheck_ >= std::chrono::seconds(3)) {
            lastModeCheck_ = t;
            const ScreenMode m = ConfiguredScreenMode();
            if (m != mode_) {
                LOG_INFO("Ryujin screen setting changed to "
                         << (m == ScreenMode::Stream ? "live screen" : m == ScreenMode::Text ? "text page" : "off"));
                mode_ = m;
            }
        }
    }
    if (!HardwareOutput::Enabled() || mode_ == ScreenMode::Off) {
        // Stop sending; the screen keeps its last text until another program
        // (Armoury Crate) changes it. A live picture is handed back.
        StopStreamLocked();
        if (transport_) CloseLocked("");
        return;
    }
    if (mode_ == ScreenMode::Stream) {
        if (transport_) CloseLocked("");
        TickStreamLocked();
        return;
    }
    StopStreamLocked();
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

void RyujinLCDController::StopStreamLocked() {
    if (!stream_) return;
    std::string log;
    if (!stream_->Stop(log)) LOG_WARN("Ryujin: could not hand the screen back: " << log);
    stream_.reset();
    hw_.live = false;
    PublishLocked();
}

void RyujinLCDController::TickStreamLocked() {
    const auto now = std::chrono::steady_clock::now();
    if (stream_ && now - lastStreamFrame_ < kStreamInterval) return;
    if (!stream_) {
        if (lastOpenAttempt_ != std::chrono::steady_clock::time_point{} && now - lastOpenAttempt_ < kReopen) return;
        lastOpenAttempt_ = now;
        std::string error;
        auto hid = factory_ ? factory_() : nullptr;
        auto bulk = hid && bulkFactory_ ? bulkFactory_(error) : nullptr;
        if (!hid) error = "could not open the Ryujin";
        if (!hid || !bulk) {
            if (error != hw_.lastError) LOG_WARN("Ryujin live screen waiting: " << error);
            hw_.lastError = error;
            PublishLocked();
            return;
        }
        auto stream = std::make_unique<RyujinStream>(std::move(hid), std::move(bulk));
        std::string log;
        if (!stream->Start(log)) {
            hw_.lastError = "live mode refused";
            LOG_WARN("Ryujin: live mode refused: " << log);
            PublishLocked();
            return;
        }
        stream_ = std::move(stream);
        streamFailures_ = 0;
        hw_.lastError.clear();
        LOG_INFO("Ryujin: ClosedRGB live screen on");
    }
    lastStreamFrame_ = now;
    if (hostSensors_ && (lastHostRead_ == std::chrono::steady_clock::time_point{} ||
                         now - lastHostRead_ >= std::chrono::seconds(1))) {
        hw_.host = hostSensors_->Read();
        lastHostRead_ = now;
    }
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    streamFrame_ = (streamFrame_ + 1) % 1000000;  // keeps frame * 9 far from overflow
    if (stream_->SendFrame(StatsScreen(hw_.host, local, streamFrame_).Bgr())) {
        streamFailures_ = 0;
        hw_.live = true;
        ++hw_.updates;
    } else if (++streamFailures_ >= 3) {
        // Start over (after the reopen delay); another program may have taken the screen.
        stream_.reset();
        hw_.live = false;
        hw_.lastError = "picture frames refused";
        LOG_WARN("Ryujin: picture frames refused; retrying in a few seconds");
    }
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
