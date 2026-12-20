// AMD PIIX4 SMBus through PawnIO.
// Usage of PawnIO's SmbusPIIX4 module follows OpenRGB's i2c_smbus_pawnio.cpp
// (Stephen Horvath), SPDX-License-Identifier: GPL-2.0-or-later.

#include "smbus/SmbusBus.h"

#ifdef _WIN32


#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace {

// PawnIOLib API (PawnIOLib.h, LGPL-2.1, namazso). Loaded at run time so the
// program still starts on PCs without PawnIO.
using FnVersion = HRESULT(WINAPI*)(PULONG);
using FnOpen = HRESULT(WINAPI*)(PHANDLE);
using FnLoad = HRESULT(WINAPI*)(HANDLE, const UCHAR*, SIZE_T);
using FnExecute = HRESULT(WINAPI*)(HANDLE, PCSTR, const ULONG64*, SIZE_T, PULONG64, SIZE_T, PSIZE_T);
using FnClose = HRESULT(WINAPI*)(HANDLE);

// Shared with other SMBus tools (OpenRGB, HWiNFO, ...), so only one program
// drives the bus at a time.
constexpr const char* kSmbusMutex = "Global\\Access_SMBUS.HTP.Method";

constexpr ULONG64 kRead = 1;
constexpr ULONG64 kWrite = 0;
constexpr ULONG64 kProtoByte = 1;       // I2C_SMBUS_BYTE
constexpr ULONG64 kProtoByteData = 2;   // I2C_SMBUS_BYTE_DATA
constexpr ULONG64 kProtoWordData = 3;   // I2C_SMBUS_WORD_DATA
constexpr ULONG64 kProtoBlockData = 5;  // I2C_SMBUS_BLOCK_DATA

std::filesystem::path ExeDir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return std::filesystem::path(buf).parent_path();
}

class MutexGuard {
public:
    explicit MutexGuard(HANDLE m) : m_(m) {
        if (m_) {
            const DWORD w = WaitForSingleObject(m_, 2000);
            ok_ = (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED);
        }
    }
    ~MutexGuard() {
        if (m_ && ok_) ReleaseMutex(m_);
    }
    bool ok() const { return ok_; }

private:
    HANDLE m_;
    bool ok_ = false;
};

class PawnIOSmbus : public SmbusWriteBus {
public:
    ~PawnIOSmbus() override {
        if (handle_) {
            if (portSelected_ && oldPort_ >= 0 && oldPort_ != port_) {
                MutexGuard g(mutex_);
                if (g.ok()) SelectPort(oldPort_, nullptr);  // put the chipset back as we found it
            }
            close_(handle_);
        }
        if (mutex_) CloseHandle(mutex_);
        if (lib_) FreeLibrary(lib_);
    }

