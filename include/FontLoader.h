#pragma once

#include <string>
#include <vector>
#include <cstdint>

// Simple free font support.
// Real implementation can load TTF/OTF files (e.g. from Google Fonts).
// Current version provides named free fonts and a stub renderer.

enum class FreeFont {
    Roboto,
    OpenSans,
    NotoSans,
    SourceCodePro,
    Inter,
    JetBrainsMono
};

struct FreeFontInfo {
    FreeFont id;
    std::string name;
    std::string license;   // e.g. "Apache 2.0", "OFL"
    std::string url;       // Google Fonts or similar
};

class FontLoader {
public:
    static std::vector<FreeFontInfo> GetAvailableFonts();
    static std::string GetFontName(FreeFont font);

    // Stub: returns a simple bitmap for a character.
    // Replace with real TTF rasterization later (FreeType or similar).
    static std::vector<uint8_t> RenderChar(FreeFont font, char c, int size, uint8_t r, uint8_t g, uint8_t b);
};
