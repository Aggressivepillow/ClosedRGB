#pragma once

#include <cstdint>
#include <memory>
#include <string>

// Read-only SMBus access.
//
// The RAM's SMBus also carries the SPD hub that holds the memory's timings;
// a stray write there can make the RAM unusable. This interface deliberately
// has NO write calls, so code given a SmbusBus can only read.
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

// Write access, kept apart from SmbusBus so read-only code cannot reach it.
// Never use this directly: go through EneBus (smbus/EneController.h), which
// only lets verified ENE lighting chips be written.
class SmbusWriteBus : public SmbusBus {
public:
    virtual int WriteWordData(uint8_t address, uint8_t command, uint16_t value) = 0;
    virtual int WriteByteData(uint8_t address, uint8_t command, uint8_t value) = 0;
    // SMBus block write of 1-32 bytes. Returns < 0 on error.
    virtual int WriteBlockData(uint8_t address, uint8_t command, const uint8_t* data, uint8_t size) = 0;
};

// AMD PIIX4/FCH SMBus through PawnIO (Windows; needs PawnIO installed and
// Administrator rights). `port` 0 is the bus the RAM is on. Returns nullptr
// and sets `error` if it cannot be opened. Elsewhere always nullptr.
std::unique_ptr<SmbusBus> OpenPawnIOPiix4(int port, std::string& error);
// Same bus with write access, for the ENE lighting code only.
std::unique_ptr<SmbusWriteBus> OpenPawnIOPiix4Writable(int port, std::string& error);
