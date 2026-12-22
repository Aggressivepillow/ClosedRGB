# Dependencies

## hidapi (USB devices)
Required for most USB RGB hubs, some motherboards, and peripherals.

**Windows**
- Recommended: [vcpkg](https://vcpkg.io/)
  ```
  vcpkg install hidapi
  ```
  Then configure CMake with `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake`
- Or download prebuilt binaries from https://github.com/libusb/hidapi/releases

**Linux**
```bash
sudo apt install libhidapi-dev
```

## SMBus / I2C (RAM, many motherboards, some GPUs)
Most RGB RAM and a large number of motherboard RGB controllers use SMBus.

**Windows**
- Requires Administrator privileges
- Current recommended approach in the OpenRGB ecosystem is **PawnIO**
  - https://github.com/namazso/PawnIO.Modules (and related repos)
  - OpenRGB ships updated PawnIO modules under its `dependencies/PawnIO` folder
- Older method used WinRing0 (now discouraged)

**Linux**
```bash
sudo modprobe i2c-dev
# Intel
sudo modprobe i2c-i801
# AMD
sudo modprobe i2c-piix4
```

## PawnIO/SmbusPIIX4.bin
PawnIO's signed AMD SMBus module, release 0.2.11 of https://github.com/namazso/PawnIO.Modules
(LGPL-2.1-or-later), copied from OpenRGB's `dependencies/PawnIO/modules`.
SHA-256 `91f9b4b1c39e3d399ce48477a89d8f6bd3e58a2241064a4daec3a1513dff56e5`. PawnIO only loads
modules signed by its author. Copied next to `ClosedRGB_CLI.exe` at build time; PawnIOLib.dll
comes from the PawnIO install (`Program Files\PawnIO`).

## PawnIO installer (release zip only: tools/PawnIO_setup.exe)
PawnIO 2.2.0's own installer, unmodified, from https://github.com/namazso/PawnIO.Setup/releases/tag/2.2.0
("This installer can be redistributed unmodified."). SHA-256
`1f519a22e47187f70a1379a48ca604981c4fcf694f4e65b734aaa74a9fba3032`. It is not in git:
`tools/install_pawnio.ps1` pins the version and hash, and `release/package.ps1` downloads it.
`install.bat` runs it only when PawnIO is missing. The PawnIO driver is GPL-2.0-or-later with
exceptions; source: https://github.com/namazso/PawnIO/tree/2.2.0

## Visual C++ runtime
Built into the programs (static), so no Visual C++ Redistributable is needed.

## PawnIO/AMDFamily17.bin
PawnIO's signed AMD Zen module from https://github.com/namazso/PawnIO.Modules (LGPL-2.1-or-later),
taken from the embedded resources of the LibreHardwareMonitorLib 0.9.7-pre804 NuGet package
(its copy of SmbusPIIX4.bin matched the hash above byte for byte).
SHA-256 `dae74615761b78bdf064dfb3e136252ddcc6fc727d88f14738d0e5800d427a91`. ClosedRGB uses only its
read-only `ioctl_read_smn` to read the CPU temperature (Tctl, SMN 0x59800), as Administrator.

## License Note
Any controller code adapted from OpenRGB is subject to the **GPL-2.0** license.
See the root `LICENSE` file.
