#include "GameLink.h"

#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

namespace GameLink {
bool Parse(const std::uint8_t* data, std::size_t size, std::uint64_t nowMs, Signal& out) {
    if (!data || size < kSize || std::memcmp(data, "DVPC", 4) != 0) return false;
    auto number = [data](std::size_t at, int bytes) {
        std::uint64_t v = 0;
        for (int i = 0; i < bytes; ++i) v |= static_cast<std::uint64_t>(data[at + i]) << (8 * i);
        return v;
    };
    if (number(4, 4) != 1) return false;
    const std::uint64_t written = number(8, 8);
    // A write just after `nowMs` was read is still fresh.
    if (written == 0 || (nowMs > written && nowMs - written > kFreshMs) ||
        (written > nowMs && written - nowMs > kFreshMs))
        return false;
    out.color = Color(data[16], data[17], data[18]);
    out.warning = (data[19] & kWarning) != 0;
    return true;
}

#ifdef _WIN32
bool Read(Signal& out) {
    HANDLE map = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\DreamviewPcLights");
    if (!map) return false;
    bool ok = false;
    // Fails if the block is smaller than kSize, so reading stays inside it.
    if (const void* view = MapViewOfFile(map, FILE_MAP_READ, 0, 0, kSize)) {
        std::uint8_t copy[kSize];
        std::memcpy(copy, view, kSize);
        UnmapViewOfFile(view);
        ok = Parse(copy, kSize, GetTickCount64(), out);
    }
    CloseHandle(map);
    return ok;
}

void Announce() {
    // Kept open until the process exits. Dreamview only checks that it exists.
    static HANDLE handle = CreateMutexW(nullptr, FALSE, L"Local\\ClosedRGB_GameLink");
    (void)handle;
}
#else
bool Read(Signal&) { return false; }
void Announce() {}
#endif
}  // namespace GameLink
