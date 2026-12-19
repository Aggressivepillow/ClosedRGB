# Free Fonts

ClosedRGB can use free, open-source fonts for the Ryujin screen.

## Included Fonts

| Font              | License     | Source                                      |
|-------------------|-------------|---------------------------------------------|
| Roboto            | Apache 2.0  | https://fonts.google.com/specimen/Roboto    |
| Open Sans         | OFL         | https://fonts.google.com/specimen/Open+Sans |
| Noto Sans         | OFL         | https://fonts.google.com/specimen/Noto+Sans |
| Source Code Pro   | OFL         | https://fonts.google.com/specimen/Source+Code+Pro |
| Inter             | OFL         | https://fonts.google.com/specimen/Inter     |
| JetBrains Mono    | OFL         | https://www.jetbrains.com/lp/mono/          |

## Current Status
- Font names and licenses are registered.
- Rendering is still a simple block stub.
- Real TTF loading can be added later (FreeType or a lightweight rasterizer).

## Adding a Font
1. Download the TTF from the source above.
2. Place it in `assets/fonts/`.
3. Extend `FontLoader::RenderChar` to rasterize the glyph.

All listed fonts are free for personal and commercial use under their respective licenses.
