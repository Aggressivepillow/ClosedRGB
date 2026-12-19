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

## Current Status
Placeholder project structure with clear interfaces. Controllers for specific hardware will be added once devices are identified.

## Build (Windows)
```bash
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

## Next Steps
1. Identify your exact hardware (motherboard, RAM, GPU, fans/hubs).
2. Confirm support in OpenRGB (one-time test).
3. Extract and adapt the relevant controller code into `src/controllers/`.
4. Implement SMBus access (Windows) and/or hidapi for USB devices.

## Dependencies (planned)
- CMake 3.16+
- C++17 compiler
- hidapi (for USB devices)
- SMBus access method on Windows (e.g. PawnIO)
