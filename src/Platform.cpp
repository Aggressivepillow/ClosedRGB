#include "Platform.h"
#include "Logger.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace Platform {

bool IsElevated() {
#ifdef _WIN32
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elevation;
        DWORD size = sizeof(TOKEN_ELEVATION);
        if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)) {
            elevated = elevation.TokenIsElevated;
        }
        CloseHandle(token);
    }
    return elevated != FALSE;
#else
    // On Linux, check if effective UID is 0
    return geteuid() == 0;
#endif
}

void Initialize() {
    if (IsElevated()) {
        LOG_INFO("Running with elevated privileges.");
    } else {
        LOG_WARN("Not running elevated. SMBus devices may not be accessible.");
    }

    // TODO: Initialize SMBus / PawnIO here when ready
}

} // namespace Platform
