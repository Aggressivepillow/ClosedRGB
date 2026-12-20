#pragma once

#include <cstdint>
#include <string>
#include <sstream>
#include <iomanip>

struct Color {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    Color() = default;
    Color(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}

    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Color& o) const { return !(*this == o); }

    // Parse "#RRGGBB", "RRGGBB", "#RGB" or "RGB" (case-insensitive).
    // Returns false and leaves `out` unchanged on any other input.
    static bool TryParseHex(const std::string& text, Color& out) {
        std::string hex = (!text.empty() && text[0] == '#') ? text.substr(1) : text;
        if (hex.size() != 3 && hex.size() != 6) return false;

        auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };

        int v[6];
        for (size_t i = 0; i < hex.size(); ++i) {
            v[i] = nibble(hex[i]);
            if (v[i] < 0) return false;
        }

        if (hex.size() == 3) {
            out = Color(static_cast<uint8_t>(v[0] * 17),
                        static_cast<uint8_t>(v[1] * 17),
                        static_cast<uint8_t>(v[2] * 17));
        } else {
            out = Color(static_cast<uint8_t>(v[0] * 16 + v[1]),
                        static_cast<uint8_t>(v[2] * 16 + v[3]),
                        static_cast<uint8_t>(v[4] * 16 + v[5]));
        }
        return true;
    }

    // Lenient wrapper: returns black for invalid input. Prefer TryParseHex
    // when the caller can report the error.
    static Color FromHex(const std::string& hex) {
        Color c;
        TryParseHex(hex, c);
        return c;
    }

    std::string ToHex() const {
        std::stringstream ss;
        ss << "#" << std::hex << std::setfill('0')
           << std::setw(2) << static_cast<int>(r)
           << std::setw(2) << static_cast<int>(g)
           << std::setw(2) << static_cast<int>(b);
        return ss.str();
    }
};
