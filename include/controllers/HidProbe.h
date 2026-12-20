#pragma once

#include <cstdint>

// Result of looking for a USB HID device.
enum class HidPresence {
    Found,        // hidapi enumerated at least one matching interface
    NotFound,     // hidapi is available but no matching device is connected
    Unavailable   // built without hidapi, so presence cannot be checked
};

// Enumerate HID interfaces for VID:PID. Opens nothing and sends nothing.
HidPresence ProbeHid(uint16_t vid, uint16_t pid);
