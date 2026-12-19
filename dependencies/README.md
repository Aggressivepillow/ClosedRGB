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

## License Note
Any controller code adapted from OpenRGB is subject to the **GPL-2.0** license.
See the root `LICENSE` file.
