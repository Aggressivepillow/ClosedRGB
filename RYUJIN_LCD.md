# ASUS Ryujin II LCD — Custom Screen Plan

Goal: Drive the 3.5" LCD with our own live stats without Armoury Crate.

## Current Status
- Placeholder controller is registered (`ASUS Ryujin II LCD`).
- System stats provider (stub with animated fake data).
- Basic screen renderer generates a 320x240 RGB frame with CPU/GPU/liquid/pump info.
- CLI command `screen` triggers an update (logs only; no hardware push yet).

## What is still needed
1. Exact USB interface and protocol for pushing frames to the Ryujin II LCD.
2. Real system stats source (LibreHardwareMonitor, PDH, or similar).
3. Actual USB transfer of the rendered frame.

## Known references
- liquidctl supports pump/fan control on Ryujin II (`0x0B05:0x1988`) but not the screen.
- Official display control is via Armoury Crate or AIDA64.
- Community projects (e.g. Polylux) are exploring direct LCD control.

## Next steps when testing is possible
- Capture USB traffic while Armoury Crate updates the screen.
- Or inspect the liquidctl / Polylux source for any LCD-related commands.
- Implement the frame upload path in `RyujinLCDController::UpdateScreen()`.

The renderer and stats layer are already in place so the custom screen can be built and previewed before the hardware protocol is finished.
