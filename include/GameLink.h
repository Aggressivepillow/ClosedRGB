#pragma once

#include <cstddef>
#include <cstdint>

#include "Color.h"

// Colours from a game, sent by Dreamview (a separate program on the same PC).
// Dreamview keeps a small named block of memory; while it is fresh the
// background shows its colour instead of the saved lighting. Nothing goes over
// a network and nothing is saved on a device. If Dreamview stops or crashes,
// the block goes stale or vanishes and the saved lighting returns.
//
// Block (little-endian): "DVPC", u32 version (1), u64 GetTickCount64 of the
// last write (0 = nothing to show), u8 red, green, blue, flags (1 = warning).
namespace GameLink {
constexpr std::size_t kSize = 20;
constexpr std::uint64_t kFreshMs = 2000;
constexpr std::uint8_t kWarning = 1;

struct Signal {
    Color color;
    bool warning = false;  // shown at full strength, not at the device's brightness
};

// False if `data` is not a fresh signal of a known version.
bool Parse(const std::uint8_t* data, std::size_t size, std::uint64_t nowMs, Signal& out);

// Reads Dreamview's block. False when there is none (always, off Windows).
bool Read(Signal& out);

// Tells Dreamview, until this process exits, that signals are followed.
void Announce();
}  // namespace GameLink
