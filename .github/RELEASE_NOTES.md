# ClosedRGB 1.0.7

- **`install.bat`** now lists what it will change and waits for a key press before doing it. Run from a source code folder, it says why it cannot install instead of failing.
- The lighting programs are unchanged from 1.0.6 apart from the version number.
- The audio option and sync groups do not work yet.

This version passed its automated tests with simulated devices but has not been tried on real hardware. To upgrade, unzip it and run `install.bat`.

The programs are not code-signed. Microsoft Defender flagged the 1.0.1 `ClosedRGB_Background.exe` as `Trojan:Win32/Wacatac.B!ml`, and the 1.0.6 one as `Trojan:Win32/Wacatac.C!ml`. We reviewed the source and the release build logs and found nothing malicious, so we believe it is a false positive, but Microsoft has not confirmed that. Defender or SmartScreen may still warn about this version.

## Code signing policy
Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org). **Not active yet:** the project has not been accepted, so current releases are unsigned. See the [full policy](https://github.com/Aggressivepillow/ClosedRGB#code-signing-policy).

ClosedRGB is a small, standalone RGB and cooler-screen controller for one specific Windows PC. It replaces iCUE, RGB Fusion and Aura for that machine. Licensed under GPL-2.0, with protocols ported from OpenRGB and liquidctl.

## Supported hardware
- **Corsair Commander Core XT** (1B1C:0C2A): pump lighting. Every fan/pump port is held at a fixed 100%. No iCUE needed.
- **Gigabyte X870E AORUS PRO X3D ICE** (IT5711, 048D:5711): the three ARGB headers, plus the chipset/I/O LEDs as their own device. On start, ClosedRGB clears the board's stored effects and switches the strips to direct mode, the same way OpenRGB does, so the boot rainbow no longer overrides your colours. The 12 V RGB header and flash are never written.
- **G.Skill Trident Z Royal DDR5** (ENE, 0x70-0x73): per-LED colour through PawnIO. Needs Administrator. Nothing is saved on the sticks.
- **ASUS ROG Ryujin III WB** (and the Ryujin II/III family): a live 320x240 cooler screen (neon CPU temperature, clock and load, with a glitching skull) or the built-in text mode. Pump and fan commands are never sent.

## Effects
Static, Color Fade, Pattern, Spin, Glitch (a starry twinkle with cyberpunk bursts) and **Solid Glitch** (one solid colour broken by a glitch every N seconds). Brightness is set per device.

## Install (Windows x64)
1. Unzip the release anywhere.
2. Pick your lighting in `ClosedRGB_GUI.exe` and press **Save as startup lighting**, or use `ClosedRGB_CLI.exe --help`.
3. Run `install.bat`. After one UAC prompt, it installs the included [PawnIO](https://pawnio.eu/) 2.2.0 driver if the PC has none (needed for RAM lighting and the CPU temperature), and ClosedRGB runs at every login from `%ProgramFiles%\ClosedRGB`.
4. To remove it, run `uninstall.bat`. Your settings in `%APPDATA%\ClosedRGB` and PawnIO are kept.

Nothing else needs to be installed. The window needs your graphics card's normal driver (OpenGL 3.0).

Close any other RGB software first: Armoury Crate / Aura LightingService, RGB Fusion and iCUE. Also close AIDA64 if its LCD output is on, and turn off Windows Dynamic Lighting. Otherwise they will fight ClosedRGB.

`ClosedRGB-v1.0.7-windows-x64.zip.sha256` holds the zip's SHA-256.