    bool Init(int port, std::string& error) {
        port_ = port;
        // PawnIO's installer puts PawnIOLib.dll in Program Files\PawnIO.
        std::vector<std::filesystem::path> candidates;
        wchar_t pf[MAX_PATH];
        if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0)
            candidates.push_back(std::filesystem::path(pf) / L"PawnIO" / L"PawnIOLib.dll");
        candidates.push_back(ExeDir() / L"PawnIOLib.dll");
        for (const auto& p : candidates) {
            lib_ = LoadLibraryExW(p.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (lib_) break;
        }
        if (!lib_) {
            error = "PawnIOLib.dll not found (is PawnIO installed? https://pawnio.eu)";
            return false;
        }
        auto version = reinterpret_cast<FnVersion>(GetProcAddress(lib_, "pawnio_version"));
        open_ = reinterpret_cast<FnOpen>(GetProcAddress(lib_, "pawnio_open"));
        load_ = reinterpret_cast<FnLoad>(GetProcAddress(lib_, "pawnio_load"));
        execute_ = reinterpret_cast<FnExecute>(GetProcAddress(lib_, "pawnio_execute"));
        close_ = reinterpret_cast<FnClose>(GetProcAddress(lib_, "pawnio_close"));
        if (!version || !open_ || !load_ || !execute_ || !close_) {
            error = "PawnIOLib.dll is missing functions (old PawnIO?)";
            return false;
        }
        ULONG v = 0;
        if (version(&v) != S_OK) {
            error = "PawnIO driver not loaded";
            return false;
        }

        const auto module = ExeDir() / L"SmbusPIIX4.bin";
        std::ifstream f(module, std::ios::binary);
        if (!f) {
            error = "SmbusPIIX4.bin not found next to the program";
            return false;
        }
        std::vector<char> blob((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

        HRESULT hr = open_(&handle_);
        if (hr != S_OK) {
            handle_ = nullptr;
            error = hr == E_ACCESSDENIED ? "access denied: run as Administrator"
                                         : "could not open PawnIO";
            return false;
        }
        hr = load_(handle_, reinterpret_cast<const UCHAR*>(blob.data()), blob.size());
        if (hr != S_OK) {
            error = "PawnIO refused the SmbusPIIX4 module (not an AMD chipset?)";
            return false;
        }

        // Identify: must be an AMD SMBus controller.
        ULONG64 in[1] = {0}, out[3] = {0, 0, 0};
        SIZE_T got = 0;
        if (execute_(handle_, "ioctl_identity", in, 1, out, 3, &got) == S_OK) {
            vendor_ = static_cast<int>(out[2] & 0xFFFF);
            device_ = static_cast<int>((out[2] >> 16) & 0xFFFF);
        }
        if (vendor_ != 0x1022) {
            char msg[96];
            std::snprintf(msg, sizeof(msg), "SMBus controller %04X:%04X is not AMD; not using it", vendor_, device_);
            error = msg;
            return false;
        }

        mutex_ = CreateMutexA(nullptr, FALSE, kSmbusMutex);
        MutexGuard g(mutex_);
        if (!g.ok()) {
            error = "another program is holding the SMBus";
            return false;
        }
        if (!SelectPort(port_, &oldPort_)) {
            error = "could not select SMBus port";
            return false;
        }
        portSelected_ = true;
        char name[96];
        std::snprintf(name, sizeof(name), "PawnIO PIIX4 %04X:%04X port %d", vendor_, device_, port_);
        name_ = name;
        return true;
    }

    std::string Name() const override { return name_; }

    int ReadByte(uint8_t address) override { return Xfer(address, kRead, 0, kProtoByte, nullptr, 0); }
    int ReadByteData(uint8_t address, uint8_t command) override {
        return Xfer(address, kRead, command, kProtoByteData, nullptr, 0);
    }
    int WriteWordData(uint8_t address, uint8_t command, uint16_t value) override {
        ULONG64 data[1] = {value};
        return Xfer(address, kWrite, command, kProtoWordData, data, 1);
    }
    int WriteByteData(uint8_t address, uint8_t command, uint8_t value) override {
        ULONG64 data[1] = {value};
        return Xfer(address, kWrite, command, kProtoByteData, data, 1);
    }
    int WriteBlockData(uint8_t address, uint8_t command, const uint8_t* bytes, uint8_t size) override {
        if (size < 1 || size > 32 || !bytes) return -1;
        // [length][data...] packed little-endian into 5 cells (i2c_smbus_data).
        uint8_t packed[40] = {};
        packed[0] = size;
        for (uint8_t i = 0; i < size; ++i) packed[1 + i] = bytes[i];
        ULONG64 data[5] = {};
        for (int i = 0; i < 40; ++i) data[i / 8] |= static_cast<ULONG64>(packed[i]) << (8 * (i % 8));
        return Xfer(address, kWrite, command, kProtoBlockData, data, 5);
    }

private:
    bool SelectPort(int port, int* old) {
        ULONG64 in[1] = {static_cast<ULONG64>(port)}, out[1] = {0};
        SIZE_T got = 0;
        if (execute_(handle_, "ioctl_piix4_port_sel", in, 1, out, 1, &got) != S_OK) return false;
        if (old) *old = static_cast<int>(static_cast<LONG64>(out[0]));
        return true;
    }

    int Xfer(uint8_t address, ULONG64 direction, uint8_t command, ULONG64 protocol,
             const ULONG64* data, SIZE_T dataCells) {
        if (address > 0x7F) return -1;
        // Never write to the SPD hub / EEPROM range, whatever the caller does.
        if (direction == kWrite && address >= 0x50 && address <= 0x57) return -1;
        MutexGuard g(mutex_);
        if (!g.ok()) return -1;
        // Another program may have switched ports since we opened.
        int current = -1;
        if (!SelectPort(port_, &current)) return -1;
        ULONG64 in[9] = {address, direction, command, protocol, 0, 0, 0, 0, 0};
        for (SIZE_T i = 0; i < dataCells && i < 5; ++i) in[4 + i] = data[i];
        ULONG64 out[1] = {0};
        SIZE_T got = 0;
        if (execute_(handle_, "ioctl_smbus_xfer", in, 4 + dataCells, out, 1, &got) != S_OK) return -1;
        return direction == kRead ? static_cast<int>(out[0] & 0xFF) : 0;
    }

    HMODULE lib_ = nullptr;
    FnOpen open_ = nullptr;
    FnLoad load_ = nullptr;
    FnExecute execute_ = nullptr;
    FnClose close_ = nullptr;
    HANDLE handle_ = nullptr;
    HANDLE mutex_ = nullptr;
    int port_ = 0;
    int oldPort_ = -1;
    bool portSelected_ = false;
    int vendor_ = 0, device_ = 0;
    std::string name_;
};

}  // namespace

std::unique_ptr<SmbusWriteBus> OpenPawnIOPiix4Writable(int port, std::string& error) {
    auto bus = std::make_unique<PawnIOSmbus>();
    if (!bus->Init(port, error)) return nullptr;
    return bus;
}

std::unique_ptr<SmbusBus> OpenPawnIOPiix4(int port, std::string& error) {
    return OpenPawnIOPiix4Writable(port, error);
}

#else

std::unique_ptr<SmbusWriteBus> OpenPawnIOPiix4Writable(int, std::string& error) {
    error = "PawnIO SMBus access is Windows-only";
    return nullptr;
}


std::unique_ptr<SmbusBus> OpenPawnIOPiix4(int, std::string& error) {
    error = "PawnIO SMBus access is Windows-only";
    return nullptr;
}

#endif
