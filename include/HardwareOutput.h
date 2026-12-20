#pragma once

// Global switch for sending real commands to hardware. Off by default, so a
// fresh build only detects devices and logs what it would send ("dry run").
// CLI: --live. GUI: "Send to hardware" checkbox.
namespace HardwareOutput {
bool Enabled();
void SetEnabled(bool enabled);

// USB lighting controllers (Commander Core XT, Gigabyte IT5711) check this
// instead: Enabled() and not paused. The background pauses them while the
// GUI sends lighting itself (see Handover.h); RAM and the Ryujin screen stay
// with the background.
bool LightingEnabled();
void SetLightingPaused(bool paused);
bool LightingPaused();
}  // namespace HardwareOutput
