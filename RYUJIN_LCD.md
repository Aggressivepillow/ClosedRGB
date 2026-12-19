# ASUS Ryujin II LCD — Custom Screen Plan

Goal: Drive the single 3.5" LCD with different animated layouts without Armoury Crate.

## Screen Layouts
You can swap between these layouts at any time:

| Layout       | Description                              |
|--------------|------------------------------------------|
| Stats        | CPU/GPU/liquid/pump with lilac header    |
| Clock        | Large time + date + CPU temp             |
| Minimal      | Just temps and pump RPM                  |
| Bars         | Horizontal usage/temp bars               |
| Waveform     | Animated CPU/GPU usage waves             |
| Custom Text  | User-defined text + CPU temp             |

## Current Status
- Single Ryujin II placeholder controller.
- Layout can be changed via `SetLayout()`.
- System stats provider (stub with animated fake data).
- CLI command `screen` updates the current layout.
- GUI can preview the active layout.

## What is still needed
1. Exact USB interface and protocol for pushing frames to the Ryujin II LCD.
2. Real system stats source (LibreHardwareMonitor, PDH, or similar).
3. Actual USB transfer of the rendered frame.
4. GUI dropdown to select the active layout and set custom text.

The renderer and stats layer are already in place so layouts can be previewed before the hardware protocol is finished.
