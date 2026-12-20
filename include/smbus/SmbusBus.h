#pragma once

#include <cstdint>
#include <memory>
#include <string>

// Read-only SMBus access.
//
// The RAM's SMBus also carries the SPD hub that holds the memory's timings;
// a stray write there can make the RAM unusable. Until ENE writes are
// reviewed and approved, this interface deliberately has NO write calls, so
// nothing built on it can change anything on the bus.
class SmbusBus {
public:
    virtual ~SmbusBus() = default;

    virtual std::string Name() const = 0;

    // SMBus "receive byte" from a 7-bit address. Returns 0-255, or < 0 if
    // nothing answered.
    virtual int ReadByte(uint8_t address) = 0;

    // SMBus "read byte data": byte at `command` of the device at `address`.
    // Returns 0-255, or < 0 on error.
    virtual int ReadByteData(uint8_t address, uint8_t command) = 0;
};

// AMD PIIX4/FCH SMBus through PawnIO (Windows; needs PawnIO installed and
// Administrator rights). `port` 0 is the bus the RAM is on. Returns nullptr
// and sets `error` if it cannot be opened. Elsewhere always nullptr.
std::unique_ptr<SmbusBus> OpenPawnIOPiix4(int port, std::string& error);
