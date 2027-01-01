# ClosedRGB

Lightweight, standalone RGB and display control for a personal build.
GPL-2.0-or-later. No OpenRGB process required at runtime.

## Status
- **Corsair Commander Core XT: lighting works** (self-test passed on the real device), and every
  fan/pump port is kept at a fixed 100%. Nothing is sent until you turn on hardware output
  (`--live` in the CLI, "Show changes on my PC live" in the GUI). No Corsair software (iCUE) is needed.
- **Gigabyte IT5711: lighting** for the three ARGB headers ("X870E AORUS PRO X3D ICE") and,
  as a separate device with its own colour and brightness, the I/O cover and chipset accent
  ("X870E onboard LEDs (chipset)"): one colour, or a per-LED pattern / slowly circling colours (`--pattern`, `--spin`).
  Confirmed on the real board. The 12 V RGB header is never written.
- G.Skill RAM (ENE, SMBus via PawnIO, Administrator): `--ram-scan` finds the ENE chips
  read-only; `--ram-test` (`tools/run_ram_test.bat`) lights them per LED. Writes go only to
  chips that pass the ENE check within 0x70-0x73, never to the SPD chip, and nothing is saved
  on the sticks. Part of the startup lighting (per LED, 4 sticks) when run as Administrator;
  without Administrator rights or PawnIO the RAM shows as simulated. ASUS Armoury Crate's
  Aura lighting service also drives this RAM and will fight ClosedRGB if it is running.
- ASUS Ryujin II (`0B05:1988`) and Ryujin III family LCD (III WB `0B05:1B51`, 360, White, EVA,
  Extreme). Off by default, so another program (e.g. AIDA64) can own the screen;
  `--lcd-mode text` turns on ClosedRGB's page in the screen's built-in hardware-monitor text mode:
  CPU and GPU temperature plus the cooler's fan (III/WB) or liquid temperature and pump (II),
  refreshed every 2 s (`--lcd-test` to try it). Only LCD text and sensor reads are sent: pump/fan
  speed, display power, media/flash and firmware commands are refused in code, so Armoury Crate
  keeps the pump and fans. Protocol from liquidctl, marzliak/asus-rog-protocol-notes (II) and
  zaclanzon/ryujin-iii-lcd-linux (III).
- Ryujin live screen (Windows): `--lcd-mode stream` makes ClosedRGB draw its own screen (CPU
  temperature, clock speed and usage) twice a second at startup; `--lcd-preview file.bmp`
  saves how it looks. It waits while another program (AIDA64) holds the screen, and hands the
  screen back to the ROG animation when ClosedRGB stops. Verified on the Ryujin III WB.
- Ryujin picture stream test: `--lcd-stream-test` sends a 320x240 test picture
  with live temperatures to the screen for ~15 s over its WinUSB interface (the live mode AIDA64
  uses), then returns to the ROG animation. Nothing is stored on the cooler. AIDA64's ROG AIO LCD
  output must be off while it runs.
- PC temperatures (`HostSensors`): AIDA64's shared memory when enabled (Preferences > Hardware
  Monitoring > External Applications), else the AMD CPU's Tctl via PawnIO's signed
  `AMDFamily17.bin` (Administrator) and Windows' own GPU temperature; `k10temp`/`amdgpu` on Linux.
- Effects, profiles, defaults and the Ryujin screen preview all work in software.

## Features (current)
- CLI and ImGui GUI (dark grey + lilac)
- Devices: Gigabyte X870E AORUS PRO X3D ICE (IT5711), G.Skill Trident Z Royal DDR5 (ENE DRAM x4),
  Corsair Commander Core XT, ASUS Ryujin II / III LCD (live screen or text mode)
- Tray icon (Windows): open the window, reconnect every device, or exit
- 13 software effects with speed, brightness, hue, saturation and reverse
- Default colors and named profiles, matched to devices by name
- Effect and screen presets
- Automated tests and CI (Windows MSVC + Linux GCC)

## Build

