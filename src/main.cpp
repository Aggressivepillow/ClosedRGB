#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <thread>
#include <string>
#include <vector>

#include "Color.h"
#include "Config.h"
#include "DeviceManager.h"
#include "Effect.h"
#include "Logger.h"
#include "Platform.h"
#include "SelfTest.h"
#include "HardwareOutput.h"
#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/GigabyteIT5711.h"
#include "controllers/RyujinLCDController.h"

#ifdef _WIN32
#include <windows.h>
#endif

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
    std::cout << "  screen                            - Update Ryujin LCD with current stats\n";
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

void OnStopSignal(int) { g_stop = true; }

// Only one background instance at a time (Windows: named mutex). Returns
// false if another one is already running.
bool ClaimSingleInstance() {
#ifdef _WIN32
    HANDLE h = CreateMutexW(nullptr, FALSE, L"Local\\ClosedRGB_Background");
    if (h && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return false;
    }
    // The handle is kept open until the process exits.
    return h != nullptr;
#else
    return true;
#endif
}

// Background mode: restore the saved colours with hardware output on and keep
// them (and any saved effect) running until stopped. Started at login by
// tools/install_startup.ps1. If it is killed, nothing unsafe is left behind:
// the Commander's fan/pump ports are saved as fixed 100% on the device, and
// it returns to its own lighting when keep-alives stop.
int RunBackground() {
    if (!ClaimSingleInstance()) {
        LOG_INFO("Another ClosedRGB background instance is already running.");
        return 0;
    }
    std::signal(SIGINT, OnStopSignal);
    std::signal(SIGTERM, OnStopSignal);
    HardwareOutput::SetEnabled(true);

#ifdef CLOSEDRGB_BACKGROUND_EXE
    // Started at login: give USB devices a moment to finish appearing.
    for (int i = 0; i < 100 && !g_stop; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
#endif

    DeviceManager manager;
    manager.DetectDevices();
    if (!manager.LoadDefaults()) {
        LOG_WARN("No saved colours (run tools/install_startup.bat to choose one). Nothing to restore.");
        return 1;
    }
    manager.ApplyDefaults();
    LOG_INFO("Background mode: saved colours restored. Running until stopped.");
    while (!g_stop) {
        manager.UpdateEffects();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    LOG_INFO("Background mode stopping.");
    HardwareOutput::SetEnabled(false);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool selfTest = false;
#ifdef CLOSEDRGB_BACKGROUND_EXE
    bool background = true;  // ClosedRGB_Background.exe: no console, always background
#else
    bool background = false;
#endif
    bool saveAndExit = false;
    bool haveColor = false;
    Color startColor;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--background") {
            background = true;
        } else if (arg == "--save") {
            saveAndExit = true;
        } else if (arg == "--color") {
            if (i + 1 >= argc || !Color::TryParseHex(argv[i + 1], startColor)) {
                std::cerr << "--color needs a hex colour such as #FFFFFF or #F0F\n";
                return 2;
            }
            haveColor = true;
            ++i;
        } else if (arg == "--verbose" || arg == "-v") {
            LogBuffer::SetMinLevel(LogLevel::Debug);
        } else if (arg == "--live") {
            HardwareOutput::SetEnabled(true);
        } else if (arg == "--selftest") {
            selfTest = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: ClosedRGB_CLI [--verbose] [--live] [--selftest] [--color #RRGGBB [--save]]\n"
                      << "                     [--background]\n"
                      << "  --color    set every device to this colour at start\n"
                      << "  --save     with --color: save it as the default colour and exit\n"
                      << "  --background  restore the saved colours with hardware output on and\n"
                      << "             keep running without a prompt (used at Windows login)\n"
                      << "  --live     send lighting to supported hardware (default: dry run)\n"
                      << "  --selftest run automated checks and print a PASS/FAIL report\n"
                      << "             (with --live it also drives the Commander Core XT)\n"
                      << "  --verbose  show debug log lines\n";
            PrintHelp();
            return 0;
        } else {
            std::cerr << "Unknown option: " << arg << "\n";
            return 2;
        }
    }

    if (saveAndExit && !haveColor) {
        std::cerr << "--save needs --color\n";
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
        // Save the default colour for every device without touching hardware.
        HardwareOutput::SetEnabled(false);
        DeviceManager manager;
        manager.DetectDevices();
        manager.SetAllColor(startColor.r, startColor.g, startColor.b);
        if (!manager.SaveDefaults()) {
            std::cerr << "Could not save the default colour\n";
            return 1;
        }
        LOG_INFO("Saved " << startColor.ToHex() << " as the default colour for all devices.");
        return 0;
    }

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
    if (haveColor) manager.SetAllColor(startColor.r, startColor.g, startColor.b);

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
                                 << " bytes; not sent, LCD protocol not implemented)");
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
