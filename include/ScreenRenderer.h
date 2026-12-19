#pragma once

#include "SystemStats.h"
#include <vector>
#include <cstdint>
#include <string>

// Generates a simple stats layout as an RGB frame.
// Target resolution for Ryujin II is typically 320x240 or 480x320 class.
class ScreenRenderer {
public:
    static constexpr int Width = 320;
    static constexpr int Height = 240;

    // Returns RGB888 buffer (Width * Height * 3)
    static std::vector<uint8_t> RenderStats(const SystemStats& stats);

private:
    static void DrawText(std::vector<uint8_t>& frame, int x, int y,
                         const std::string& text, uint8_t r, uint8_t g, uint8_t b);
    static void FillRect(std::vector<uint8_t>& frame, int x, int y, int w, int h,
                         uint8_t r, uint8_t g, uint8_t b);
};
