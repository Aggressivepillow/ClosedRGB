#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Minimal HID I/O interface so controller logic can be tested with a fake.
class HidTransport {
public:
    virtual ~HidTransport() = default;

    // Send one output report (first byte is the report id). True on success.
    virtual bool Write(const std::vector<uint8_t>& report) = 0;

    // Read one input report into `out` (resized to the bytes read).
    // Returns bytes read, 0 on timeout, -1 on error.
    virtual int Read(std::vector<uint8_t>& out, size_t maxLen, int timeoutMs) = 0;

    // Send one feature report (first byte is the report id). True on success.
    virtual bool SendFeature(const std::vector<uint8_t>&) { return false; }

    // Read the feature report `reportId` into `out` (first byte is the report
    // id). Returns bytes read, or -1 on error.
    virtual int GetFeature(uint8_t /*reportId*/, std::vector<uint8_t>& out, size_t /*maxLen*/) {
        out.clear();
        return -1;
    }
};

// Path of the HID interface matching all of the given fields, or "" if none
// (or if built without hidapi). Pass -1 / 0 to ignore interface / usage fields.
std::string FindHidPath(uint16_t vid, uint16_t pid, int interfaceNumber,
                        uint16_t usagePage, uint16_t usage);

// One HID interface/collection of a device, as hidapi enumerates it.
struct HidInterfaceInfo {
    std::string path;
    int interfaceNumber = -1;
    uint16_t usagePage = 0;
    uint16_t usage = 0;
};

// Every HID interface of vid:pid (empty without hidapi).
std::vector<HidInterfaceInfo> ListHidInterfaces(uint16_t vid, uint16_t pid);

// Open a device by path with hidapi. Returns nullptr on failure or when built
// without hidapi.
std::unique_ptr<HidTransport> OpenHidTransport(const std::string& path);
