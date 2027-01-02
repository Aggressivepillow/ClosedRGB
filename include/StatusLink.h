#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "controllers/CorsairCommanderCoreXT.h"
#include "sensors/HostSensors.h"

// What the background copy reads off the PC, for Dreamview (a separate program on the same PC) to show:
// temperatures, the Commander's fan speeds and probes, and the picture of the live cooler screen.
// A named block of memory, filled only while Dreamview says it is looking (its mutex
// Local\DreamviewWatching). Nothing goes over a network or to disk, and nothing is read back from it.
//
// Block (little-endian): "CRST", u32 version (1), u64 GetTickCount64 of the write, u32 sequence (odd
// while writing), u32 length of the text, u32 1 if there is a picture. At 28 the text, "key=value"
// lines. At 4096 the picture, 320x240 RGB888.
namespace StatusLink {
constexpr std::size_t kTextAt = 28;
constexpr std::size_t kFrameAt = 4096;
constexpr std::size_t kFrameSize = 320 * 240 * 3;
constexpr std::size_t kSize = kFrameAt + kFrameSize;

// The text. `commander` may be null (none found).
std::string Text(const HostReadings& host, const CorsairCommanderCoreXT::Status* commander);

// True while Dreamview is showing these readings (always false off Windows).
bool Watched();

class Publisher {
public:
    Publisher() = default;
    ~Publisher();
    Publisher(const Publisher&) = delete;
    Publisher& operator=(const Publisher&) = delete;
    // Does nothing off Windows. A picture of the wrong size is left out.
    void Write(const std::string& text, const std::vector<std::uint8_t>& rgb);

private:
    void* map_ = nullptr;
    std::uint8_t* view_ = nullptr;
    std::uint32_t sequence_ = 0;
};
}  // namespace StatusLink
