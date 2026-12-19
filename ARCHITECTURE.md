# ClosedRGB Architecture

This document exists so any AI (or human) can continue the project without losing context.

## Design Goals
- Standalone (no OpenRGB process required at runtime)
- Low overhead
- Only the devices the owner actually has
- Easy to extend with new controllers

## Known Hardware
See [HARDWARE.md](HARDWARE.md) for the owner's devices and priority order.

Current focus (in order):
1. Gigabyte motherboard (RGB Fusion 2) + ARGB headers (Alphacool GPU blocks)
2. G.Skill Trident Z Royal DDR5 (ENE SMBus)
3. Corsair Commander Core XT (USB HID)
4. Lian Li (deferred)

## Project Layout
```
include/
  RGBDevice.h          ← Base interface all devices implement
  DeviceManager.h      ← Owns the list of devices
src/
  main.cpp             ← CLI entry point
  DeviceManager.cpp    ← Detection + control logic
  controllers/         ← Hardware-specific implementations
    GigabyteController.h
    GSkillController.h
    CorsairCommanderController.h
src/gui/             ← ImGui GUI (dark grey + lilac)
tests/                 ← Google Test
dependencies/          ← Notes on hidapi, PawnIO, etc.
HARDWARE.md
CMakeLists.txt
ARCHITECTURE.md
LICENSE                ← GPL-2.0
```

## How to Add a New Device
1. Create a class that inherits from `RGBDevice` (see `include/RGBDevice.h`).
2. Implement the protocol (usually adapted from OpenRGB's Controllers/ folder).
3. Add detection logic inside `DeviceManager::DetectDevices()`.
4. Register the device with `devices_.push_back(...)`.

## Hardware Access Notes
- **USB devices** (Commander Core XT): Use hidapi.
- **SMBus/I2C devices** (Gigabyte motherboard, G.Skill RAM): Requires PawnIO + administrator rights on Windows.
- Always close manufacturer RGB software before testing.

## License
This project is licensed under **GPL-2.0**.
Controller code adapted from OpenRGB inherits the same license.

## Current Status
Skeleton with CLI, GUI, tests, and placeholder controllers for the known hardware.
Real protocol implementations still needed.
