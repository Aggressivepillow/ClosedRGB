# Free Fonts

ClosedRGB supports free, open-source fonts for the Ryujin screen.

## Built-in Styles
- Block, Thin, Bold, Pixel, Wide, Tall (simple rendered styles)

## Free Fonts (Google Fonts / OFL / Apache)

| Font              | License     | Source                                      |
|-------------------|-------------|---------------------------------------------|
| Roboto            | Apache 2.0  | https://fonts.google.com/specimen/Roboto    |
| Open Sans         | OFL         | https://fonts.google.com/specimen/Open+Sans |
| Noto Sans         | OFL         | https://fonts.google.com/specimen/Noto+Sans |
| Source Code Pro   | OFL         | https://fonts.google.com/specimen/Source+Code+Pro |
| Inter             | OFL         | https://fonts.google.com/specimen/Inter     |
| JetBrains Mono    | OFL         | https://www.jetbrains.com/lp/mono/          |

## Current Status
- Free fonts are selectable in the GUI (under Font → Free Font).
- Rendering is still a stub (block-based).
- Real TTF loading can be added with FreeType later.

## Adding a Real Font
1. Download the TTF.
2. Place it in `assets/fonts/`.
3. Extend `FontLoader::RenderChar` to rasterize glyphs.

All listed fonts are free for personal use under their licenses.
