#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

// One bulk OUT endpoint of a USB device (fakeable in tests).
class BulkOut {
public:
    virtual ~BulkOut() = default;
    // Write all `size` bytes as one transfer. True on success.
    virtual bool Write(const uint8_t* data, size_t size) = 0;
    // Why the last Write failed (diagnostics).
    virtual std::string LastError() const { return {}; }
    // Clear a stalled endpoint after a failed write.
    virtual void Reset() {}
};

// The Ryujin's vendor interface (MI_00, WinUSB on Windows), bulk OUT 0x01,
// used only for live picture frames. Windows only; nullptr + error elsewhere
// or when another program (AIDA64, Armoury Crate) holds the interface.
std::unique_ptr<BulkOut> OpenRyujinBulk(uint16_t vid, uint16_t pid, std::string& error);
