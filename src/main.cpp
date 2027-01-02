#include <atomic>
#include <chrono>
#include <csignal>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <thread>

#include "smbus/EneController.h"
#include "smbus/RamScan.h"
#include <string>
#include <vector>

#include "Color.h"
#include "Config.h"
#include "DeviceManager.h"
#include "Effect.h"
#include "GameLink.h"
#include "StatusLink.h"
#include "Logger.h"
#include "Platform.h"
#include "SelfTest.h"
#include "HardwareOutput.h"
#include "Handover.h"
#include "Tray.h"
#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/GigabyteIT5711.h"
#include "controllers/RyujinLCDController.h"
#include "controllers/RyujinStream.h"
#include "sensors/HostSensors.h"


namespace {

void PrintHelp() {
    std::cout << "\nCommands:\n";
    std::cout << "  list                              - List detected devices\n";
    std::cout << "  color <r> <g> <b>                 - Set all devices to RGB (0-255)\n";
    std::cout << "  color <idx> <r> <g> <b>           - Set one device by index\n";
    std::cout << "  hex <#RRGGBB|#RGB>                - Set all devices from hex\n";
    std::cout << "  hex <idx> <#RRGGBB|#RGB>          - Set one device from hex\n";
    std::cout << "  effect <name>                     - Set effect on all devices\n";
    std::cout << "  effect <idx> <name>               - Set effect on one device\n";
    std::cout << "  effects                           - List effect names\n";
    std::cout << "  profile save <name>               - Save current state as profile\n";
    std::cout << "  profile load <name>               - Load and apply a profile\n";
    std::cout << "  screen                            - Render the preview screen (not sent)\n";
    std::cout << "  save                              - Save current colors as defaults\n";
    std::cout << "  load                              - Load and apply saved defaults\n";
    std::cout << "  detect                            - Rescan devices\n";
    std::cout << "  status                            - Commander Core XT fans / probe readouts\n";
    std::cout << "  help                              - Show this help\n";
    std::cout << "  quit / exit                       - Exit\n";
    std::cout << "Settings folder: " << Platform::GetConfigDir() << "\n\n";
}

std::string EffectNames() {
    std::string names;
    for (const auto& e : EffectManager::GetBuiltInEffects()) {
        if (!names.empty()) names += ", ";
        names += e.name;
    }
    return names;
}

std::vector<std::string> Tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string t;
    while (iss >> t) tokens.push_back(t);
    return tokens;
}

std::string Join(const std::vector<std::string>& tokens, size_t from) {
    std::string out;
    for (size_t i = from; i < tokens.size(); ++i) {
        if (!out.empty()) out += ' ';
        out += tokens[i];
    }
    return out;
}

bool ParseIndex(const DeviceManager& manager, const std::string& text, int& idx) {
    const int count = static_cast<int>(manager.GetDevices().size());
    return count > 0 && Config::ParseInt(text, 0, count - 1, idx);
}

void CmdColor(DeviceManager& manager, const std::vector<std::string>& t) {
    int v[4];
    const size_t n = t.size() - 1;
    if (n != 3 && n != 4) {
        LOG_WARN("Usage: color <r> <g> <b>  or  color <idx> <r> <g> <b>");
        return;
    }
    const size_t first = (n == 4) ? 2 : 1;
    for (size_t i = 0; i < 3; ++i) {
        if (!Config::ParseInt(t[first + i], 0, 255, v[i])) {
            LOG_WARN("Color values must be whole numbers from 0 to 255");
            return;
        }
    }
    const uint8_t r = static_cast<uint8_t>(v[0]), g = static_cast<uint8_t>(v[1]),
                  b = static_cast<uint8_t>(v[2]);
    if (n == 4) {
        int idx;
        if (!ParseIndex(manager, t[1], idx)) {
            LOG_WARN("Invalid device index. Type 'list' to see devices.");
            return;
        }
        manager.SetColor(idx, r, g, b);
        LOG_INFO("Color set on device " << idx);
    } else {
        manager.SetAllColor(r, g, b);
        LOG_INFO("Color set on all devices");
    }
}

void CmdHex(DeviceManager& manager, const std::vector<std::string>& t) {
    if (t.size() != 2 && t.size() != 3) {
        LOG_WARN("Usage: hex <#RRGGBB>  or  hex <idx> <#RRGGBB>");
        return;
    }
    Color col;
    if (!Color::TryParseHex(t.back(), col)) {
        LOG_WARN("Invalid hex color '" << t.back() << "'. Use #RRGGBB or #RGB.");
        return;
    }
    if (t.size() == 3) {
        int idx;
        if (!ParseIndex(manager, t[1], idx)) {
            LOG_WARN("Invalid device index. Type 'list' to see devices.");
            return;
        }
        manager.SetColor(idx, col.r, col.g, col.b);
        LOG_INFO("Color set on device " << idx << " to " << col.ToHex());
    } else {
        manager.SetAllColor(col.r, col.g, col.b);
        LOG_INFO("Color set on all devices to " << col.ToHex());
    }
}

