#include "Handover.h"

#include <atomic>

#ifdef _WIN32
#include <windows.h>

namespace {
constexpr const wchar_t* kName = L"Local\\ClosedRGB_GUI_Lighting";
HANDLE g_held = nullptr;
}  // namespace

namespace Handover {
void SetGuiHasLighting(bool held) {
    if (held && !g_held) {
        g_held = CreateMutexW(nullptr, FALSE, kName);
    } else if (!held && g_held) {
        CloseHandle(g_held);
        g_held = nullptr;
    }
}

bool GuiHasLighting() {
    // The background runs elevated; it may open the GUI's (lower-integrity)
    // object for SYNCHRONIZE. Any process holding it open keeps it alive.
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, kName);
    if (!h) return false;
    CloseHandle(h);
    return true;
}
}  // namespace Handover

#else

namespace {
std::atomic<bool> g_held{false};
}

namespace Handover {
void SetGuiHasLighting(bool held) { g_held.store(held); }
bool GuiHasLighting() { return g_held.load(); }
}  // namespace Handover

#endif
