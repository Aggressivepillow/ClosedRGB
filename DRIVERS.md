# OpenRGB Drivers & Device IDs

## PawnIO
Windows kernel driver that gives OpenRGB access to SMBus/I2C. Required for motherboard and RAM control.

- Download: https://pawnio.eu
- Run OpenRGB as Administrator after installing.

## Detected Devices (from screenshots)

| Device | Protocol | Identifier | Notes |
|--------|----------|------------|-------|
| ENE DRAM (x2) | SMBus | PIIX4 address `0x70`, `0x72` (ClosedRGB finds all four, `0x70`-`0x73`) | G.Skill Royal, version AUDA0-E6K5-0101 |
| MSI RX 6700 XT | AMD ADL | I2C address `0x68` | GPU lighting |
| Corsair Commander Core XT | USB HID | `VID_1B1C` `PID_0C2A` | v1.4.62 |
| X870E AORUS PRO X3D ICE | USB HID | `VID_048D` `PID_5711` | IT5711-GIGABYTE, serial 0x5711C000 |

## Not Detected
- RX 9070 XT — no entry in OpenRGB. May need a newer pipeline build.

## State in ClosedRGB
| Device | State |
|---|---|
| Corsair Commander Core XT (`1B1C:0C2A`) | Works |
| Gigabyte IT5711 (`048D:5711`) | Works |
| ENE DRAM, four sticks at `0x70`-`0x73` | Works, needs Administrator and PawnIO |
| ASUS Ryujin II / III screen | Works, verified on the III WB (`0B05:1B51`) |
| MSI RX 6700 XT, RX 9070 XT | Not controlled directly; GPU lights on an ARGB header follow the motherboard |
