# ClosedRGB Architecture

Standalone, low-overhead RGB + display control for the owner's hardware.  
No OpenRGB process required at runtime. GPL-2.0.

## Goals
- Control only the devices the owner has
- Minimal overhead
- Easy to extend with real protocol implementations
- Custom Ryujin II LCD screen (no Armoury Crate)
- Works with CLI and GUI

## Current Device Targets
See [HARDWARE.md](HARDWARE.md).

1. Gigabyte motherboard (RGB Fusion 2 + ARGB headers / Alphacool blocks)
2. G.Skill Trident Z Royal DDR5 (ENE SMBus)
3. Corsair Commander Core XT (USB HID)
4. ASUS Ryujin II LCD (custom stats screen)
5. Lian Li fans (deferred)

## Project Layout
```
include/
  RGBDevice.h              Base device interface
  DeviceManager.h          Owns devices + defaults
  Color.h                  RGB + hex helpers
  Logger.h                 Simple logging macros
  Platform.h               Elevation / platform helpers
  Config.h                 Simple profile save/load
  SystemStats.h            Stats provider interface
  ScreenRenderer.h         Ryujin frame generator
  controllers/
    GigabyteController.h
    GSkillController.h
    CorsairCommanderController.h
    RyujinLCDController.h
src/
  main.cpp                 CLI
  DeviceManager.cpp
  Config.cpp
  SystemStats.cpp
  ScreenRenderer.cpp
  controllers/
  gui/main_gui.cpp         ImGui GUI (dark grey + lilac)
tests/
CMakeLists.txt
HARDWARE.md
PROTOCOLS.md
RYUJIN_LCD.md
ARCHITECTURE.md
```

## Key Abstractions

### RGBDevice
All hardware implements this. Currently:
- `GetName()` / `GetType()`
- `SetColor(r, g, b)`
- `SetMode(mode)`

Future: zones, LED counts, brightness, etc.

### DeviceManager
- Detects / registers devices
- Applies colors
- Saves / loads default colors (`defaults.cfg`)

### SystemStats + ScreenRenderer
- Stats provider (stub now, real later)
- Renders a 320x240 stats frame for the Ryujin II
- GUI can preview the frame

### Config
Simple text-based profile storage. Can be replaced with JSON later.

## Hardware Access
- **USB** (Commander Core XT, Ryujin): hidapi
- **SMBus** (Gigabyte, G.Skill): PawnIO + Administrator on Windows
- Always close vendor software before testing

## Adding a Real Controller
1. Create a class inheriting `RGBDevice` in `src/controllers/`
2. Implement the protocol (adapted from OpenRGB where possible)
3. Register it in `DeviceManager::DetectDevices()`
4. Add tests

## Current Status
- CLI + GUI skeleton working
- Placeholder devices registered
- Default color save/load
- Ryujin screen renderer + GUI preview (stub stats)
- Tests for color, config, and device detection
- Real protocol implementations still pending device IDs / testing

## Next Logical Steps
- Real system stats source
- USB frame upload for Ryujin II once protocol is known
- Extract specific OpenRGB controllers for Gigabyte / ENE / Commander Core XT
- Named profiles
- Simple effects (static, breathing, etc.)
