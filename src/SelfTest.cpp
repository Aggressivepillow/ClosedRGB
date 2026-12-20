#include "SelfTest.h"

#include "Config.h"
#include "DeviceManager.h"
#include "EffectEngine.h"
#include "HardwareOutput.h"
#include "Logger.h"
#include "Profile.h"
#include "controllers/CorsairCommanderCoreXT.h"
#include "controllers/GigabyteIT5711.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

namespace {

enum class Result { Pass, Fail, Skip };

struct Check {
    std::string name;
    Result result;
    std::string detail;
};

class Report {
public:
    void Add(const std::string& name, Result r, const std::string& detail = "") {
        checks_.push_back({name, r, detail});
    }
    void Expect(const std::string& name, bool ok, const std::string& detail = "") {
        Add(name, ok ? Result::Pass : Result::Fail, detail);
    }
    int Failures() const {
        int n = 0;
        for (const auto& c : checks_) n += (c.result == Result::Fail);
        return n;
    }
    std::string Text() const {
        std::ostringstream os;
        int pass = 0, fail = 0, skip = 0;
        os << "ClosedRGB self-test\n===================\n";
        for (const auto& c : checks_) {
            const char* tag = c.result == Result::Pass ? "PASS" : c.result == Result::Fail ? "FAIL" : "SKIP";
            os << "[" << tag << "] " << c.name;
            if (!c.detail.empty()) os << " - " << c.detail;
            os << "\n";
            pass += (c.result == Result::Pass);
            fail += (c.result == Result::Fail);
            skip += (c.result == Result::Skip);
        }
        os << "-------------------\n" << pass << " passed, " << fail << " failed, " << skip << " skipped\n"
           << (fail == 0 ? "RESULT: PASS\n" : "RESULT: FAIL\n");
        return os.str();
    }

private:
    std::vector<Check> checks_;
};

template <typename Pred>
bool WaitFor(Pred pred, std::chrono::milliseconds timeout) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < end) {
        if (pred()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return pred();
}

void SoftwareChecks(Report& r, DeviceManager& mgr) {
    r.Expect("Devices registered", !mgr.GetDevices().empty(),
             std::to_string(mgr.GetDevices().size()) + " device(s)");

    // Effect engine produces changing output.
    EffectEngine engine;
    engine.SetEffect(EffectManager::Create(EffectType::Spectrum, Color(255, 255, 255), 5.0f));
    Color a = engine.Update();
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    Color b = engine.Update();
    r.Expect("Effect engine animates", a != b);

    // Profile round trip in a temp folder (never touches real settings).
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir = fs::temp_directory_path(ec) / "closedrgb_selftest";
    fs::create_directories(dir, ec);
    const std::string path = (dir / "selftest.profile").string();
    Profile p;
    p.name = "SelfTest";
    p.devices.push_back({"Device, with comma", Color(1, 2, 3),
                         EffectManager::Create(EffectType::Breathing, Color(4, 5, 6), 2.0f)});
    Profile back;
    const bool ok = ProfileManager::Save(path, p) && ProfileManager::Load(path, back) &&
                    back.devices.size() == 1 && back.devices[0].deviceName == "Device, with comma" &&
                    back.devices[0].effect.type == EffectType::Breathing &&
                    back.devices[0].effect.color == Color(4, 5, 6);
    r.Expect("Profile save/load round trip", ok);
    fs::remove_all(dir, ec);
}

void CorsairChecks(Report& r, DeviceManager& mgr, bool live) {
    CorsairCommanderCoreXT* xt = nullptr;
    int index = -1;
    const auto& devices = mgr.GetDevices();
    for (size_t i = 0; i < devices.size(); ++i) {
        if (auto* c = dynamic_cast<CorsairCommanderCoreXT*>(devices[i].get())) {
            xt = c;
            index = static_cast<int>(i);
        }
    }

    if (!xt) {
        r.Add("Commander Core XT detected", live ? Result::Fail : Result::Skip, "not found on USB");
        return;
    }
    if (xt->IsSimulated()) {
        r.Add("Commander Core XT detected", Result::Skip, "built without hidapi (simulated)");
        return;
    }
    r.Add("Commander Core XT detected", Result::Pass);
    if (!live) {
        r.Add("Commander Core XT hardware checks", Result::Skip, "run with --live to drive the device");
        return;
    }

    HardwareOutput::SetEnabled(true);
    mgr.SetColor(index, 255, 0, 0);
    const bool connected = WaitFor([&] { return xt->GetStatus().live || xt->GetStatus().safetyTripped; },
                                   std::chrono::seconds(4));
    auto st = xt->GetStatus();
    r.Expect("Connect and enter software mode", connected && st.live,
             st.live ? "firmware " + st.firmware : st.lastError);
    if (!st.live) {
        HardwareOutput::SetEnabled(false);
        return;
    }

    r.Expect("All pump/fan ports fixed at 100%", st.fansAtMax);

    // Ports may hold fans or a pump (the owner's D5 pump is on one), so name
    // them by port number rather than calling everything a fan.
    int spinning = 0, connectedPorts = 0;
    std::string ports;
    for (size_t i = 0; i < st.fanRpm.size(); ++i) {
        const bool conn = i < st.fanConnected.size() ? st.fanConnected[i] : st.fanRpm[i] > 0;
        if (!conn) continue;
        connectedPorts += 1;
        spinning += (st.fanRpm[i] > 0);
        ports += (ports.empty() ? "" : ", ") + std::string("port ") + std::to_string(i + 1) + ": " +
                 std::to_string(st.fanRpm[i]) + " RPM";
    }
    r.Expect("Connected pump/fan ports are spinning", connectedPorts > 0 && spinning == connectedPorts,
             std::to_string(spinning) + "/" + std::to_string(connectedPorts) + " spinning" +
                 (ports.empty() ? std::string() : " (" + ports + ")"));

    std::string temps;
    for (float t : st.probeTempsC) {
        if (t == t) temps += (temps.empty() ? "" : ", ") + std::to_string(t).substr(0, 4) + " C";
    }
    r.Add("Temperature probe", temps.empty() ? Result::Skip : Result::Pass,
          temps.empty() ? "no probe reading" : temps);

    // Visual: watch the pump/fan LEDs change colour.
    const Color seq[] = {Color(0, 255, 0), Color(0, 0, 255), Color(255, 255, 255)};
    for (const Color& c : seq) {
        mgr.SetColor(index, c.r, c.g, c.b);
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
    // Long enough for a keep-alive and a poll to happen in the background.
    std::this_thread::sleep_for(std::chrono::seconds(4));
    st = xt->GetStatus();
    r.Expect("Stays live through colour changes, keep-alive and polling",
             st.live && !st.safetyTripped, st.lastError);
    r.Expect("No safety stop", !st.safetyTripped);

    HardwareOutput::SetEnabled(false);
    xt->Tick();
    st = xt->GetStatus();
    r.Expect("Returns to hardware mode when output is turned off", !st.live);
}

void GigabyteChecks(Report& r, DeviceManager& mgr, bool live) {
    GigabyteIT5711* mb = nullptr;
    int index = -1;
    const auto& devices = mgr.GetDevices();
    for (size_t i = 0; i < devices.size(); ++i) {
        if (auto* g = dynamic_cast<GigabyteIT5711*>(devices[i].get())) {
            mb = g;
            index = static_cast<int>(i);
        }
    }
    if (!mb) {
        r.Add("Gigabyte IT5711 detected", live ? Result::Fail : Result::Skip,
              "not found, or its lighting interface was not found (see the log above)");
        return;
    }
    if (mb->IsSimulated()) {
        r.Add("Gigabyte IT5711 detected", Result::Skip, "built without hidapi (simulated)");
        return;
    }
    r.Add("Gigabyte IT5711 detected", Result::Pass);
    if (!live) {
        r.Add("Gigabyte IT5711 hardware checks", Result::Skip, "run with --live to drive the board");
        return;
    }

    // Visual: the ARGB header lights, I/O cover and chipset go red, green, blue, white.
    HardwareOutput::SetEnabled(true);
    mgr.SetColor(index, 255, 0, 0);
    const bool opened = WaitFor([&] { return mb->GetStatus().live || !mb->GetStatus().lastError.empty(); },
                                std::chrono::seconds(3));
    auto st = mb->GetStatus();
    r.Expect("Motherboard controller answers", opened && st.live,
             st.live ? st.productName + ", firmware " + st.firmware : st.lastError);
    if (!st.live) {
        HardwareOutput::SetEnabled(false);
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    const Color seq[] = {Color(0, 255, 0), Color(0, 0, 255), Color(255, 255, 255)};
    for (const Color& c : seq) {
        mgr.SetColor(index, c.r, c.g, c.b);
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
    st = mb->GetStatus();
    r.Expect("Motherboard accepted all 4 colours", st.live && st.colorsSent >= 4 &&
                                                      st.lastColor == Color(255, 255, 255).ToHex(),
             std::to_string(st.colorsSent) + " sent" + (st.lastError.empty() ? "" : "; " + st.lastError));
    HardwareOutput::SetEnabled(false);
    mb->Tick();
}

} // namespace

int RunSelfTest(bool live, std::ostream& out, const std::string& reportPath) {
    Report r;
    out << "Running self-test" << (live ? " (LIVE: the pump lights, then the motherboard lights (ARGB headers, I/O cover, chipset), will flash red, green, blue, white)"
                                        : " (dry run)") << "...\n";

    DeviceManager mgr;
    mgr.DetectDevices();
    SoftwareChecks(r, mgr);
    CorsairChecks(r, mgr, live);
    GigabyteChecks(r, mgr, live);

    const std::string text = r.Text();
    out << "\n" << text;
    if (!reportPath.empty()) {
        std::ofstream f(reportPath);
        if (f) {
            f << text;
            out << "Report saved to " << reportPath << "\n";
        }
    }
    return r.Failures() == 0 ? 0 : 1;
}
