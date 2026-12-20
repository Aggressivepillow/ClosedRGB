#pragma once

#include "controllers/HidTransport.h"
#include "controllers/RyujinIIProtocol.h"
#include "controllers/UsbBulk.h"
#include "sensors/HostSensors.h"

#include <ctime>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// 320x240 pictures for the Ryujin screen, RGB888 rows top to bottom.
class Canvas {
public:
    static constexpr int W = RyujinII::kStreamWidth;
    static constexpr int H = RyujinII::kStreamHeight;
    Canvas() : px_(static_cast<size_t>(W) * H * 3, 0) {}

    void Fill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b);
    void VerticalGradient(uint32_t top, uint32_t bottom);  // 0xRRGGBB
    // Built-in 5x7 font: A-Z, 0-9, space . : - % / and '*' (degree sign),
    // drawn `scale` times bigger. Lower case is drawn as upper case.
    void Text(int x, int y, const std::string& text, int scale, uint8_t r, uint8_t g, uint8_t b);
    static int TextWidth(const std::string& text, int scale);
    // Text with a soft neon glow of colour `glow` around it.
    void GlowText(int x, int y, const std::string& text, int scale, uint32_t colour, uint32_t glow);
    // Mix `rgb` into a rectangle with weight `alpha` (0..255).
    void Blend(int x, int y, int w, int h, uint32_t rgb, int alpha);
    // Multiply a row by `percent` (scanlines).
    void DimRow(int y, int percent);
    // Shift rows [y, y+h) right by dx pixels, wrapping (glitch).
    void ShiftRows(int y, int h, int dx);
    uint32_t At(int x, int y) const;  // 0xRRGGBB, for tests

    const std::vector<uint8_t>& Rgb() const { return px_; }
    // What the cooler takes: BGR888, same pixel order.
    std::vector<uint8_t> Bgr() const;

private:
    std::vector<uint8_t> px_;
};

// The stream test picture: theme gradient, CPU / GPU temperatures, a frame
// counter and red / green / blue bars (to check the colour order).
Canvas TestCard(std::optional<float> cpuC, std::optional<float> gpuC, int frame);

// The default live screen: CPU temperature, clock speed and usage (the
// owner's choice), in a neon "cyberpunk" HUD style on black. `frame` drives
// the small animations (scan sweep, blinking cursor, an occasional glitch);
// the screen is sent twice a second.
Canvas StatsScreen(const HostReadings& host, const std::tm& now, int frame = 0);

// Live picture stream to a Ryujin (see RyujinIIProtocol.h). HID frames go
// through AllowedFrame(); the bulk endpoint gets only whole 230400-byte frames.
class RyujinStream {
public:
    RyujinStream(std::unique_ptr<HidTransport> hid, std::unique_ptr<BulkOut> bulk);

    // Switch the screen to live-stream mode. `log` gets the replies.
    bool Start(std::string& log);
    struct Options {
        bool announce = true;   // EC 7F 03 <size> before the frame
        int eventWaitMs = 0;    // after each chunk, wait this long for an EE event
    };
    // Send one BGR888 frame (exactly kStreamFrameBytes). With `trace`, notes
    // replies, events and where a failure happened.
    bool SendFrame(const std::vector<uint8_t>& bgr) { return SendFrame(bgr, Options{}, nullptr); }
    bool SendFrame(const std::vector<uint8_t>& bgr, const Options& opt, std::string* trace);
    // Back to the ROG animation (stored on the cooler). False if the cooler
    // did not take the command.
    bool Stop(std::string& log);

    int Chunks() const { return chunks_; }

private:
    bool SendHid(const std::vector<uint8_t>& frame, std::string* log, int replyMs = 300);
    // Read pending input reports for up to `ms` and describe them.
    std::string Drain(int ms, int maxReports = 4);
    std::unique_ptr<HidTransport> hid_;
    std::unique_ptr<BulkOut> bulk_;
    int chunks_ = 0;
};
