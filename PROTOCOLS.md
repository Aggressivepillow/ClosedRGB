# Protocol Notes

High-level notes on how the target devices are controlled in OpenRGB.  
These will be refined once real device IDs and testing are available.

## Gigabyte RGB Fusion 2 (Motherboard + ARGB headers)
- **SMBus variant**: Address `0x68` (historical). Block writes.  
  Source: `Controllers/RGBFusion2SMBusController/`
- **USB variant**: HID. Common on newer boards (X570+ / Intel 500+).  
  Source: `Controllers/GigabyteRGBFusion2USBController/`
- Alphacool GPU blocks on 3-pin 5V ARGB headers are just additional zones on the motherboard controller.
- Requires PawnIO + Administrator on Windows for SMBus.

## G.Skill Trident Z Royal DDR5 (ENE)
- SMBus DRAM controller (ENE family).
- OpenRGB uses the ENE DRAM controller for most G.Skill Trident Z / Royal modules.
- Typical addresses are in the SPD range (0x50–0x57) or a dedicated LED controller address.
- Source: Look under `Controllers/` for ENE or DRAM-related folders.

## Corsair Commander Core XT
- USB HID
- VID:PID `1B1C:0C2A`
- Protocol is the Commander Core family (not the older Lighting Node / Commander Pro).
- OpenRGB source: `Controllers/CorsairCommanderCoreController/` (and related)
- Direct mode does not persist after the program exits (hardware reverts to saved mode).
- **Implemented** in `src/controllers/CommanderCoreXT*.cpp` (ported from OpenRGB, GPL-2.0-or-later):
  - 385-byte reports on interface 0, usage page `0xFF42`, usage `0x01`
  - Start-up: get firmware (`02 13`), RGB port layout (endpoint `1E`, all 6 ports in 34-LED mode),
    wake / software mode (`01 03 00 02`)
  - Lighting: endpoint `22`, data type `12 00`; external header LEDs first, then 34 LEDs per fan port
  - Keep-alive every 3 s; sleep / hardware mode (`01 03 00 01`) on exit or error
  - Readouts: fan RPM (`17`), connected fans (`1A`), probe temperatures (`21`)
  - Speeds: every port kept at fixed 100% (`61 6D` percent written first, then `60 6D` mode),
    only written when the device is not already there, then read back to verify. Curves (`62 6D`)
    are never written and no lower value can be built.
  - Safety: if a fan that was spinning at start-up reads 0 RPM, ClosedRGB returns the device to
    hardware mode and stops until restarted.
- Protocol notes also in liquidctl's `docs/developer/protocol/commander_core.md`.
  liquidctl labels its own XT support "broken" (issues #520, #583, #598, #623, #705), so the
  first real run should be watched.

## General
- Always close manufacturer software before testing.
- USB devices need hidapi.
- SMBus devices need PawnIO on Windows.

These notes are a starting point for adapting the OpenRGB controller code.
