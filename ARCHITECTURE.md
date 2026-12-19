# ClosedRGB Architecture

This document exists so any AI (or human) can continue the project without losing context.

## Design Goals
- Standalone (no OpenRGB process required at runtime)
- Low overhead
- Only the devices the owner actually has
- Easy to extend with new controllers

## Project Layout
```
include/
  RGBDevice.h          ← Base interface all devices implement
  DeviceManager.h      ← Owns the list of devices
src/
  main.cpp             ← Entry point
  DeviceManager.cpp    ← Detection + control logic
  controllers/         ← Hardware-specific implementations
dependencies/          ← Notes on hidapi, PawnIO, etc.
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
- **USB devices**: Use hidapi (see `dependencies/README.md`).
- **SMBus/I2C devices** (most RGB RAM, many motherboards): Requires low-level access. On Windows this typically means PawnIO + administrator rights.
- Always close manufacturer RGB software before testing.

## License
This project is licensed under **GPL-2.0**.
Controller code adapted from OpenRGB inherits the same license.

## Current Status
Skeleton only. No real device controllers yet. Waiting on hardware list from the owner so the correct OpenRGB controller code can be extracted and adapted.
