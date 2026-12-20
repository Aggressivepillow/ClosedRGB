#include "Platform.h"
#include "Logger.h"

#include <cstdlib>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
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
        LOG_INFO("Not running elevated: RAM lighting (SMBus) is unavailable, everything else works.");
    }
    LOG_INFO("Settings folder: " << GetConfigDir());
}

static std::string EnvOrEmpty(const char* name) {
    const char* v = std::getenv(name);  // NOLINT: read-only use
    return (v && *v) ? std::string(v) : std::string();
}

std::string GetConfigDir() {
    namespace fs = std::filesystem;

    fs::path dir;
    std::string overrideDir = EnvOrEmpty("CLOSEDRGB_CONFIG_DIR");
    if (!overrideDir.empty()) {
        dir = overrideDir;
    } else {
#ifdef _WIN32
        std::string appData = EnvOrEmpty("APPDATA");
        if (!appData.empty()) dir = fs::path(appData) / "ClosedRGB";
#else
        std::string xdg = EnvOrEmpty("XDG_CONFIG_HOME");
        std::string home = EnvOrEmpty("HOME");
        if (!xdg.empty()) dir = fs::path(xdg) / "ClosedRGB";
        else if (!home.empty()) dir = fs::path(home) / ".config" / "ClosedRGB";
#endif
    }

    if (dir.empty()) return ".";

    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec && !fs::is_directory(dir)) return ".";
    return dir.string();
}

} // namespace Platform
