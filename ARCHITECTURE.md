# ClosedRGB Architecture

Standalone, low-overhead lighting and cooler-screen control for the owner's hardware.
No OpenRGB process is needed at runtime. GPL-2.0-or-later.

## Programs
| Program | What it does |
|---|---|
| `ClosedRGB_Background` | The startup copy (Windows): applies the saved startup lighting, keeps effects and the cooler screen running, and shows the tray icon. Normally started at login as Administrator by the `ClosedRGB` scheduled task. |
| `ClosedRGB_GUI` | Window for choosing lighting, the screen mode and profiles. Runs without Administrator rights. |
| `ClosedRGB_CLI` | Prompt, one-shot options (`--save`, `--lcd-mode`, ...) and hardware tests. `--background` runs the startup copy's loop in a console. |

All three link `ClosedRGB_Core` (everything in `src/` except `main.cpp`, `gui/` and `Theme.cpp`).

## Who drives what
- **Dry run by default.** Nothing is sent to hardware until `HardwareOutput` is on (`--live`,
  `--background`, or "Show changes on my PC live" in the GUI).
- **GUI and startup copy** share the USB lights through `Handover`: while the GUI's live switch is on,
  the startup copy pauses its USB lighting, then restores the startup lighting afterwards. RAM and the
  cooler screen always stay with the startup copy.
- **Reconnect** (tray menu or the GUI's button): the startup copy closes every device, looks for them
  again and applies the startup lighting. It also does this 5 s after the PC wakes up, and when a USB
  device that was missing appears in the first 5 minutes.
- **Settings changes** reach the startup copy through files in the settings folder: `Startup.profile`,
  `ryujin-lcd.txt` and `reconnect.request`.

## Main parts
| Part | Role |
|---|---|
| `RGBDevice` | Base class: `Detect()`, `IsSimulated()`, `SetColor()`, `SetPattern()` for per-LED devices. The name is how saved settings find a device. |
| `DeviceManager` | Detects devices, runs one `EffectEngine` per device, saves and loads colours and profiles. Saving keeps the entries of devices that are not connected. |
| `EffectEngine` / `EffectManager` | The software effects. See [EFFECTS.md](EFFECTS.md). |
| `GigabyteIT5711`, `Fusion2Protocol` | Motherboard lights over USB HID. |
| `CorsairCommanderCoreXT`, `CommanderCoreXT*` | Pump lights, fan ports held at 100%, readouts. |
| `RamLighting`, `EneController`, `PawnIOSmbus` | RAM lights over SMBus through PawnIO. Writes only to verified chips at 0x70-0x73. |
| `RyujinLCDController`, `RyujinStream`, `UsbBulk` | Cooler screen: text mode over HID, or live pictures over WinUSB. |
| `HostSensors` | CPU and GPU temperature, load and clock. |
| `TrayIcon` | Tray icon of the startup copy. Opens the GUI through Explorer so it does not inherit Administrator rights. |
| `Config`, `ProfileManager`, `PresetManager` | Text files in the settings folder. |

Each device does its I/O on its own thread, so setting a colour never waits for USB or SMBus.

## Not finished
- `AudioReactive` uses a made-up signal, and `Sync` groups are stored but not used by the effects.
- `Hotkeys`, `FanControl` and `RealStatsSource` are unused placeholders.
- The older screen layouts (`ScreenLayout`, `ScreenRenderer`) are a preview only.

## Adding a controller
1. Create a class inheriting `RGBDevice` in `src/controllers/`, adapted from OpenRGB where possible.
2. Make `Detect()` return false when the hardware is absent (USB: `ProbeHid()`).
3. Send nothing unless `HardwareOutput` allows it.
4. Register it in `DeviceManager::DetectDevices()`.
5. Add tests with a fake transport.
