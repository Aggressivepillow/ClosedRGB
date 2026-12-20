#include "HardwareOutput.h"
#include <atomic>

namespace {
std::atomic<bool> g_enabled{false};
std::atomic<bool> g_lightingPaused{false};
}  // namespace

namespace HardwareOutput {
bool Enabled() { return g_enabled.load(); }
void SetEnabled(bool enabled) { g_enabled.store(enabled); }
bool LightingEnabled() { return g_enabled.load() && !g_lightingPaused.load(); }
void SetLightingPaused(bool paused) { g_lightingPaused.store(paused); }
bool LightingPaused() { return g_lightingPaused.load(); }
}  // namespace HardwareOutput
