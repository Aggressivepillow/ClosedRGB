# HID Probe Tool

`hid_probe.cpp` scans for the USB devices we care about and prints their paths plus any immediate data.

## Targets
- Corsair Commander Core XT (`1B1C:0C2A`)
- Gigabyte IT5711 / AORUS (`048D:5711`)
- ASUS Ryujin II (typical `0B05:1988`)

## Build (example)

### Linux
```bash
g++ -o hid_probe hid_probe.cpp -lhidapi-hidraw
```

### Windows (with hidapi)
Link against the hidapi library you already use for ClosedRGB.

## Run
```bash
./hid_probe
```

Close iCUE, Gigabyte Control Center, and Armoury Crate first so the devices are free.

## Output
- Device path
- Manufacturer / product / serial
- Interface number
- Any data the device sends immediately (many lighting devices are write-only)

Use the path and any hex data as the starting point for implementing the real HID protocol in the controllers.