void CmdEffect(DeviceManager& manager, const std::vector<std::string>& t) {
    if (t.size() < 2) {
        LOG_WARN("Usage: effect <name>  or  effect <idx> <name>. Available: " << EffectNames());
        return;
    }
    // "effect 2 Color Cycle" targets device 2; "effect Color Cycle" targets all.
    int idx = -1;
    size_t nameStart = 1;
    if (t.size() >= 3 && Config::ParseInt(t[1], 0, 1 << 20, idx)) {
        if (!ParseIndex(manager, t[1], idx)) {
            LOG_WARN("Invalid device index. Type 'list' to see devices.");
            return;
        }
        nameStart = 2;
    } else {
        idx = -1;
    }

    const std::string name = Join(t, nameStart);
    Effect e;
    if (!EffectManager::FindBuiltIn(name, e)) {
        LOG_WARN("Unknown effect '" << name << "'. Available: " << EffectNames());
        return;
    }
    if (idx >= 0) manager.SetEffect(idx, e);
    else manager.SetAllEffect(e);
}

void CmdProfile(DeviceManager& manager, const std::vector<std::string>& t) {
    const std::string sub = t.size() > 1 ? t[1] : "";
    const std::string name = Join(t, 2);
    if ((sub != "save" && sub != "load") || name.empty()) {
        LOG_WARN("Usage: profile save <name>  or  profile load <name>");
        return;
    }
    const std::string path = Config::ProfilePath(name, sub == "load");
    if (path.empty()) return;  // ProfilePath already explained why
    if (sub == "save") {
        if (manager.SaveProfile(path, name)) Config::SetLastProfile(name);
    } else {
        if (manager.LoadAndApplyProfile(path)) Config::SetLastProfile(name);
    }
}

std::atomic<bool> g_stop{false};

const char* kStartupProfile = "Startup";

// One --color / --fade request from the command line, for every device whose
// name contains `filter` (case-insensitive; empty = all devices).
struct LightingRequest {
    std::string filter;
    Effect effect;
};

