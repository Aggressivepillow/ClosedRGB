# ClosedRGB

Minimal standalone C++ RGB lighting controller for personal devices.

Based on the reverse-engineered protocols from [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB), but stripped down to only the hardware you own. Designed for low overhead.

## Goals
- Direct hardware control (no OpenRGB dependency at runtime)
- Only the devices you actually own
- Low memory and CPU footprint
- Personal use / integration into other tools (e.g. Kyrpt)

## Architecture
See [ARCHITECTURE.md](ARCHITECTURE.md) for the full design notes, project layout, and instructions on how to add new devices. This file is intended to help any AI or developer continue the project.

## License
GPL-2.0. See [LICENSE](LICENSE).  
Controller code adapted from OpenRGB is also GPL-2.0.

## Dependencies
See [dependencies/README.md](dependencies/README.md) for hidapi (USB) and SMBus/PawnIO (Windows) setup notes.

## Targets

| Target              | Description                          |
|---------------------|--------------------------------------|
| `ClosedRGB_CLI`     | Console interface                    |
| `ClosedRGB_GUI`     | ImGui GUI (dark grey + lilac theme)  |
| `ClosedRGB_Tests`   | Automated tests (Google Test)        |

GUI and tests are enabled by default. Disable with `-DBUILD_GUI=OFF` or `-DBUILD_TESTS=OFF`.

## Build

```bash
cmake -B build
cmake --build build --config Release
```

Run tests:
```bash
cd build && ctest --output-on-failure
```

## Current Status
- CLI with interactive commands
- GUI skeleton with dark grey + lilac theme
- Automated tests for Color helpers and DeviceManager
- Stub controller for development

Controllers for specific hardware will be added once devices are identified.
