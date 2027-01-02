#include "StatusLink.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>

#ifdef _WIN32
#include <windows.h>
#include <sddl.h>
#endif

namespace {
std::string OneDecimal(float v) {
    const long tenths = std::lround(v * 10.0f);
    const long a = tenths < 0 ? -tenths : tenths;
    return (tenths < 0 ? "-" : "") + std::to_string(a / 10) + "." + std::to_string(a % 10);
}
}  // namespace

namespace StatusLink {
std::string Text(const HostReadings& host, const CorsairCommanderCoreXT::Status* commander) {
    std::string out;
    auto line = [&out](const std::string& key, const std::string& value) { out += key + "=" + value + "\n"; };
    if (host.cpuC) line("cpu", OneDecimal(*host.cpuC));
    if (host.gpuC) line("gpu", OneDecimal(*host.gpuC));
    if (commander) {
        line("commander.live", commander->live ? "1" : "0");
        line("commander.safety", commander->safetyTripped ? "1" : "0");
        line("commander.max", commander->fansAtMax ? "1" : "0");
        for (std::size_t i = 0; i < commander->fanRpm.size(); ++i) {
            if (i < commander->fanConnected.size() && !commander->fanConnected[i]) continue;
            line("fan." + std::to_string(i + 1), std::to_string(commander->fanRpm[i]));
        }
        for (std::size_t i = 0; i < commander->probeTempsC.size(); ++i) {
            if (std::isnan(commander->probeTempsC[i])) continue;
            line("probe." + std::to_string(i + 1), OneDecimal(commander->probeTempsC[i]));
        }
        if (!commander->lastError.empty()) {
            std::string error = commander->lastError;
            std::replace(error.begin(), error.end(), '\n', ' ');
            line("commander.error", error);
        }
    }
    return out;
}

#ifdef _WIN32
bool Watched() {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\DreamviewWatching");
    if (!h) return false;
    CloseHandle(h);
    return true;
}

Publisher::~Publisher() {
    if (view_) UnmapViewOfFile(view_);
    if (map_) CloseHandle(map_);
}

void Publisher::Write(const std::string& text, const std::vector<std::uint8_t>& rgb) {
    if (!view_) {
        // This program is elevated and Dreamview is not, so say who may read: the person at the PC, and only read.
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, FALSE};
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;SY)(A;;GA;;;BA)(A;;GR;;;IU)",
                                                                  SDDL_REVISION_1, &sa.lpSecurityDescriptor, nullptr))
            return;
        map_ = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, static_cast<DWORD>(kSize),
                                  L"Local\\ClosedRGB_Status");
        LocalFree(sa.lpSecurityDescriptor);
        if (!map_) return;
        view_ = static_cast<std::uint8_t*>(MapViewOfFile(map_, FILE_MAP_WRITE, 0, 0, kSize));
        if (!view_) {  // somebody else's smaller block of the same name
            CloseHandle(map_);
            map_ = nullptr;
            return;
        }
    }
    auto number = [this](std::size_t at, std::uint64_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) view_[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
    };
    number(16, ++sequence_, 4);
    MemoryBarrier();
    const std::size_t length = (std::min)(text.size(), kFrameAt - kTextAt);
    const bool picture = rgb.size() == kFrameSize;
    std::memcpy(view_, "CRST", 4);
    number(4, 1, 4);
    number(8, GetTickCount64(), 8);
    number(20, length, 4);
    number(24, picture ? 1 : 0, 4);
    std::memcpy(view_ + kTextAt, text.data(), length);
    if (picture) std::memcpy(view_ + kFrameAt, rgb.data(), kFrameSize);
    MemoryBarrier();
    number(16, ++sequence_, 4);
}
#else
bool Watched() { return false; }
Publisher::~Publisher() = default;
void Publisher::Write(const std::string&, const std::vector<std::uint8_t>&) {}
#endif
}  // namespace StatusLink
