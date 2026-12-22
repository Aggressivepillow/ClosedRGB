#include "Handover.h"

#include "Config.h"

#include <atomic>
#include <chrono>
#include <fstream>

namespace {
const char* kReconnectFile = "reconnect.request";
}

namespace Handover {
bool RequestReconnect() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    std::ofstream out(Config::PathFor(kReconnectFile), std::ios::trunc);
    out << std::chrono::duration_cast<std::chrono::microseconds>(now).count() << "\n";
    out.flush();
    return static_cast<bool>(out);
}

std::string ReconnectToken() {
    std::ifstream in(Config::PathFor(kReconnectFile));
    std::string token;
    // Without its newline the file is still being written: look again later.
    if (!std::getline(in, token) || in.eof()) return "";
    return token;
}
}  // namespace Handover

#ifdef _WIN32
#include <windows.h>

namespace {
constexpr const wchar_t* kGuiName = L"Local\\ClosedRGB_GUI_Lighting";
constexpr const wchar_t* kBackgroundName = L"Local\\ClosedRGB_Background";
HANDLE g_held = nullptr;

bool Exists(const wchar_t* name) {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, name);
    // Access denied also means it exists (made by a copy with more rights).
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    CloseHandle(h);
    return true;
}
}  // namespace

namespace Handover {
void SetGuiHasLighting(bool held) {
    if (held && !g_held) {
        g_held = CreateMutexW(nullptr, FALSE, kGuiName);
    } else if (!held && g_held) {
        CloseHandle(g_held);
        g_held = nullptr;
    }
}

// The background may run elevated; it can open the GUI's (lower-integrity)
// object for SYNCHRONIZE. Any process holding it open keeps it alive.
bool GuiHasLighting() { return Exists(kGuiName); }

bool ClaimBackground() {
    HANDLE h = CreateMutexW(nullptr, FALSE, kBackgroundName);
    if (h && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return false;
    }
    // The handle is kept open until the process exits.
    return h != nullptr;
}

bool BackgroundRunning() { return Exists(kBackgroundName); }
}  // namespace Handover

#else

namespace {
std::atomic<bool> g_held{false};
std::atomic<bool> g_background{false};
}  // namespace

namespace Handover {
void SetGuiHasLighting(bool held) { g_held.store(held); }
bool GuiHasLighting() { return g_held.load(); }
bool ClaimBackground() { return !g_background.exchange(true); }
bool BackgroundRunning() { return g_background.load(); }
}  // namespace Handover

#endif
