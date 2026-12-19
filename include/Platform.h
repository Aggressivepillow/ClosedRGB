#pragma once

#include <string>

namespace Platform {

// Returns true if the process is running with administrator / root privileges.
// Useful because SMBus access on Windows requires elevation.
bool IsElevated();

// Platform-specific initialization (e.g. loading SMBus drivers).
// Call once at startup.
void Initialize();

} // namespace Platform
