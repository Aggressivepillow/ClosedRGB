#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "Color.h"

// Colours and a level bar from a game, sent by Dreamview (a separate program on the same PC).
// Dreamview keeps a small named block of memory; while it is fresh the
// background shows it instead of the saved lighting. Nothing goes over
// a network and nothing is saved on a device. If Dreamview stops or crashes,
// the block goes stale or vanishes and the saved lighting returns.
//
// Block (little-endian): "DVPC", u32 version (1), u64 GetTickCount64 of the
// last write (0 = nothing to show), u8 red, green, blue, flags, then the RAM
// bar's u8 red, green, blue and level (0-255). Flags: 1 = warning, 2 = the
// colour is set, 4 = the bar is set, 8 = fill the bar from the other end.
namespace GameLink {
constexpr std::size_t kSize = 24;
constexpr std::uint64_t kFreshMs = 2000;
constexpr std::uint8_t kWarning = 1;
constexpr std::uint8_t kHasColor = 2;
constexpr std::uint8_t kHasBar = 4;
constexpr std::uint8_t kTurned = 8;

struct Signal {
    bool hasColor = false;
    Color color;           // for every device
    bool warning = false;  // shown at full strength, not at the device's brightness
    bool hasBar = false;
    Color barColor;        // for the RAM instead, as a level bar
    float level = 0.0f;    // 0-1
    bool turned = false;   // fill from the last LED
};

// The LEDs of a level bar: lit up to `level`, the top one dimmed to its share,
// and never fully empty, so that nothing left still shows.
std::vector<Color> Bar(const Color& color, float level, int leds, bool turned);

// False if `data` is not a fresh signal of a known version.
bool Parse(const std::uint8_t* data, std::size_t size, std::uint64_t nowMs, Signal& out);

// Reads Dreamview's block. False when there is none (always, off Windows).
bool Read(Signal& out);

// Tells Dreamview, until this process exits, that signals are followed.
void Announce();
}  // namespace GameLink
