# Tools

## run_selftest.bat (Windows, one click)
Builds the latest ClosedRGB, runs the unit tests, then runs the hardware
self-test (`ClosedRGB_CLI --selftest --live`): the Corsair Commander Core XT
flashes red, green, blue and white, fans are checked for spinning and fixed
100%, the temperature probe is read, and the Commander is returned to hardware
mode. It pauses the startup copy first and starts it again afterwards, which can ask for
Administrator rights. Prints PASS/FAIL and saves `%APPDATA%\ClosedRGB\selftest-report.txt`.
Needs Git, CMake and the Visual Studio Build Tools (C++ workload). Close iCUE first.

# HID Probe Tool

`hid_probe.cpp` lists the USB HID interfaces of the devices we care about and
does one short read from each. It never writes to a device.

## Targets
- Corsair Commander Core XT (`1B1C:0C2A`)
- Gigabyte IT5711 / AORUS (`048D:5711`)
- ASUS Ryujin II (`0B05:1988`, unverified)
- Every ASUS HID device (`0B05:*`), to find the Ryujin II's real product ID

## Build

The main CMake project builds it as the `hid_probe` target whenever hidapi is
available. On Windows, CMake downloads and builds hidapi automatically.

```bash
cmake -B build
cmake --build build --target hid_probe --config Release
```

Linux without CMake:
```bash
sudo apt install libhidapi-dev
g++ -o hid_probe hid_probe.cpp $(pkg-config --cflags --libs hidapi-hidraw)
```

## One-click on Windows

Double-click `setup_and_probe.bat`. It needs Git, CMake and the Visual Studio
Build Tools (C++ workload). It clones or updates the repo in
`%USERPROFILE%\ClosedRGB`, builds `hid_probe` and runs it.

## Run
```bash
./build/hid_probe          # Linux
build\Release\hid_probe    # Windows
```

Close iCUE, Gigabyte Control Center, and Armoury Crate first so the devices are free.
On Linux you may need `sudo` or a udev rule to open hidraw devices.

## Output
- Device path
- Manufacturer / product / serial
- Interface number, usage page and usage
- Any data the device sends immediately (many lighting devices are write-only)

Use this as the starting point for implementing the real HID protocol in the controllers.

## install_startup.bat / remove_startup.bat (Windows)
Builds ClosedRGB, asks for the theme (Enter) or one colour for everything and saves it. Then
one UAC prompt runs `startup_task.ps1` as Administrator: it copies `ClosedRGB_Background.exe`,
`ClosedRGB_GUI.exe` (opened from the tray icon) and the PawnIO modules to
`%ProgramFiles%\ClosedRGB` (only Administrators can change it, since the program runs elevated),
installs PawnIO if the PC has none (`install_pawnio.ps1`: fixed version, checked by SHA-256) and registers a `ClosedRGB` scheduled task (at your login, highest
privileges, no time limit), then starts it. Administrator rights are what PawnIO needs for the
RAM. If you decline the prompt, it falls back to a Startup-folder shortcut to a copy in
`%LOCALAPPDATA%\Programs\ClosedRGB` (no RAM). It waits ~10 s after login for USB devices, then
restores the lighting and keeps running with no window (fades and circling colours keep
animating). `remove_startup.bat` stops it and removes the task, the shortcut and the copies
(one UAC prompt if the task exists).

The RAM gets at most 4 updates a second and only when its colours change, plus a refresh every
5 s. Stop the background copy before `run_ram_test.bat`, or the two fight over the RAM.

## run_ram_scan.bat (Windows, read-only)
Builds ClosedRGB and runs `ClosedRGB_CLI --ram-scan` with Administrator rights (PawnIO needs
them). It only reads the RAM's SMBus at the addresses ENE lighting chips use (the same list as
OpenRGB) and reports which answer with the ENE signature. Nothing is written to the bus, and
the SPD chip (0x50-0x57) is never touched. Needs PawnIO installed. Report:
`%APPDATA%\ClosedRGB\ram-scan.txt`.

## run_ram_test.bat (Windows, writes RAM lighting)
Builds ClosedRGB and runs `ClosedRGB_CLI --ram-test` as Administrator: each ENE stick that
passes the read-only check and is in the approved range 0x70-0x73 goes red, green, blue,
white, then purple/white/baby blue per LED, then back to its own effect. Only ENE register
writes (pointer 0x00, byte 0x01, block 0x03) to those chips; never the SPD chip, never the
0xAA "save" value. Report: `%APPDATA%\ClosedRGB\ram-test.txt`.
