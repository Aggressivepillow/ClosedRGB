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

## General
- Always close manufacturer software before testing.
- USB devices need hidapi.
- SMBus devices need PawnIO on Windows.

These notes are a starting point for adapting the OpenRGB controller code.
