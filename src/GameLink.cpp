#include "GameLink.h"

#include <algorithm>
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
    const std::uint8_t flags = data[19];
    out.hasColor = (flags & kHasColor) != 0;
    out.color = Color(data[16], data[17], data[18]);
    out.warning = (flags & kWarning) != 0;
    out.hasBar = (flags & kHasBar) != 0;
    out.barColor = Color(data[20], data[21], data[22]);
    out.level = data[23] / 255.0f;
    out.turned = (flags & kTurned) != 0;
    return true;
}

std::vector<Color> Bar(const Color& color, float level, int leds, bool turned) {
    std::vector<Color> out(static_cast<std::size_t>(std::max(leds, 1)));
    const float filled = std::min(std::max(level, 0.0f), 1.0f) * out.size();
    for (std::size_t i = 0; i < out.size(); ++i) {
        float share = std::min(std::max(filled - i, 0.0f), 1.0f);
        if (i == 0) share = std::max(share, 0.25f);
        out[i] = Color(static_cast<std::uint8_t>(color.r * share + 0.5f),
                       static_cast<std::uint8_t>(color.g * share + 0.5f),
                       static_cast<std::uint8_t>(color.b * share + 0.5f));
    }
    if (turned) std::reverse(out.begin(), out.end());
    return out;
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
