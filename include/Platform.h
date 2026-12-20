#pragma once

#include <string>

namespace Platform {

// Returns true if the process is running with administrator / root privileges.
// Useful because SMBus access on Windows requires elevation.
bool IsElevated();

// Platform-specific initialization (e.g. loading SMBus drivers).
// Call once at startup.
void Initialize();

// Per-user folder for settings, created on first use:
//   Windows: %APPDATA%\ClosedRGB
//   Linux:   $XDG_CONFIG_HOME/ClosedRGB or ~/.config/ClosedRGB
// The CLOSEDRGB_CONFIG_DIR environment variable overrides both.
// Falls back to the current directory if the folder cannot be created.
std::string GetConfigDir();

} // namespace Platform
