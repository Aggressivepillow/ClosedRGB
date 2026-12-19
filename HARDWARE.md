# Known Hardware (Owner)

This file tracks the devices we are targeting so any AI or developer can continue without re-asking.

## Priority Order
1. Gigabyte motherboard (+ anything on its RGB/ARGB headers)
2. G.Skill Trident Z Royal DDR5 (AMD version)
3. Corsair Commander Core XT
4. ASUS ROG Ryujin II (AIO LCD screen)
5. Lian Li fans (non-LCD + LCD) — last

## Details

### Gigabyte Motherboard
- Brand: Gigabyte
- Exact model: TBD
- Controls onboard LEDs + ARGB headers
- Alphacool GPU water blocks (x2) plug into motherboard ARGB headers (3-pin 5V JST)
- OpenRGB controllers of interest:
  - `Controllers/GigabyteRGBFusion2SMBus`
  - `Controllers/GigabyteRGBFusion2USB`

### G.Skill Trident Z Royal DDR5 (AMD)
- SMBus / ENE controller
- OpenRGB path: ENE DRAM controller family

### Corsair Commander Core XT
- USB HID
- VID:PID `1B1C:0C2A`
- OpenRGB has Commander Core support (see CorsairCommanderCore controllers)
- Used for the D5 pump RGB (and any Corsair devices attached to it)

### ASUS ROG Ryujin II (AIO)
- USB ID: `0x0B05:0x1988` (typical for Ryujin II 360)
- Pump / fan control: supported by liquidctl
- LCD screen: 3.5" full-color. Official control via Armoury Crate or AIDA64.
- Open-source LCD support is limited as of late 2026.
- Goal: Custom live stats screen (CPU/GPU temp, usage, etc.)
- Placeholder controller added: `RyujinLCDController`

### Lian Li Fans (later)
- Non-LCD and LCD versions
- Own USB hub / L-Connect protocol
- Deferred

## Notes
- SMBus devices (motherboard + RAM) require PawnIO + Administrator on Windows.
- USB devices (Commander Core XT, Ryujin) use hidapi.
- Always close manufacturer software (GCC, iCUE, L-Connect, Armoury Crate) before testing.
