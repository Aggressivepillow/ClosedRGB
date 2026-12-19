# GUI Feature Status

## Fully Wired in GUI
- Device list and selection
- Global and per-device color
- Effects with brightness, hue, saturation, speed, reverse
- Profiles (save/load, last on startup)
- Config export/import
- Ryujin layouts, fonts, font scale, metrics, gauge styles
- Log viewer
- Auto-update effects and screen

## Backend Ready (GUI hooks pending)
- Theme toggle (Dark/Light) — `ThemeManager`
- Effect presets — `PresetManager`
- Screen presets — `PresetManager`
- Hotkeys — `HotkeyManager`
- Fan control — `CorsairFanStub`
- Tray minimize — `TrayManager`
- Multi-select apply
- Layout thumbnail preview

## Next GUI Additions
1. Theme toggle button in the top bar
2. Preset save/load buttons under Effects and Screen
3. Fan speed slider when Corsair device is selected
4. Multi-select checkboxes on the device list
5. “Minimize to tray” button

All backends are in place. The GUI can be extended incrementally.
