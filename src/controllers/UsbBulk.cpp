#include "controllers/UsbBulk.h"

#ifdef _WIN32

#include <windows.h>
#include <setupapi.h>
#include <winusb.h>

#include <cstdio>
#include <cwctype>
#include <string>
#include <vector>

namespace {

// DeviceInterfaceGUID of the Ryujin III WB's WinUSB interface (MI_00), from
// the device's registry "Device Parameters".
const GUID kRyujinWinUsb = {0x2EECBE84, 0x2271, 0x418B, {0x8B, 0x49, 0x1D, 0x2C, 0xD0, 0x35, 0x27, 0xB9}};
constexpr UCHAR kPipeOut = 0x01;
constexpr ULONG kTimeoutMs = 2000;

class WinUsbBulk : public BulkOut {
public:
    WinUsbBulk(HANDLE file, WINUSB_INTERFACE_HANDLE usb) : file_(file), usb_(usb) {}
    ~WinUsbBulk() override {
        WinUsb_Free(usb_);
        CloseHandle(file_);
    }
    bool Write(const uint8_t* data, size_t size) override {
        if (!data || size == 0 || size > 0x10000) return false;
        ULONG sent = 0;
        // Synchronous (no OVERLAPPED); the pipe timeout bounds it.
        if (!WinUsb_WritePipe(usb_, kPipeOut, const_cast<PUCHAR>(data), static_cast<ULONG>(size), &sent, nullptr)) {
            const DWORD e = GetLastError();
            error_ = "WinUSB error " + std::to_string(e) +
                     (e == ERROR_SEM_TIMEOUT ? " (timeout)" : e == ERROR_GEN_FAILURE ? " (endpoint stalled)" : "") +
                     ", " + std::to_string(sent) + " of " + std::to_string(size) + " bytes";
            return false;
        }
        if (sent != size) {
            error_ = "short write: " + std::to_string(sent) + " of " + std::to_string(size) + " bytes";
            return false;
        }
        return true;
    }
    std::string LastError() const override { return error_; }
    void Reset() override {
        WinUsb_AbortPipe(usb_, kPipeOut);
        WinUsb_ResetPipe(usb_, kPipeOut);
    }

private:
    HANDLE file_;
    WINUSB_INTERFACE_HANDLE usb_;
    std::string error_;
};

std::wstring Lower(std::wstring s) {
    for (auto& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

}  // namespace

std::unique_ptr<BulkOut> OpenRyujinBulk(uint16_t vid, uint16_t pid, std::string& error) {
    wchar_t want[32];
    std::swprintf(want, 32, L"vid_%04x&pid_%04x", vid, pid);
    HDEVINFO set = SetupDiGetClassDevsW(&kRyujinWinUsb, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) {
        error = "could not list WinUSB devices";
        return nullptr;
    }
    std::wstring path;
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(iface);
    for (DWORD i = 0; path.empty() && SetupDiEnumDeviceInterfaces(set, nullptr, &kRyujinWinUsb, i, &iface); ++i) {
        DWORD need = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &iface, nullptr, 0, &need, nullptr);
        if (need < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<uint8_t> buf(need);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &iface, detail, need, nullptr, nullptr)) continue;
        const std::wstring p = detail->DevicePath;
        if (Lower(p).find(want) != std::wstring::npos) path = p;
    }
    SetupDiDestroyDeviceInfoList(set);
    if (path.empty()) {
        error = "the screen's picture interface (WinUSB) was not found";
        return nullptr;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        error = e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION
                    ? "another program is using the screen (error " + std::to_string(e) +
                          "; close AIDA64 / Armoury Crate's screen control)"
                    : "could not open the screen's picture interface (error " + std::to_string(e) + ")";
        return nullptr;
    }
    WINUSB_INTERFACE_HANDLE usb = nullptr;
    if (!WinUsb_Initialize(file, &usb)) {
        error = "WinUSB refused the screen's picture interface (error " + std::to_string(GetLastError()) + ")";
        CloseHandle(file);
        return nullptr;
    }
    ULONG timeout = kTimeoutMs;
    WinUsb_SetPipePolicy(usb, kPipeOut, PIPE_TRANSFER_TIMEOUT, sizeof(timeout), &timeout);
    return std::make_unique<WinUsbBulk>(file, usb);
}

#else

std::unique_ptr<BulkOut> OpenRyujinBulk(uint16_t, uint16_t, std::string& error) {
    error = "picture streaming to the Ryujin is Windows-only for now";
    return nullptr;
}

#endif
