#pragma once

// Global switch for sending real commands to hardware. Off by default, so a
// fresh build only detects devices and logs what it would send ("dry run").
// CLI: --live. GUI: "Send to hardware" checkbox.
namespace HardwareOutput {
bool Enabled();
void SetEnabled(bool enabled);
}
