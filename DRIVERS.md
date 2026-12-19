# OpenRGB Drivers & Device IDs

## PawnIO
Windows kernel driver that gives OpenRGB access to SMBus/I2C. Required for motherboard and RAM control.

- Download: https://pawnio.eu
- Run OpenRGB as Administrator after installing.

## Detected Devices (from screenshots)

| Device | Protocol | Identifier | Notes |
|--------|----------|------------|-------|
| ENE DRAM (x2) | SMBus | PIIX4 address `0x70`, `0x72` | G.Skill Royal, version AUDA0-E6K5-0101 |
| MSI RX 6700 XT | AMD ADL | I2C address `0x68` | GPU lighting |
| Corsair Commander Core XT | USB HID | `VID_1B1C` `PID_0C2A` | v1.4.62 |
| X870E AORUS PRO X3D ICE | USB HID | `VID_048D` `PID_5711` | IT5711-GIGABYTE, serial 0x5711C000 |

## Not Detected
- RX 9070 XT — no entry in OpenRGB. May need a newer pipeline build.

## Next Implementation Targets
1. Corsair Commander Core XT (`1B1C:0C2A`) — USB HID, most straightforward.
2. Gigabyte motherboard (`048D:5711`) — USB HID (IT5711).
3. ENE DRAM — SMBus addresses 0x70 / 0x72 (needs PawnIO-style access).
4. MSI 6700 XT — AMD ADL path.
5. Ryujin II LCD — still needs a USB capture for the screen protocol.