std::string Lower(std::string s) {
    for (auto& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

// "#FFFFFF,#8000FF,#40E0D0[:seconds]" -> an effect of `type` (Color Fade,
// Pattern or Spin) with that palette. Seconds (1-600) set the loop time and
// are only allowed for animated types. False if the text is invalid.
bool ParsePaletteEffect(const std::string& text, EffectType type, float brightness, Effect& out) {
    std::string colors = text;
    float seconds = Effect::kFadeLoopSeconds;
    const size_t colon = text.rfind(':');
    if (colon != std::string::npos) {
        if (type == EffectType::Pattern) return false;
        colors = text.substr(0, colon);
        try {
            size_t used = 0;
            const std::string num = text.substr(colon + 1);
            seconds = std::stof(num, &used);
            if (used != num.size()) return false;
        } catch (...) {
            return false;
        }
        if (!(seconds >= 1.0f && seconds <= 600.0f)) return false;
    }
    std::vector<Color> palette;
    std::stringstream ss(colors);
    std::string item;
    while (std::getline(ss, item, ',')) {
        Color c;
        if (!Color::TryParseHex(item, c)) return false;
        palette.push_back(c);
    }
    if (palette.size() < 2 || palette.size() > 16) return false;
    out = EffectManager::Create(type, palette[0], Effect::kFadeLoopSeconds / seconds, brightness);
    out.name = EffectManager::NameOf(type);
    out.palette = palette;
    return true;
}

// Apply the requests in order. Returns how many devices were changed.
int ApplyRequests(DeviceManager& manager, const std::vector<LightingRequest>& requests) {
    int changed = 0;
    const auto& devices = manager.GetDevices();
    for (const auto& req : requests) {
        int matched = 0;
        for (size_t i = 0; i < devices.size(); ++i) {
            if (!req.filter.empty() && Lower(devices[i]->GetName()).find(Lower(req.filter)) == std::string::npos)
                continue;
            const int idx = static_cast<int>(i);
            const Color& c = req.effect.palette.empty() ? req.effect.color : req.effect.palette[0];
            manager.SetColor(idx, c.r, c.g, c.b);  // default colour (also resets the effect)
            manager.SetEffect(idx, req.effect);  // keeps brightness / fade
            ++matched;
        }
        if (matched == 0) LOG_WARN("No device matches '" << req.filter << "'");
        changed += matched;
    }
    return changed;
}

// Saved startup lighting: the Startup profile (colours and effects) if there
// is one, otherwise the saved default colours. False if neither exists.
bool LoadStartupLighting(DeviceManager& manager) {
    const std::string profile = Config::ProfilePath(kStartupProfile, true);
    std::ifstream probe(profile);
    if (probe.good()) {
        probe.close();
        if (manager.LoadAndApplyProfile(profile)) return true;
    }
    if (manager.LoadDefaults()) {
        manager.ApplyDefaults();
        return true;
    }
    return false;
}

// Read-only RAM SMBus scan. 0: ENE controllers found, 3: none found,
// 1: the bus could not be opened.
int RunRamScan() {
    std::string error;
    auto bus = OpenPawnIOPiix4(0, error);
    std::string report;
    int rc;
    if (!bus) {
        report = "RAM SMBus scan: could not open the bus: " + error + "\n";
        rc = 1;
    } else {
        const auto entries = RamScan::Scan(*bus);
        report = RamScan::Format(bus->Name(), entries);
        rc = RamScan::CountEne(entries) > 0 ? 0 : 3;
    }
    std::cout << report;
    const std::string path = Config::PathFor("ram-scan.txt");
    if (!path.empty()) {
        std::ofstream out(path);
        out << report;
        std::cout << "Report: " << path << "\n";
    }
    return rc;
}

void OnStopSignal(int) { g_stop = true; }

// Live RAM lighting test. Writes only to ENE chips that pass the read-only
// check, within the approved 0x70-0x73. 0: PASS, 3: no supported controller,
// 1: bus unavailable or a write failed.
int RunRamTest() {
    std::signal(SIGINT, OnStopSignal);
    std::ostringstream report;
    auto finish = [&](int rc) {
        report << (rc == 0 ? "RESULT: PASS\n" : "RESULT: FAIL\n");
        std::cout << report.str();
        const std::string path = Config::PathFor("ram-test.txt");
        if (!path.empty()) {
            std::ofstream out(path);
            out << report.str();
            std::cout << "Report: " << path << "\n";
        }
        return rc;
    };

    std::string error;
    auto bus = OpenPawnIOPiix4Writable(0, error);
    if (!bus) {
        report << "Could not open the RAM SMBus: " << error << "\n";
        return finish(1);
    }
    const auto entries = RamScan::Scan(*bus);
    std::set<uint8_t> verified;
    for (const auto& e : entries)
        if (e.eneSignature) verified.insert(e.address);
    EneBus ene(*bus, verified);

    std::vector<std::unique_ptr<EneController>> sticks;
    for (uint8_t a : verified) {
        if (!ene.Allowed(a)) {
            report << "  0x" << std::hex << int(a) << std::dec << ": outside the approved range, left alone\n";
            continue;
        }
        auto c = std::make_unique<EneController>(ene, a);
        const bool ok = c->Init();
        report << "  0x" << std::hex << int(a) << std::dec << ": version '" << c->Version() << "', "
               << c->LedCount() << " LEDs" << (ok ? "" : " - not used: " + c->Error()) << "\n";
        if (ok) sticks.push_back(std::move(c));
    }
    if (sticks.empty()) {
        report << "No supported RAM lighting controller; nothing was changed.\n";
        return finish(3);
    }

    bool ok = true;
    auto all = [&](const std::vector<Color>& colors, const char* what, int ms) {
        for (auto& s : sticks) ok = s->SetColors(colors) && ok;
        report << "  " << what << (ok ? "" : " (a write failed)") << "\n";
        std::cout << "  " << what << std::endl;
        for (int t = 0; t < ms && !g_stop; t += 50) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    };
    for (auto& s : sticks) ok = s->SetDirect(true) && ok;
    if (ok) {
        all({Color(255, 0, 0)}, "red", 1500);
        all({Color(0, 255, 0)}, "green", 1500);
        all({Color(0, 0, 255)}, "blue", 1500);
        all({Color(255, 255, 255)}, "white", 1500);
        all({Color(128, 0, 255), Color(255, 255, 255), Color(137, 207, 240)},
            "per-LED: purple, white, baby blue repeating", 6000);
    }
    // Hand the sticks back to their own effect (nothing is saved on them).
    for (auto& s : sticks) ok = s->SetDirect(false) && ok;
    report << "  returned to the sticks' own effect\n";
    return finish(ok && !g_stop ? 0 : 1);
}

// Ryujin LCD test: shows the cooler's own readings in the screen's
// hardware-monitor text mode for ~10 s. Sends only LCD text and sensor reads
// (never pump/fan commands). 0: PASS, 3: cooler not found, 1: failed.
int RunLcdTest() {
    std::ostringstream report;
    auto finish = [&](int rc) {
        report << (rc == 0 ? "RESULT: PASS\n" : (rc == 3 ? "RESULT: NOT FOUND\n" : "RESULT: FAIL\n"));
        std::cout << report.str();
        const std::string path = Config::PathFor("lcd-test.txt");
        if (!path.empty()) {
            std::ofstream out(path);
            out << report.str();
            std::cout << "Report: " << path << "\n";
        }
        return rc;
    };
    RyujinLCDController lcd;
    lcd.Detect();
    lcd.SetTextOutput(true);  // the test always shows the text page
    if (lcd.IsSimulated()) {
        report << "No Ryujin II / III cooler found (0B05:1988, 1B51, 1AA2, 1ADA, 1ADE, 1BCB).\n";
        return finish(3);
    }
    HardwareOutput::SetEnabled(true);
    int lastUpdates = -1;
    for (int t = 0; t < 120; ++t) {  // ~12 s
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const auto st = lcd.GetHwStatus();
        if (st.updates != lastUpdates && st.live) {
            lastUpdates = st.updates;
            std::cout << "  update " << st.updates << ":";
            for (const auto& l : st.lines) std::cout << "  " << l.label << " " << l.value;
            std::cout << std::endl;
        }
    }
    HardwareOutput::SetEnabled(false);
    const auto st = lcd.GetHwStatus();
    report << "Model: " << st.model << "\n";
    report << "Firmware: " << (st.firmware.empty() ? "(no answer)" : st.firmware) << "\n";
    report << "Raw replies: 82 [" << st.rawFirmware << "]  D0 [" << st.rawSupport << "]  99 ["
           << st.rawCooler << "]\n";
    if (st.haveCooler) {
        report << "Liquid " << st.cooler.liquidC << " C, pump " << st.cooler.pumpRpm << " rpm, pump fan "
               << st.cooler.pumpFanRpm << " rpm\n";
    } else {
        report << "No sensor reply (another program may be talking to the cooler)\n";
    }
    report << "CPU: " << (st.host.cpuC ? std::to_string(*st.host.cpuC) + " C (" + st.host.cpuFrom + ")" : "none")
           << "\nGPU: " << (st.host.gpuC ? std::to_string(*st.host.gpuC) + " C (" + st.host.gpuFrom + ")" : "none")
           << "\nAIDA64 shared memory: " << (st.host.aidaOk ? "found, " + std::to_string(st.host.aida.size()) + " sensors" : "not found")
           << "\n";
    if (!st.host.notes.empty()) report << "Notes: " << st.host.notes << "\n";
    report << "LCD updates sent: " << st.updates << "\n";
    if (!st.lastError.empty()) report << "Last error: " << st.lastError << "\n";
    report << "Lines:";
    for (const auto& l : st.lines) report << " [" << l.label << " " << l.value << "]";
    report << "\n";
    return finish(st.updates >= 3 ? 0 : 1);
}

// Ryujin picture-stream test: ~15 s of a test picture (theme gradient, live
// CPU / GPU temperatures, red/green/blue bars, frame counter) at 5 fps over
// the screen's WinUSB interface, then back to the ROG animation. Stores
// nothing on the cooler; never touches pump or fans. The screen must be free
// (AIDA64's ROG AIO LCD output off). 0: frames sent, 3: not found, 1: failed.
int RunLcdStreamTest() {
    std::ostringstream report;
    auto finish = [&](int rc) {
        report << (rc == 0 ? "RESULT: SENT (check the screen)\n" : (rc == 3 ? "RESULT: NOT FOUND\n" : "RESULT: FAIL\n"));
        std::cout << report.str();
        const std::string path = Config::PathFor("lcd-stream-test.txt");
        if (!path.empty()) {
            std::ofstream out(path);
            out << report.str();
            std::cout << "Report: " << path << "\n";
        }
        return rc;
    };
    const RyujinII::Model* model = nullptr;
    std::string hidPath;
    for (const auto& m : RyujinII::Models()) {
        hidPath = FindHidPath(RyujinII::kVid, m.pid, RyujinII::kInterface, 0, 0);
        if (!hidPath.empty()) {
            model = &m;
            break;
        }
    }
    if (!model) {
        report << "No Ryujin II / III cooler found.\n";
        return finish(3);
    }
    report << "Model: " << model->name << "\n";
    std::string error;
    auto bulk = OpenRyujinBulk(RyujinII::kVid, model->pid, error);
    if (!bulk) {
        report << "Picture interface: " << error << "\n";
        return finish(1);
    }
    auto hid = OpenHidTransport(hidPath);
    if (!hid) {
        report << "Could not open the cooler's control interface.\n";
        return finish(1);
    }
    auto sensors = HostSensors::Open();
    HostReadings host = sensors->Read();
    report << "CPU: " << (host.cpuC ? std::to_string(*host.cpuC) + " C (" + host.cpuFrom + ")" : "none")
           << "\nGPU: " << (host.gpuC ? std::to_string(*host.gpuC) + " C (" + host.gpuFrom + ")" : "none") << "\n";
    if (!host.notes.empty()) report << "Notes: " << host.notes << "\n";

    RyujinStream stream(std::move(hid), std::move(bulk));
    std::string log;
    const bool started = stream.Start(log);
    report << "Live mode: " << (started ? "sent" : "FAILED") << "\n" << log;
    if (!started) return finish(1);

    // ~12 s at 5 fps. The first 3 frames and any failure are traced.
    int sent = 0, failed = 0;
    std::string trace;
    const auto t0 = std::chrono::steady_clock::now();
    for (int frame = 1; frame <= 60; ++frame) {
        if (frame % 5 == 0) host = sensors->Read();
        std::this_thread::sleep_until(t0 + std::chrono::milliseconds(200 * (frame - 1)));
        std::string one;
        if (stream.SendFrame(TestCard(host.cpuC, host.gpuC, frame).Bgr(), {}, &one)) {
            ++sent;
            if (frame <= 3) trace += "Frame " + std::to_string(frame) + ":\n" + one;
        } else {
            trace += "Frame " + std::to_string(frame) + " FAILED:\n" + one;
            if (++failed >= 3) break;
        }
        if (frame % 20 == 0) std::cout << "  " << sent << " frames sent" << std::endl;
    }
    report << trace;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    report << "Frames sent: " << sent << ", failed: " << failed << ", bulk writes: " << stream.Chunks() << ", "
           << ms << " ms\n";
    log.clear();
    const bool back = stream.Stop(log);
    report << "Back to ROG animation: " << (back ? "sent" : "FAILED") << "\n" << log;
    return finish(sent >= 50 ? 0 : 1);
}

// Save the live screen as it would look now (24-bit BMP) without touching
// the cooler.
int RunLcdPreview(const std::string& path) {
    auto sensors = HostSensors::Open();
    sensors->Read();  // first sample for the CPU load
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const HostReadings host = sensors->Read();
    const std::time_t t = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    const Canvas c = StatsScreen(host, local);
    const int w = Canvas::W, h = Canvas::H;
    const uint32_t rowBytes = static_cast<uint32_t>(w) * 3;  // 960, already a multiple of 4
    const uint32_t dataSize = rowBytes * h, fileSize = 54 + dataSize;
    std::ofstream out(path, std::ios::binary);
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.put(static_cast<char>((v >> (8 * i)) & 0xFF)); };
    auto u16 = [&](uint16_t v) { out.put(static_cast<char>(v & 0xFF)); out.put(static_cast<char>(v >> 8)); };
    out.put('B');
    out.put('M');
    u32(fileSize); u32(0); u32(54);
    u32(40); u32(static_cast<uint32_t>(w)); u32(static_cast<uint32_t>(h)); u16(1); u16(24); u32(0); u32(dataSize);
    u32(2835); u32(2835); u32(0); u32(0);
    const auto bgr = c.Bgr();
    for (int y = h - 1; y >= 0; --y)  // bottom-up rows
        out.write(reinterpret_cast<const char*>(bgr.data()) + static_cast<size_t>(y) * rowBytes, rowBytes);
    if (!out) {
        std::cerr << "Could not write " << path << "\n";
        return 1;
    }
    std::cout << "Saved " << path << "\n";
    return 0;
}

// Background mode: restore the saved colours with hardware output on and keep
// them (and any saved effect) running until stopped. Started at login by
// tools/install_startup.ps1. If it is killed, nothing unsafe is left behind:
// the Commander's fan/pump ports are saved as fixed 100% on the device, and
// it returns to its own lighting when keep-alives stop.
int RunBackground() {
    if (!Handover::ClaimBackground()) {
        LOG_INFO("Another ClosedRGB background instance is already running.");
        return 0;
    }
    std::signal(SIGINT, OnStopSignal);
    std::signal(SIGTERM, OnStopSignal);

    TrayIcon tray;
    bool haveTray = false;
#ifdef CLOSEDRGB_BACKGROUND_EXE
    haveTray = tray.Start();
    // Started at login: give USB devices a moment to finish appearing.
    for (int i = 0; i < 100 && !g_stop && !tray.ExitRequested(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
#endif

    using Clock = std::chrono::steady_clock;
    DeviceManager manager;
    bool haveLighting = false;
    // Open every device (again) and apply the startup lighting. Hardware
    // output is only on while there is saved lighting to show.
    auto connect = [&] {
        manager.DetectDevices();
        haveLighting = LoadStartupLighting(manager);
        HardwareOutput::SetEnabled(haveLighting);
        tray.SetStatus(haveLighting, manager.NotConnected());
    };
    connect();
    if (haveLighting) {
        LOG_INFO("Background mode: saved lighting restored. Running until stopped.");
    } else {
        LOG_WARN("No saved startup lighting. Nothing to restore.");
        if (!haveTray) return 1;
        tray.Notify("ClosedRGB", "No startup lighting saved yet. Open ClosedRGB or Dreamview and save your lighting.");
    }

    GameLink::Announce();
    bool gameLit = false;

    // Readings for Dreamview, gathered only while it is looking.
    StatusLink::Publisher status;
    std::shared_ptr<HostSensors> statusSensors;
    Clock::time_point lastStatus{};
    int statusFrame = 0;
    auto publish = [&] {
        if (!statusSensors) statusSensors = HostSensors::Open();
        const HostReadings host = statusSensors->Read();
        CorsairCommanderCoreXT::Status commander;
        bool haveCommander = false;
        for (const auto& device : manager.GetDevices()) {
            if (const auto* xt = dynamic_cast<const CorsairCommanderCoreXT*>(device.get())) {
                commander = xt->GetStatus();
                haveCommander = true;
            }
        }
        const std::time_t t = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &t);
#else
        localtime_r(&t, &local);
#endif
        statusFrame = (statusFrame + 1) % 1000000;
        status.Write(StatusLink::Text(host, haveCommander ? &commander : nullptr),
                     StatsScreen(host, local, statusFrame).Rgb());
    };

    // Follow the GUI: pause the USB lighting while it sends lighting itself,
    // and pick up the startup lighting again when it is saved or the GUI lets go.
    auto profileTime = [] {
        std::error_code ec;
        const auto t = std::filesystem::last_write_time(Config::ProfilePath(kStartupProfile, true), ec);
        return ec ? std::filesystem::file_time_type{} : t;
    };
    auto lastProfileTime = profileTime();
    std::string lastRequest = Handover::ReconnectToken();
    auto lastCheck = Clock::now();
    // USB devices can turn up late after login or wake: look for missing ones
    // every 15 s for the first 5 minutes.
    auto lookUntil = Clock::now() + std::chrono::minutes(5);
    auto nextLook = Clock::now() + std::chrono::seconds(15);
    Clock::time_point reconnectAt{};  // set = reconnect then (after waking)
    while (!g_stop && !tray.ExitRequested()) {
        const auto now = Clock::now();
        if (now - lastCheck >= std::chrono::milliseconds(500)) {
            lastCheck = now;
            const bool gui = Handover::GuiHasLighting();
            if (gui && !HardwareOutput::LightingPaused()) {
                HardwareOutput::SetLightingPaused(true);
                LOG_INFO("The GUI is sending lighting: background lighting paused (RAM and Ryujin screen continue).");
            } else if (!gui && HardwareOutput::LightingPaused()) {
                HardwareOutput::SetLightingPaused(false);
                LoadStartupLighting(manager);
                LOG_INFO("The GUI let go of the lighting: startup lighting restored.");
            }

            const std::string request = Handover::ReconnectToken();
            const bool asked = tray.TakeReconnect() || (!request.empty() && request != lastRequest);
            if (!request.empty()) lastRequest = request;
            if (tray.TakeResumed()) reconnectAt = now + std::chrono::seconds(5);
            const bool woke = reconnectAt != Clock::time_point{} && now >= reconnectAt;
            bool appeared = false;
            if (now < lookUntil && now >= nextLook) {
                nextLook = now + std::chrono::seconds(15);
                appeared = manager.MissingDeviceAppeared();
            }
            if (asked || woke || appeared) {
                LOG_INFO("Reconnecting every device (" << (asked ? "requested" : woke ? "the PC woke up"
                                                                                      : "a missing device appeared") << ").");
                connect();
                lastProfileTime = profileTime();
                reconnectAt = {};
                if (woke) lookUntil = Clock::now() + std::chrono::minutes(5);
                std::string missing;
                for (const auto& m : manager.NotConnected()) missing += (missing.empty() ? "" : ", ") + m;
                LOG_INFO("Reconnected." << (missing.empty() ? "" : " Not available: " + missing + "."));
                if (asked) {
                    tray.Notify("ClosedRGB", !haveLighting ? "Devices reopened, but no startup lighting is saved yet."
                                             : missing.empty() ? "Every device was reopened with your startup lighting."
                                                               : "Startup lighting applied. Not available: " + missing + ".");
                }
            }

            const auto t = profileTime();
            if (t != lastProfileTime) {
                lastProfileTime = t;
                if (LoadStartupLighting(manager)) {
                    haveLighting = true;
                    HardwareOutput::SetEnabled(true);
                    tray.SetStatus(haveLighting, manager.NotConnected());
                    LOG_INFO("Startup lighting changed: applied.");
                }
            }
        }
        // While Dreamview sends something from a game, it takes the place of the saved
        // lighting. The effects keep their state, so the next UpdateEffects()
        // brings them back.
        if (now - lastStatus >= std::chrono::milliseconds(500)) {
            lastStatus = now;
            if (StatusLink::Watched()) publish();
        }
        GameLink::Signal game;
        const bool linked = haveLighting && GameLink::Read(game);
        if (linked != gameLit) {
            gameLit = linked;
            LOG_INFO((linked ? "Dreamview took over the lighting." : "Dreamview let go: saved lighting restored."));
        }
        if (linked) manager.ShowGame(game);
        else if (haveLighting) manager.UpdateEffects();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    LOG_INFO("Background mode stopping.");
    HardwareOutput::SetEnabled(false);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool selfTest = false;
    bool ramScan = false;
    bool ramTest = false;
    bool lcdTest = false;
    bool lcdStreamTest = false;
#ifdef CLOSEDRGB_BACKGROUND_EXE
    bool background = true;  // ClosedRGB_Background.exe: no console, always background
#else
    bool background = false;
#endif
    bool saveAndExit = false;
    std::vector<LightingRequest> requests;
    std::string deviceFilter;
    float brightness = 1.0f;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--background") {
            background = true;
        } else if (arg == "--save") {
            saveAndExit = true;
        } else if (arg == "--device") {
            if (i + 1 >= argc) {
                std::cerr << "--device needs part of a device name, e.g. commander\n";
                return 2;
            }
            deviceFilter = argv[++i];
            if (Lower(deviceFilter) == "all") deviceFilter.clear();
        } else if (arg == "--brightness") {
            int pct = 0;
            if (i + 1 >= argc || !Config::ParseInt(argv[i + 1], 1, 100, pct)) {
                std::cerr << "--brightness needs a percentage from 1 to 100\n";
                return 2;
            }
            brightness = pct / 100.0f;
            ++i;
        } else if (arg == "--color") {
            Color c;
            if (i + 1 >= argc || !Color::TryParseHex(argv[i + 1], c)) {
                std::cerr << "--color needs a hex colour such as #FFFFFF or #F0F\n";
                return 2;
            }
            Effect e = Effect::StaticColor(c);
            e.brightness = brightness;
            requests.push_back({deviceFilter, e});
            ++i;
        } else if (arg == "--fade" || arg == "--pattern" || arg == "--spin" || arg == "--glitch" ||
                   arg == "--solid-glitch") {
            const EffectType type = arg == "--fade" ? EffectType::ColorFade
                                  : arg == "--pattern" ? EffectType::Pattern
                                  : arg == "--glitch" ? EffectType::Glitch
                                  : arg == "--solid-glitch" ? EffectType::SolidGlitch
                                                       : EffectType::Spin;
            Effect e;
            if (i + 1 >= argc || !ParsePaletteEffect(argv[i + 1], type, brightness, e)) {
                if (type == EffectType::Pattern)
                    std::cerr << "--pattern needs 2-16 hex colours, e.g. #8000FF,#FFFFFF,#40E0D0\n";
                else
                    std::cerr << arg << " needs 2-16 hex colours and optional seconds (1-600), e.g. "
                                 "#FFFFFF,#8000FF,#40E0D0:15\n";
                return 2;
            }
            requests.push_back({deviceFilter, e});
            ++i;
        } else if (arg == "--verbose" || arg == "-v") {
            LogBuffer::SetMinLevel(LogLevel::Debug);
        } else if (arg == "--live") {
            HardwareOutput::SetEnabled(true);
        } else if (arg == "--selftest") {
            selfTest = true;
        } else if (arg == "--ram-scan") {
            ramScan = true;
        } else if (arg == "--ram-test") {
            ramTest = true;
        } else if (arg == "--lcd-test") {
            lcdTest = true;
        } else if (arg == "--lcd-preview") {
            if (i + 1 >= argc) {
                std::cerr << "--lcd-preview needs a .bmp file name\n";
                return 2;
            }
            return RunLcdPreview(argv[++i]);
        } else if (arg == "--lcd-stream-test") {
            lcdStreamTest = true;
        } else if (arg == "--lcd-mode") {
            const std::string mode = i + 1 < argc ? Lower(argv[i + 1]) : "";
            RyujinLCDController::ScreenMode parsed;
            if (!RyujinLCDController::ParseScreenMode(mode, parsed)) {
                std::cerr << "--lcd-mode needs stream, text or off\n";
                return 2;
            }
            std::ofstream out(Config::PathFor("ryujin-lcd.txt"));
            out << mode << "\n";
            if (!out) {
                std::cerr << "Could not save the Ryujin screen setting\n";
                return 1;
            }
            std::cout << "Ryujin screen: "
                      << (mode == "stream" ? "ClosedRGB live screen"
                          : mode == "text" ? "ClosedRGB text page"
                                           : "left to other programs")
                      << " (takes effect when ClosedRGB restarts)\n";
            return 0;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: ClosedRGB_CLI [--verbose] [--live] [--selftest] [--background]\n"
                      << "                     [[--device <name>] [--brightness %] --color #RRGGBB | --fade #A,#B[,...][:sec]\n"
                      << "                      | --pattern #A,#B[,...] | --spin #A,#B[,...][:sec]\n"
                      << "                      | --glitch #A,#B[,...][:sec]\n"
                      << "                      | --solid-glitch #A,#B[,...][:sec]]... [--save]\n"
                      << "  --device   apply the following lighting options only to devices whose name\n"
                      << "             contains this text (e.g. commander, x870e); 'all' = every device\n"
                      << "  --brightness  percent (1-100) for the following --color/--fade/--pattern/--spin/--glitch/--solid-glitch\n"
                      << "  --color    static colour\n"
                      << "  --fade     smooth loop through the colours (default 15 s per loop)\n"
                      << "  --pattern  static: the colours repeated LED by LED (motherboard headers)\n"
                      << "  --spin     the colours circle slowly round the LEDs (default 15 s per loop);\n"
                      << "             single-colour devices fade through them instead\n"
                      << "  --glitch   like --spin, broken up by short cyberpunk glitch bursts\n"
                      << "  --solid-glitch  first colour solid; one glitch burst (to the other colours)\n"
                      << "             every :sec seconds (default 15)\n"
                      << "  --save     save the result as the startup lighting and exit\n"
                      << "  --background  restore the saved colours with hardware output on and\n"
                      << "             keep running without a prompt (used at Windows login)\n"
                      << "  --live     send lighting to supported hardware (default: dry run)\n"
                      << "  --selftest run automated checks and print a PASS/FAIL report\n"
                      << "  --ram-scan read-only search for the RAM lighting controllers (Windows,\n"
                      << "             PawnIO, run as Administrator); writes nothing to the bus\n"
                      << "  --ram-test light the RAM sticks red, green, blue, white, then a per-LED\n"
                      << "             pattern, then hand them back to their own effect (Administrator)\n"
                      << "             (with --live it also drives the Commander Core XT)\n"
                      << "  --lcd-test show CPU/GPU temperature and the cooler's readings on the Ryujin\n"
                      << "             LCD (built-in text mode) for ~12 s; never touches pump or fan speed\n"
                      << "  --lcd-stream-test  send a test picture to the Ryujin screen for ~15 s (live\n"
                      << "             picture mode; needs AIDA64's ROG AIO LCD output off); stores nothing\n"
                      << "  --lcd-preview file.bmp  save the live screen as it looks now (no cooler needed)\n"
                      << "  --lcd-mode stream|text|off  at startup, show ClosedRGB's live screen (CPU\n"
                      << "             temperature, speed and usage) or its text page on the Ryujin, or leave\n"
                      << "             the screen to other programs such as AIDA64 (default: off)\n"
                      << "  --verbose  show debug log lines\n";
            PrintHelp();
            return 0;
        } else {
            std::cerr << "Unknown option: " << arg << "\n";
            return 2;
        }
    }

    if (saveAndExit && requests.empty()) {
        std::cerr << "--save needs --color, --fade, --pattern, --spin, --glitch or --solid-glitch\n";
        return 2;
    }

#ifdef CLOSEDRGB_BACKGROUND_EXE
    // No console: keep the log in the settings folder instead.
    if (background) {
        const std::string logPath = Config::PathFor("background.log");
        if (!logPath.empty()) {
            std::freopen(logPath.c_str(), "w", stdout);
            std::freopen(logPath.c_str(), "a", stderr);
        }
    }
#endif

    Platform::Initialize();

    if (saveAndExit) {
        // Update the saved startup lighting without touching hardware: start
        // from what is saved, apply the requests, save colours and effects.
        HardwareOutput::SetEnabled(false);
        DeviceManager manager;
        manager.DetectDevices();
        LoadStartupLighting(manager);
        if (ApplyRequests(manager, requests) == 0) {
            std::cerr << "No device matched; nothing saved\n";
            return 1;
        }
        const std::string profile = Config::ProfilePath(kStartupProfile, false);
        if (!manager.SaveDefaults() || profile.empty() || !manager.SaveProfile(profile, kStartupProfile)) {
            std::cerr << "Could not save the startup lighting\n";
            return 1;
        }
        LOG_INFO("Saved startup lighting.");
        return 0;
    }

    if (ramScan) return RunRamScan();
    if (ramTest) return RunRamTest();
    if (lcdTest) return RunLcdTest();
    if (lcdStreamTest) return RunLcdStreamTest();

    if (background && !selfTest) return RunBackground();

    if (selfTest) {
        // --live here means "drive hardware during the test"; the test turns
        // hardware output on and off itself.
        const bool live = HardwareOutput::Enabled();
        HardwareOutput::SetEnabled(false);
        return RunSelfTest(live, std::cout, Config::PathFor("selftest-report.txt"));
    }

    LOG_INFO("ClosedRGB starting..." << (HardwareOutput::Enabled()
                                          ? " Hardware output ON."
                                          : " Dry run (use --live to send to hardware)."));

    DeviceManager manager;
    manager.DetectDevices();

    if (manager.LoadDefaults()) {
        manager.ApplyDefaults();
    }
    ApplyRequests(manager, requests);

    manager.ListDevices();
    PrintHelp();

    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) break;

        const std::vector<std::string> t = Tokenize(line);
        if (t.empty()) continue;
        const std::string& cmd = t[0];

        try {
            if (cmd == "quit" || cmd == "exit") break;
            else if (cmd == "help") PrintHelp();
            else if (cmd == "list") manager.ListDevices();
            else if (cmd == "effects") std::cout << EffectNames() << "\n";
            else if (cmd == "detect") {
                manager.DetectDevices();
                manager.ListDevices();
            }
            else if (cmd == "save") manager.SaveDefaults();
            else if (cmd == "load") {
                if (manager.LoadDefaults()) {
                    manager.ApplyDefaults();
                }
            }
            else if (cmd == "screen") {
                for (const auto& d : manager.GetDevices()) {
                    if (auto* lcd = dynamic_cast<RyujinLCDController*>(d.get())) {
                        lcd->UpdateScreen();
                        LOG_INFO("Ryujin screen frame rendered (" << lcd->GetLastFrame().size()
                                 << " bytes; preview only, use --lcd-mode stream for the live screen)");
                    }
                }
            }
            else if (cmd == "status") {
                bool any = false;
                for (const auto& d : manager.GetDevices()) {
                    if (auto* c = dynamic_cast<CorsairCommanderCoreXT*>(d.get())) {
                        any = true;
                        auto st = c->GetStatus();
                        std::cout << c->GetName() << ": "
                                  << (c->IsSimulated() ? "simulated"
                                      : st.safetyTripped ? "SAFETY STOP (hardware mode)"
                                      : st.live ? "live " + st.firmware +
                                                      (st.fansAtMax ? ", fans fixed 100%" : "")
                                      : "not live") << "\n";
                        for (size_t i = 0; i < st.fanRpm.size(); ++i) {
                            std::cout << "  Fan " << (i + 1) << ": " << st.fanRpm[i] << " RPM\n";
                        }
                        for (size_t i = 0; i < st.probeTempsC.size(); ++i) {
                            if (st.probeTempsC[i] == st.probeTempsC[i]) {
                                std::cout << "  Probe " << (i + 1) << ": " << st.probeTempsC[i] << " C\n";
                            }
                        }
                        if (!st.lastError.empty()) std::cout << "  Last error: " << st.lastError << "\n";
                    }
                }
                for (const auto& d : manager.GetDevices()) {
                    if (auto* g = dynamic_cast<GigabyteIT5711*>(d.get())) {
                        any = true;
                        auto st = g->GetStatus();
                        std::cout << g->GetName() << ": "
                                  << (g->IsSimulated() ? "simulated"
                                      : st.live ? "live " + st.productName + " firmware " + st.firmware +
                                                      " (ARGB headers, I/O cover, chipset)"
                                      : "not live") << "\n";
                        if (!st.lastColor.empty()) std::cout << "  Last colour: " << st.lastColor << "\n";
                        if (!st.lastError.empty()) std::cout << "  Last error: " << st.lastError << "\n";
                    }
                }
                if (!any) std::cout << "No Commander Core XT or Gigabyte IT5711 detected.\n";
            }
            else if (cmd == "effect") CmdEffect(manager, t);
            else if (cmd == "profile") CmdProfile(manager, t);
            else if (cmd == "color") CmdColor(manager, t);
            else if (cmd == "hex") CmdHex(manager, t);
            else LOG_WARN("Unknown command. Type 'help'.");
        } catch (const std::exception& ex) {
            // Last-resort guard so one bad command never ends the session.
            LOG_ERROR("Command failed: " << ex.what());
        }
    }

    LOG_INFO("Exiting.");
    return 0;
}
