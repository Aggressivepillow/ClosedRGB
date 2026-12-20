#include "FontLoader.h"
#include <fstream>

std::map<FreeFont, bool> FontLoader::loaded_;

std::vector<FreeFontInfo> FontLoader::GetAvailableFonts() {
    return {
        {FreeFont::Roboto, "Roboto", "Apache 2.0", "https://fonts.google.com/specimen/Roboto", "Roboto-Regular.ttf"},
        {FreeFont::OpenSans, "Open Sans", "OFL", "https://fonts.google.com/specimen/Open+Sans", "OpenSans-Regular.ttf"},
        {FreeFont::NotoSans, "Noto Sans", "OFL", "https://fonts.google.com/specimen/Noto+Sans", "NotoSans-Regular.ttf"},
        {FreeFont::SourceCodePro, "Source Code Pro", "OFL", "https://fonts.google.com/specimen/Source+Code+Pro", "SourceCodePro-Regular.ttf"},
        {FreeFont::Inter, "Inter", "OFL", "https://fonts.google.com/specimen/Inter", "Inter-Regular.ttf"},
        {FreeFont::JetBrainsMono, "JetBrains Mono", "OFL", "https://www.jetbrains.com/lp/mono/", "JetBrainsMono-Regular.ttf"}
    };
}

std::string FontLoader::GetFontName(FreeFont font) {
    for (const auto& f : GetAvailableFonts()) {
        if (f.id == font) return f.name;
    }
    return "Unknown";
}

bool FontLoader::LoadFont(FreeFont font) {
    // Stub: check if the TTF file exists in assets/fonts/
    // Real implementation would parse the TTF and cache glyph bitmaps.
    std::string path = "assets/fonts/";
    for (const auto& info : GetAvailableFonts()) {
        if (info.id == font) {
            path += info.fileName;
            break;
        }
    }

    std::ifstream file(path, std::ios::binary);
    bool exists = file.good();
    loaded_[font] = exists;
    return exists;
}

bool FontLoader::IsLoaded(FreeFont font) {
    auto it = loaded_.find(font);
    return it != loaded_.end() && it->second;
}

std::vector<uint8_t> FontLoader::RenderChar(FreeFont /*font*/, char c, int size, uint8_t r, uint8_t g, uint8_t b) {
    // Stub: always returns a filled block for now.
    // When a real TTF is loaded, this would rasterize the actual glyph.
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
