#include "controllers/RyujinStream.h"
#include "Logger.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace {

// 5x7 glyphs, one byte per row, bit 4 = leftmost pixel.
struct Glyph {
    char c;
    uint8_t rows[7];
};
constexpr Glyph kFont[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}, {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}}, {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}}, {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}}, {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}}, {'/', {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}}, {'*', {0x0C, 0x12, 0x12, 0x0C, 0x00, 0x00, 0x00}},
    {' ', {0, 0, 0, 0, 0, 0, 0}},
};
constexpr int kAdvance = 6;  // 5 pixels + 1 gap

const Glyph* Find(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto& g : kFont)
        if (g.c == c) return &g;
    return nullptr;
}

}  // namespace

void Canvas::Fill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(W, x + w), y1 = std::min(H, y + h);
    for (int yy = y0; yy < y1; ++yy) {
        for (int xx = x0; xx < x1; ++xx) {
            const size_t i = (static_cast<size_t>(yy) * W + xx) * 3;
            px_[i] = r;
            px_[i + 1] = g;
            px_[i + 2] = b;
        }
    }
}

void Canvas::VerticalGradient(uint32_t top, uint32_t bottom) {
    for (int y = 0; y < H; ++y) {
        auto mix = [&](int shift) {
            const int a = (top >> shift) & 0xFF, b = (bottom >> shift) & 0xFF;
            return static_cast<uint8_t>(a + (b - a) * y / (H - 1));
        };
        Fill(0, y, W, 1, mix(16), mix(8), mix(0));
    }
}

int Canvas::TextWidth(const std::string& text, int scale) {
    return text.empty() ? 0 : (static_cast<int>(text.size()) * kAdvance - 1) * scale;
}

void Canvas::Text(int x, int y, const std::string& text, int scale, uint8_t r, uint8_t g, uint8_t b) {
    if (scale < 1) scale = 1;
    int cx = x;
    for (char c : text) {
        const Glyph* gl = Find(c);
        if (gl) {
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (gl->rows[row] & (0x10 >> col)) Fill(cx + col * scale, y + row * scale, scale, scale, r, g, b);
        }
        cx += kAdvance * scale;
    }
}

std::vector<uint8_t> Canvas::Bgr() const {
    std::vector<uint8_t> out(px_.size());
    for (size_t i = 0; i + 2 < px_.size(); i += 3) {
        out[i] = px_[i + 2];
        out[i + 1] = px_[i + 1];
        out[i + 2] = px_[i];
    }
    return out;
}

Canvas TestCard(std::optional<float> cpuC, std::optional<float> gpuC, int frame) {
    Canvas c;
    c.VerticalGradient(0x8000FF, 0x40E0D0);  // owner's theme: purple to turquoise
    auto centered = [&](int y, const std::string& t, int scale) {
        c.Text((Canvas::W - Canvas::TextWidth(t, scale)) / 2, y, t, scale, 255, 255, 255);
    };
    auto temp = [](const char* name, std::optional<float> v) {
        char buf[32];
        if (v) std::snprintf(buf, sizeof(buf), "%s %.0f*C", name, static_cast<double>(*v));
        else std::snprintf(buf, sizeof(buf), "%s --", name);
        return std::string(buf);
    };
    centered(12, "CLOSEDRGB", 4);
    centered(62, temp("CPU", cpuC), 5);
    centered(112, temp("GPU", gpuC), 5);
    // Colour-order check: these must look red, green and blue.
    const int bw = Canvas::W / 3;
    c.Fill(0, 170, bw, 44, 255, 0, 0);
    c.Fill(bw, 170, bw, 44, 0, 255, 0);
    c.Fill(2 * bw, 170, Canvas::W - 2 * bw, 44, 0, 0, 255);
    c.Text(bw / 2 - 9, 185, "R", 2, 255, 255, 255);
    c.Text(bw + bw / 2 - 9, 185, "G", 2, 0, 0, 0);
    c.Text(2 * bw + bw / 2 - 9, 185, "B", 2, 255, 255, 255);
    c.Fill(0, 214, Canvas::W, 26, 0, 0, 0);
    centered(220, "FRAME " + std::to_string(frame), 2);
    return c;
}

namespace {

void Bar(Canvas& c, int x, int y, int w, int h, std::optional<float> pct, uint32_t rgb) {
    c.Fill(x, y, w, h, 255, 255, 255);
    c.Fill(x + 1, y + 1, w - 2, h - 2, 25, 25, 30);
    if (!pct) return;
    const float p = std::clamp(*pct, 0.0f, 100.0f);
    c.Fill(x + 1, y + 1, static_cast<int>((w - 2) * p / 100.0f), h - 2, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF,
           rgb & 0xFF);
}

std::string Num(std::optional<float> v, const char* fmt, const char* none = "--") {
    if (!v) return none;
    char buf[24];
    std::snprintf(buf, sizeof(buf), fmt, static_cast<double>(*v));
    return buf;
}

}  // namespace

