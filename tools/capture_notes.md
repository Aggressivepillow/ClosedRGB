# USB Capture Notes

## Quick Wireshark + USBPcap Steps

1. Install USBPcap: https://desowin.org/usbpcap/
2. Install Wireshark.
3. Close all RGB software.
4. Start a capture on the USBPcap interface.
5. Apply a display filter:
   - Commander Core XT: `usb.idVendor == 0x1b1c && usb.idProduct == 0x0c2a`
   - Gigabyte IT5711: `usb.idVendor == 0x048d && usb.idProduct == 0x5711`
   - Ryujin II: `usb.idVendor == 0x0b05`
6. Change a color in OpenRGB or the vendor app.
7. Stop and export the OUT reports.

## What to Look For
- Report ID
- Packet length
- Bytes that change when you change color
- Any initialization packets sent before color data

## After Capture
Send the relevant hex or a short .pcap and we can implement the real protocol in the controllers.
