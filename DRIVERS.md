# OpenRGB Drivers & PawnIO

## PawnIO

**PawnIO** is a Windows kernel driver that gives user-mode applications (like OpenRGB) safe access to low-level hardware buses, especially **SMBus / I2C**.

- Required on Windows to control motherboard RGB and many RAM modules.
- Download: https://pawnio.eu
- Install it, then run OpenRGB **as Administrator**.
- On Linux this is handled by the `i2c-dev` kernel module instead.

Without PawnIO (or admin + the old inpoutx64 method), OpenRGB cannot talk to SMBus devices.

## Your Hardware in OpenRGB

| Device | OpenRGB Controller | Protocol | Notes |
|--------|--------------------|----------|-------|
| Gigabyte motherboard | RGB Fusion / ENE SMBus | SMBus | Needs PawnIO on Windows |
| G.Skill Trident Z Royal DDR5 | Shows as **ASUS Aura DRAM** | SMBus | Normal — uses the same ENE chip |
| Corsair Commander Core XT | CorsairCommanderCoreController | USB HID (`1B1C:0C2A`) | Works in recent OpenRGB builds |
| ASUS Ryujin II LCD | No standard LCD driver | USB | Lighting may appear under Aura; custom screen needs a USB capture |

## How OpenRGB Drivers Are Organized

On the OpenRGB GitLab (`Controllers/` folder):

- **Controller** — protocol implementation (HID, SMBus, etc.)
- **Detector** — scans for the device
- **RGBController** — common interface used by the rest of the app

## Next Steps for ClosedRGB

1. Install PawnIO and run OpenRGB as admin.
2. Note the exact device names and VID/PID OpenRGB detects.
3. For the Ryujin II LCD, capture USB traffic while Armoury Crate updates the screen.
4. Use those IDs and captures to implement the real controllers in ClosedRGB.
