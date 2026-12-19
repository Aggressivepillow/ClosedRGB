# ClosedRGB

Lightweight, standalone RGB and display control for a personal build.  
GPL-2.0. No OpenRGB process required at runtime.

## Features (current)
- CLI and ImGui GUI (dark grey + lilac)
- Placeholder support for:
  - Gigabyte motherboard (RGB Fusion + ARGB headers)
  - G.Skill Trident Z Royal DDR5
  - Corsair Commander Core XT
  - ASUS Ryujin II LCD (custom stats screen preview)
- Save / load default colors
- Named profiles (basic)
- Screen renderer + GUI preview for Ryujin II
- Automated tests

## Build

```bash
cmake -B build
cmake --build build
```

GUI requires OpenGL and is enabled by default (`ClosedRGB_GUI`).  
Tests: `ctest --test-dir build`

## Run

```bash
./build/ClosedRGB_CLI
./build/ClosedRGB_GUI
```

CLI commands: `list`, `color`, `hex`, `screen`, `save`, `load`, `detect`, `help`

## Documentation
- [ARCHITECTURE.md](ARCHITECTURE.md) — structure and how to extend
- [HARDWARE.md](HARDWARE.md) — owner's devices
- [PROTOCOLS.md](PROTOCOLS.md) — protocol notes
- [RYUJIN_LCD.md](RYUJIN_LCD.md) — custom screen plan

## Status
Skeleton is ready for real protocol implementations once device IDs and testing are available.  
Ryujin II screen can already render and preview a stats layout.

## License
GPL-2.0 (see LICENSE). Controller code adapted from OpenRGB inherits the same license.
