# ClosedRGB 1.0.3

- **Tray icon** for the startup copy: click it to open the window, or right-click for **Reconnect devices** and **Exit**. It also reconnects by itself after sleep, and when a missing USB device turns up after login.
- The window is now included in the installer, starts bigger (250%, up to 400% in Settings) and says when the startup copy is not running.
- Fixes: motherboard colours are sent again after the window lets go, Breathing no longer flashes at its dimmest point, saving keeps the lighting of disconnected devices, and RAM sticks are tried again if their first read fails.
- The audio option and sync groups do not work yet.

This version passed its automated tests with simulated devices but has not been tried on real hardware. To upgrade, unzip it and run `install.bat`.

The programs are not code-signed. Microsoft Defender flagged the 1.0.1 `ClosedRGB_Background.exe` as `Trojan:Win32/Wacatac.B!ml`. We reviewed the source and the release build logs and found nothing malicious, so we believe it is a false positive, but Microsoft has not confirmed that. Defender or SmartScreen may still warn about this version.

ClosedRGB is a small, standalone RGB and cooler-screen controller for one specific Windows PC. It replaces iCUE, RGB Fusion and Aura for that machine. Licensed under GPL-2.0, with protocols ported from OpenRGB and liquidctl.

## Supported hardware
- **Corsair Commander Core XT** (1B1C:0C2A): pump lighting. Every fan/pump port is held at a fixed 100%. No iCUE needed.
- **Gigabyte X870E AORUS PRO X3D ICE** (IT5711, 048D:5711): the three ARGB headers, plus the chipset/I/O LEDs as their own device. On start, ClosedRGB clears the board's stored effects and switches the strips to direct mode, the same way OpenRGB does, so the boot rainbow no longer overrides your colours. The 12 V RGB header and flash are never written.
- **G.Skill Trident Z Royal DDR5** (ENE, 0x70-0x73): per-LED colour through PawnIO. Needs Administrator. Nothing is saved on the sticks.
- **ASUS ROG Ryujin III WB** (and the Ryujin II/III family): a live 320x240 cooler screen (neon CPU temperature, clock and load, with a glitching skull) or the built-in text mode. Pump and fan commands are never sent.

## Effects
Static, Color Fade, Pattern, Spin, Glitch (a starry twinkle with cyberpunk bursts) and **Solid Glitch** (one solid colour broken by a glitch every N seconds). Brightness is set per device.

## Install (Windows x64)
1. Install [PawnIO](https://pawnio.eu/). It's needed for RAM lighting and the CPU temperature.
2. Unzip the release anywhere.
3. Pick your lighting in `ClosedRGB_GUI.exe` and press **Save as startup lighting**, or use `ClosedRGB_CLI.exe --help`.
4. Run `install.bat`. After one UAC prompt, ClosedRGB runs at every login from `%ProgramFiles%\ClosedRGB`.
5. To remove it, run `uninstall.bat`. Your settings in `%APPDATA%\ClosedRGB` are kept.

Close any other RGB software first: Armoury Crate / Aura LightingService, RGB Fusion and iCUE. Also close AIDA64 if its LCD output is on, and turn off Windows Dynamic Lighting. Otherwise they will fight ClosedRGB.

`ClosedRGB-v1.0.3-windows-x64.zip.sha256` holds the zip's SHA-256.
