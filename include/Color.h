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

    static Color FromHex(const std::string& hex) {
        unsigned int value = 0;
        std::stringstream ss;
        ss << std::hex << (hex[0] == '#' ? hex.substr(1) : hex);
        ss >> value;
        return Color((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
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