```bash
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

Options: `-DBUILD_GUI=OFF`, `-DBUILD_TESTS=OFF`, `-DBUILD_TOOLS=OFF`, `-DFETCH_HIDAPI=ON|OFF`.
On Windows hidapi is downloaded and built automatically. On Linux install it with
`sudo apt install libhidapi-dev`; the GUI also needs `libgl1-mesa-dev` and the X11 dev packages
(`libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxkbcommon-dev`).

## Install on another PC
Unzip a [release](https://github.com/Aggressivepillow/ClosedRGB/releases) and run `install.bat`. The zip
has everything it needs, including the PawnIO driver's installer, which runs only if PawnIO is missing.

## Code signing policy
Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org).

**Not active yet:** the project has not been accepted, so current releases are unsigned.

- Committers and reviewers: [Aggressivepillow](https://github.com/Aggressivepillow)
- Approvers: [Aggressivepillow](https://github.com/Aggressivepillow)

This program will not transfer any information to other networked systems unless specifically
requested by the user or the person installing or operating it.

## Run

```bash
./build/ClosedRGB_CLI [--verbose] [--live] [--background]
    [[--device <name>] [--brightness %] --color #RRGGBB | --fade #A,#B,..[:sec]
     | --pattern #A,#B,.. | --spin #A,#B,..[:sec]]... [--save]
./build/ClosedRGB_GUI
```

### Restore lighting at Windows login
Double-click `tools/install_startup.bat`: it builds ClosedRGB, asks for the theme (pump fades
white/purple/turquoise; fan and GPU lights at 35%, chipset at 100% and RAM at 20% slowly circle
purple/white/baby blue) or one colour for everything, saves it, and starts `ClosedRGB_Background.exe` (no
window) now and at every login. Windows asks once for Administrator rights: the program is then
installed to `%ProgramFiles%\ClosedRGB` and started by a `ClosedRGB` scheduled task with highest
privileges, which the RAM needs. Say No and it uses a Startup-folder shortcut without the RAM.
Run it again to change the lighting; `tools/remove_startup.bat` undoes it. The log
is `%APPDATA%\ClosedRGB\background.log`. Don't run the CLI with `--live` at the same time (they
would fight over the devices); the GUI takes turns with it, and `run_selftest.bat` pauses it for you.

### Tray icon
The startup copy shows a lilac ring with a centre dot in the taskbar's notification area (Windows
may put it behind the `^` arrow at first). The programs themselves carry the same icon. Hover to see whether every device was found; an amber dot on
the icon means one is missing or no startup lighting is saved. Click it to open the ClosedRGB window.
Right-click for the menu, which shows the same status at the top:
- **Open ClosedRGB** opens the window, or brings it to the front.
- **Reconnect devices** closes every device, finds them again and applies your startup lighting. Use it
  when lights or the cooler screen are stuck or show the wrong thing. The window has the same button.
- **Exit** stops ClosedRGB until your next login; the devices go back to their own lighting.

It also reconnects by itself after the PC wakes from sleep, and when a USB device turns up late after login.

Same thing by hand, e.g.
`ClosedRGB_CLI --device commander --fade "#FFFFFF,#8000FF,#40E0D0:15" --device x870e --brightness 60 --spin "#8000FF,#FFFFFF,#40E0D0" --save`,
then `ClosedRGB_CLI --background`. `--device` matches part of a device name (`list` shows them;
`all` = every device) and applies to the options after it; `--save` keeps whatever was saved
before for devices you don't name.

CLI commands: `list`, `color`, `hex`, `effect`, `effects`, `profile save|load`, `screen`,
`save`, `load`, `detect`, `status`, `help`. Effect names with spaces work as typed (`effect Color Cycle`).

### Game colours from Dreamview
[Dreamview](https://github.com/Aggressivepillow/Dreamview) can send the colour of the game on screen, a red missile warning
and your ship shields to the startup (background) copy. While it does, the lighting devices show that colour (game colours at each
device's saved brightness, a warning at full), and the RAM can show the shields as a level bar; a couple of seconds after it stops, your saved lighting is back. It needs saved startup lighting.
The cooler screen is not affected, and while the window's "Show changes on my PC live" is on, only the RAM follows.
The signal is a small named block of memory on this PC: no network, nothing saved on a device.

## Testing
- `ctest --test-dir build -C Release`: unit tests, including a simulated Commander Core XT
- `ClosedRGB_CLI --selftest`: automated end-to-end check with a PASS/FAIL report
  (add `--live` to also drive the real Commander Core XT)
- `tools/run_selftest.bat`: one click on Windows: update, build, unit tests, hardware self-test
- CI on every PR: Windows (MSVC) and Linux (GCC) build + tests + CLI smoke test, plus
  AddressSanitizer/UBSan and ThreadSanitizer runs

## Settings
Saved in a per-user folder: `%APPDATA%\ClosedRGB` on Windows, `~/.config/ClosedRGB` on Linux
(override with `CLOSEDRGB_CONFIG_DIR`). Files from older versions in the current folder are still read.

## Documentation
- [ARCHITECTURE.md](ARCHITECTURE.md) — structure and how to extend
- [HARDWARE.md](HARDWARE.md) — owner's devices
- [DRIVERS.md](DRIVERS.md) — OpenRGB IDs and drivers
- [PROTOCOLS.md](PROTOCOLS.md) — protocol notes
- [RYUJIN_LCD.md](RYUJIN_LCD.md) — cooler screen modes
- [tools/README.md](tools/README.md) — HID probe

## License
GPL-2.0-or-later: full text in [LICENSE](LICENSE), copyright and credits in [NOTICE](NOTICE). Controller code adapted from OpenRGB inherits the same license;
keep OpenRGB's copyright headers on any ported file.
