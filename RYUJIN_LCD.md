# ASUS Ryujin II LCD — Custom Screen Plan

Goal: Drive one or more 3.5" LCD screens with our own live stats without Armoury Crate.

## Multi-display support
- Each Ryujin is a separate `RyujinLCDController` instance (identified by instance ID).
- Names appear as "ASUS Ryujin II LCD" and "ASUS Ryujin II LCD #2", etc.
- Each instance has its own screen frame and can be updated independently.
- Current detection registers two instances for testing.

## Current Status
- Placeholder controllers are registered.
- System stats provider (stub with animated fake data).
- Basic screen renderer generates a 320x240 RGB frame with CPU/GPU/liquid/pump info.
- CLI command `screen` updates all Ryujin instances.
- GUI can preview the last updated frame (currently shows the most recently updated one).

## What is still needed
1. Exact USB interface and protocol for pushing frames to the Ryujin II LCD.
2. Real system stats source (LibreHardwareMonitor, PDH, or similar).
3. Actual USB transfer of the rendered frame per instance.
4. GUI multi-preview layout (side-by-side or selectable).

## Known references
- liquidctl supports pump/fan control on Ryujin II (`0x0B05:0x1988`) but not the screen.
- Official display control is via Armoury Crate or AIDA64.
- Community projects (e.g. Polylux) are exploring direct LCD control.

The renderer and stats layer are already in place so custom screens can be built and previewed before the hardware protocol is finished.