Canvas StatsScreen(const HostReadings& host, const std::tm& /*now*/) {
    // Owner's first screen (2026-12-20): CPU temperature, clock speed and usage.
    Canvas c;
    c.Fill(0, 0, Canvas::W, Canvas::H, 0, 0, 0);  // black (owner, 2026-12-20)
    auto centered = [&](int y, const std::string& t, int scale, uint8_t r = 255, uint8_t g = 255, uint8_t b = 255) {
        c.Text((Canvas::W - Canvas::TextWidth(t, scale)) / 2, y, t, scale, r, g, b);
    };
    centered(10, "CPU", 3, 0x89, 0xCF, 0xF0);                 // baby blue
    centered(42, Num(host.cpuC, "%.0f*"), 9);                  // temperature, 63 px high
    centered(122, host.cpuMHz ? Num(*host.cpuMHz / 1000.0f, "%.2f GHZ") : std::string("-- GHZ"), 4,
             0x40, 0xE0, 0xD0);                                // turquoise
    Bar(c, 16, 168, Canvas::W - 32, 22, host.cpuLoad, 0x8000FF);
    centered(202, "USAGE " + Num(host.cpuLoad, "%.0f%%"), 3);
    return c;
}

RyujinStream::RyujinStream(std::unique_ptr<HidTransport> hid, std::unique_ptr<BulkOut> bulk)
    : hid_(std::move(hid)), bulk_(std::move(bulk)) {}

bool RyujinStream::SendHid(const std::vector<uint8_t>& frame, std::string* log, int replyMs) {
    if (!hid_ || !RyujinII::AllowedFrame(frame)) return false;
    if (!hid_->Write(frame)) {
        if (log) *log += RyujinII::Hex(frame, 8) + " -> HID write failed\n";
        return false;
    }
    if (log) {
        // Note any reply (the cooler may stop answering once streaming).
        std::vector<uint8_t> reply;
        const int n = hid_->Read(reply, RyujinII::kReportSize, replyMs);
        *log += RyujinII::Hex(frame, 8) + " -> " + (n > 0 ? RyujinII::Hex(reply, 12) : std::string("(no reply)")) +
                "\n";
    }
    return true;
}

std::string RyujinStream::Drain(int ms, int maxReports) {
    std::string out;
    std::vector<uint8_t> r;
    for (int i = 0; i < maxReports; ++i) {
        const int n = hid_ ? hid_->Read(r, RyujinII::kReportSize, i == 0 ? ms : 0) : -1;
        if (n <= 0) break;
        out += (out.empty() ? "" : " | ") + RyujinII::Hex(r, 8);
    }
    return out;
}

bool RyujinStream::Start(std::string& log) { return SendHid(RyujinII::BuildLiveStreamMode(), &log); }

bool RyujinStream::SendFrame(const std::vector<uint8_t>& bgr, const Options& opt, std::string* trace) {
    if (!bulk_ || bgr.size() != RyujinII::kStreamFrameBytes) return false;
    if (opt.announce) {
        // The cooler must answer the announcement (EC 7F ...) before it takes
        // the frame: without waiting, it refused the bulk data after 6 chunks.
        const auto announce = RyujinII::BuildStreamStart();
        if (!RyujinII::AllowedFrame(announce) || !hid_->Write(announce)) {
            if (trace) *trace += "  announce: HID write failed\n";
            return false;
        }
        std::vector<uint8_t> r;
        bool answered = false;
        std::string other;
        for (int i = 0; i < 8 && !answered; ++i) {
            const int n = hid_->Read(r, RyujinII::kReportSize, 500);
            if (n <= 0) break;
            if (r.size() >= 2 && r[0] == RyujinII::kReportId && r[1] == RyujinII::kStreamTransfer) answered = true;
            else other += (other.empty() ? "" : " | ") + RyujinII::Hex(r, 8);
        }
        if (trace) {
            *trace += "  announce -> " + (answered ? RyujinII::Hex(r, 10) : std::string("(no answer)"));
            if (!other.empty()) *trace += "; other: " + other;
            *trace += "\n";
        }
        if (!answered) return false;
    }
    // 4096-byte writes, the last one of exact length (230400 = 56 x 4096 + 1024).
    int events = 0;
    std::string firstEvents;
    for (size_t off = 0, chunk = 0; off < bgr.size(); off += RyujinII::kBulkChunk, ++chunk) {
        const size_t n = std::min(RyujinII::kBulkChunk, bgr.size() - off);
        if (!bulk_->Write(bgr.data() + off, n)) {
            if (trace) {
                *trace += "  chunk " + std::to_string(chunk) + " failed: " + bulk_->LastError();
                const std::string ev = Drain(100, 6);
                *trace += ev.empty() ? "\n" : "; events: " + ev + "\n";
            }
            bulk_->Reset();
            return false;
        }
        ++chunks_;
        if (opt.eventWaitMs > 0) {
            const std::string ev = Drain(opt.eventWaitMs, 1);
            if (!ev.empty()) {
                ++events;
                if (firstEvents.size() < 120) firstEvents += (firstEvents.empty() ? "" : " | ") + ev;
            }
        }
    }
    // Collect the cooler's end-of-frame event (EE 20 ...) so input reports
    // don't pile up.
    const std::string after = Drain(trace ? 50 : 0, 4);
    if (trace) {
        *trace += "  frame complete";
        if (opt.eventWaitMs > 0) *trace += ", " + std::to_string(events) + " events: " + firstEvents;
        if (!after.empty()) *trace += "; after: " + after;
        *trace += "\n";
    }
    return true;
}

bool RyujinStream::Stop(std::string& log) {
    if (SendHid(RyujinII::BuildDefaultAnimation(), &log)) return true;
    // A half-sent frame can leave the cooler waiting for bulk data: clear the
    // endpoint and try once more.
    if (bulk_) bulk_->Reset();
    return SendHid(RyujinII::BuildDefaultAnimation(), &log);
}
