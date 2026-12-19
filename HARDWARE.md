# User Hardware — OpenRGB Detection

Devices detected by OpenRGB (PawnIO + admin). These are the ones targeted for ClosedRGB.

## G.Skill Trident Z Royal DDR5 (4 sticks)
- **Name in OpenRGB:** ENE DRAM (only 2 entries appeared)
- **Vendor:** ENE
- **Type:** DRAM
- **Description:** ENE SMBus Device
- **Version:** AUDA0-E6K5-0101
- **Locations shown:**
  - I2C: PawnIO SMBus PIIX4 0, address `0x70`
  - I2C: PawnIO SMBus PIIX4 0, address `0x72`
- **Note:** You have 4 physical sticks. OpenRGB commonly groups them by channel/controller, so only 2 devices appear. Both addresses still control the lighting for the kit.

## MSI Radeon RX 6700 XT Gaming X
- **Vendor:** MSI
- **Type:** GPU
- **Location:** I2C: AMD ADL, address `0x68`

## Corsair Commander Core XT
- **Vendor:** Corsair
- **Type:** Cooler
- **Description:** Corsair Commander Core Device
- **Version:** v1.4.62
- **VID:PID:** `1B1C:0C2A`
- **Location:** HID `\\?\HID#VID_1B1C&PID_0C2A&MI_00#...`

## Gigabyte X870E AORUS PRO X3D ICE
- **Vendor:** Gigabyte
- **Type:** Motherboard
- **Description:** IT5711-GIGABYTE V1.0.08.C
- **Version:** 1.0.8.12
- **Serial:** `0x5711C000`
- **VID:PID:** `048D:5711`
- **Location:** HID `\\?\HID#VID_048D&PID_5711&MI_01&Col02#...`

## Lian Li Mirror Fan
- Connected to the motherboard ARGB header (or GPU LED header).
- Controlled through the motherboard controller (IT5711), not the Lian Li Uni Hub.
- Will follow whatever color/effect is sent to that ARGB header.

## Not Detected
- **RX 9070 XT** — did not appear in OpenRGB. Likely needs a newer OpenRGB pipeline build or a different controller path.

## Notes
- Lian Li Uni Hub - SL Infinity is present but deferred (last).
- Ryujin II LCD is not listed here; it requires a separate USB capture for the screen protocol.
- SMBus devices (ENE DRAM) require PawnIO + admin on Windows.
- 4 RAM sticks → 2 OpenRGB devices is expected behavior.
- Mirror fan on ARGB header = controlled via motherboard, not Uni Hub.
