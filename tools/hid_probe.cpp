#include <hidapi/hidapi.h>
#include <iostream>
#include <iomanip>
#include <vector>
#include <cstdint>
#include <string>

// Probes the two USB devices we care about and dumps their report descriptors.
// Build with: g++ -o hid_probe hid_probe.cpp -lhidapi-hidraw   (Linux)
//             or link against hidapi on Windows.

struct Target {
    uint16_t vid;
    uint16_t pid;
    const char* name;
};

static const Target targets[] = {
    {0x1B1C, 0x0C2A, "Corsair Commander Core XT"},
    {0x048D, 0x5711, "Gigabyte IT5711 (AORUS)"},
    {0x0B05, 0x1988, "ASUS Ryujin II (typical)"}
};

static void DumpHex(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)data[i] << " ";
        if ((i + 1) % 16 == 0) std::cout << "\n";
    }
    if (len % 16 != 0) std::cout << "\n";
    std::cout << std::dec;
}

int main() {
    if (hid_init() != 0) {
        std::cerr << "hid_init failed\n";
        return 1;
    }

    std::cout << "Scanning for target devices...\n\n";

    for (const auto& t : targets) {
        std::cout << "=== " << t.name << " (VID:" << std::hex << t.vid
                  << " PID:" << t.pid << ") ===\n" << std::dec;

        hid_device_info* info = hid_enumerate(t.vid, t.pid);
        if (!info) {
            std::cout << "  Not found.\n\n";
            continue;
        }

        for (hid_device_info* cur = info; cur; cur = cur->next) {
            std::cout << "  Path: " << (cur->path ? cur->path : "?") << "\n";
            std::wcout << L"  Manufacturer: " << (cur->manufacturer_string ? cur->manufacturer_string : L"?") << L"\n";
            std::wcout << L"  Product: " << (cur->product_string ? cur->product_string : L"?") << L"\n";
            std::wcout << L"  Serial: " << (cur->serial_number ? cur->serial_number : L"?") << L"\n";
            std::cout << "  Interface: " << cur->interface_number << "\n";

            hid_device* dev = hid_open_path(cur->path);
            if (!dev) {
                std::cout << "  Could not open device.\n";
                continue;
            }

            // Try to read the report descriptor (platform-dependent; hidapi doesn't expose it directly).
            // Instead, attempt a short non-blocking read to see if the device sends anything.
            uint8_t buf[256];
            int n = hid_read_timeout(dev, buf, sizeof(buf), 100);
            if (n > 0) {
                std::cout << "  Received " << n << " bytes:\n  ";
                DumpHex(buf, n);
            } else {
                std::cout << "  No immediate data (device may be write-only).\n";
            }

            hid_close(dev);
        }
        hid_free_enumeration(info);
        std::cout << "\n";
    }

    hid_exit();
    std::cout << "Done. If a device was found, the path and any data above can be used for protocol work.\n";
    return 0;
}
