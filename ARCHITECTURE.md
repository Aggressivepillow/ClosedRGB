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
  Effect.h                 Effect types and built-ins
  EffectEngine.h           Time-based effect updates
  SystemStats.h            Stats provider interface
  StatsSource.h            Real stats source stub
  ScreenRenderer.h         Ryujin frame generator
  Profile.h                Named profiles
  controllers/
src/
  main.cpp                 CLI
  DeviceManager.cpp
  Config.cpp
  Effect.cpp
  EffectEngine.cpp
  SystemStats.cpp
  StatsSource.cpp
  ScreenRenderer.cpp
  Profile.cpp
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
- `GetName()` / `GetType()` (the name is how saved settings find the device)
- `Detect()`: probe for the hardware; return false to skip registration
- `IsSimulated()`: true when the device could not be probed and is a placeholder
- `SetColor(r, g, b)`, `SetMode(mode)`, optional `SetEffect(effect)`

Future: zones, LED counts, brightness, etc.

### DeviceManager
- Calls each controller's `Detect()` and registers the ones present
- Applies colors and runs one EffectEngine per device
- Saves / loads default colors (`defaults.cfg` in the settings folder) and profiles, matched by device name

### EffectEngine
Advances effects over time (Static, Breathing, ColorCycle, Off) and returns the current color.

### SystemStats + ScreenRenderer
- Stats provider (stub or RealStatsSource)
- Renders a 320x240 stats frame for the Ryujin II
- GUI can preview the frame

### Config / Profile
Simple text-based storage for defaults and named profiles.

## Hardware Access
- **USB** (Commander Core XT, Ryujin): hidapi
- **SMBus** (Gigabyte, G.Skill): PawnIO + Administrator on Windows
- Always close vendor software before testing

## Adding a Real Controller
1. Create a class inheriting `RGBDevice` in `src/controllers/`
2. Implement the protocol (adapted from OpenRGB where possible)
3. Implement `Detect()` so it returns false when the hardware is absent
   (USB: use `ProbeHid()` from `controllers/HidProbe.h`)
4. Register it in `DeviceManager::DetectDevices()`
5. Add tests

## Current Status
- CLI + GUI skeleton working
- Devices registered through `Detect()`; USB presence checked with hidapi
- Default color save/load + named profiles
- Effect engine with basic timing
- Ryujin screen renderer + GUI preview (stub stats)
- Tests for color, config, effects, effect engine, and device detection
- Real protocol implementations still pending device IDs / testing

## Next Logical Steps
- Real system stats source (LibreHardwareMonitor or similar)
- USB frame upload for Ryujin II once protocol is known
- Extract specific OpenRGB controllers for Gigabyte / ENE / Commander Core XT
- GUI controls for effects and profiles
