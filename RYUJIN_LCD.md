# ASUS Ryujin II LCD — Custom Screen Plan

Goal: Drive the single 3.5" LCD with different animated layouts without Armoury Crate.

## Screen Layouts
You can swap between these layouts at any time:

| Layout       | Description                              |
|--------------|------------------------------------------|
| Stats        | CPU/GPU/RAM/FPS with clocks              |
| Clock        | Large time + date + CPU temp + FPS       |
| Minimal      | Just temps and FPS                       |
| Bars         | Horizontal usage/temp bars               |
| Waveform     | Animated usage waves + FPS               |
| Custom Text  | User-defined text + CPU temp + FPS       |
| Custom Mix   | Pick which metrics to show               |

## Font Scale
- `ScreenStyle::fontScale` (0.5 – 2.0) scales text and spacing on all layouts.
- Adjustable in the GUI.

## Metrics
Available in Custom Mix:
- CPU Temp, Usage, Clock
- GPU Temp, Usage, Clock
- RAM Usage, Temp, Clock
- Liquid Temp, Pump RPM
- **Game FPS** (foreground process only — not desktop or second monitor FPS)

## Current Status
- Single Ryujin II placeholder controller.
- Layout, metrics, and font scale can be changed at runtime.
- Stub stats include game FPS (simulated).
- Real implementation must capture FPS from the active game process.

## What is still needed
1. USB protocol for pushing frames.
2. Real system stats source that reports **game FPS** (not desktop refresh).
3. Actual frame upload.
