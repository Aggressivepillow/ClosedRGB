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
- **Implemented (USB, IT5711 048D:5711)**, ported from OpenRGB:
  - Interface 0, usage page `0xFF89`, usage `0xCC`. All packets are 64-byte HID *feature*
    reports starting with report id `0xCC`. No admin rights or PawnIO needed.
  - Open: `CC 60` then read the feature report (product, firmware at [4..7], support flags
    at [11], product string at [12..39]). If flag `0x02` is set, `CC 48 00` turns off Windows
    Dynamic Lighting control. `CC 31 00` turns off audio sync.
  - Colour: one effect packet per zone, header `0x20+idx` (idx 0-7) or `0x90+idx-8`
    (idx 8-10), zone mask `1<<idx` at [2..5], effect 1 (static) at [11], brightness at [12],
    colour as B,G,R at [14..16]. Then `CC 28 <mask LE32>` applies those zones only.
  - X870E AORUS PRO X3D ICE (OpenRGB layout 11): D_LED1-3 = idx 5-7 (ARGB headers),
    LED_C = idx 4 (12 V header), I/O Cover = idx 9, Chipset Accent = idx 10.
  - Onboard idx 9/10 are also small addressable strips (OpenRGB ONBOARD1/2_ARGB). Whether
    they show the effect or per-LED data depends on the strip mode (`CC 32 <mask>`, bits
    0x20/0x40), which other software can leave either way and which cannot be read back. So
    each colour is sent both ways: effect packets + apply, then direct packets with header
    `0x64`/`0x65` (byte offset LE16 at [2..3], byte count at [4], 19 LEDs from [5]). The
    R/G/B position comes from `CC 61` (cal_strip4/5 at [12..15]/[16..19]).
  - ClosedRGB writes **only idx 9 and 10**. It never sends the zone reset (`CC 20..27`,
    `CC 90..92`), the strip mode switch (`CC 32`, one mask for every header), header per-LED
    packets (`0x58`/`0x59`/`0x62`/`0x63`), LED counts (`CC 34`), calibration (`CC 33`) or the
    flash save (`CC 5E`), so the headers keep whatever they were showing.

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
