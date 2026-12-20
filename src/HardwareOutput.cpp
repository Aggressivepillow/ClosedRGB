#include "HardwareOutput.h"
#include <atomic>

namespace {
std::atomic<bool> g_enabled{false};
}

namespace HardwareOutput {
bool Enabled() { return g_enabled.load(); }
void SetEnabled(bool enabled) { g_enabled.store(enabled); }
}
