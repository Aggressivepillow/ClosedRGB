#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <map>

// Free font support with TTF loading.
// Real implementation can use FreeType or a lightweight TTF rasterizer.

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
    std::string license;
    std::string url;
    std::string fileName;   // e.g. "Roboto-Regular.ttf"
};

class FontLoader {
public:
    static std::vector<FreeFontInfo> GetAvailableFonts();
    static std::string GetFontName(FreeFont font);

    // Attempt to load a TTF from assets/fonts/.
    // Returns true if the file exists and was loaded (stub for now).
    static bool LoadFont(FreeFont font);

    // Render a character. Uses loaded font data if available, otherwise falls back to block.
    static std::vector<uint8_t> RenderChar(FreeFont font, char c, int size, uint8_t r, uint8_t g, uint8_t b);

    static bool IsLoaded(FreeFont font);

private:
    static std::map<FreeFont, bool> loaded_;
};
