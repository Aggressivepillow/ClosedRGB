#include "FontLoader.h"

std::vector<FreeFontInfo> FontLoader::GetAvailableFonts() {
    return {
        {FreeFont::Roboto, "Roboto", "Apache 2.0", "https://fonts.google.com/specimen/Roboto"},
        {FreeFont::OpenSans, "Open Sans", "OFL", "https://fonts.google.com/specimen/Open+Sans"},
        {FreeFont::NotoSans, "Noto Sans", "OFL", "https://fonts.google.com/specimen/Noto+Sans"},
        {FreeFont::SourceCodePro, "Source Code Pro", "OFL", "https://fonts.google.com/specimen/Source+Code+Pro"},
        {FreeFont::Inter, "Inter", "OFL", "https://fonts.google.com/specimen/Inter"},
        {FreeFont::JetBrainsMono, "JetBrains Mono", "OFL", "https://www.jetbrains.com/lp/mono/"}
    };
}

std::string FontLoader::GetFontName(FreeFont font) {
    for (const auto& f : GetAvailableFonts()) {
        if (f.id == font) return f.name;
    }
    return "Unknown";
}

std::vector<uint8_t> FontLoader::RenderChar(FreeFont font, char c, int size, uint8_t r, uint8_t g, uint8_t b) {
    // Stub: returns a small filled block.
    // Real version would rasterize the TTF glyph.
    int w = size;
    int h = size;
    std::vector<uint8_t> bitmap(w * h * 3, 0);
    if (c == ' ') return bitmap;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = (y * w + x) * 3;
            bitmap[idx] = r;
            bitmap[idx + 1] = g;
            bitmap[idx + 2] = b;
        }
    }
    return bitmap;
}
