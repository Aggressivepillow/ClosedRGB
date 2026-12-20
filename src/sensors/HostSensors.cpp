#include "sensors/HostSensors.h"
#include "Logger.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

// ---------------------------------------------------------------------------
// Pure helpers (all platforms, unit-tested)
// ---------------------------------------------------------------------------

namespace {

std::string Between(const std::string& s, const std::string& open, const std::string& close, size_t from,
                    size_t limit) {
    const size_t a = s.find(open, from);
    if (a == std::string::npos || a >= limit) return {};
    const size_t start = a + open.size();
    const size_t b = s.find(close, start);
    if (b == std::string::npos || b > limit) return {};
    return s.substr(start, b - start);
}

bool ToFloat(const std::string& text, float& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    if (end == text.c_str()) return false;
    out = static_cast<float>(v);
    return true;
}

bool Plausible(float c) { return c > 1.0f && c < 125.0f; }

}  // namespace

namespace Aida64 {

std::vector<Sensor> Parse(const std::string& xml) {
    // Flat list of <kind><id>..</id><label>..</label><value>..</value></kind>,
    // no root element.
    std::vector<Sensor> out;
    size_t pos = 0;
    while (out.size() < 2000) {
        const size_t lt = xml.find('<', pos);
        if (lt == std::string::npos) break;
        const size_t gt = xml.find('>', lt);
        if (gt == std::string::npos) break;
        const std::string kind = xml.substr(lt + 1, gt - lt - 1);
        if (kind.empty() || kind[0] == '/' || kind.size() > 8) {
            pos = gt + 1;
            continue;
        }
        const std::string close = "</" + kind + ">";
        const size_t end = xml.find(close, gt);
        if (end == std::string::npos) break;
        Sensor s;
        s.kind = kind;
        s.id = Between(xml, "<id>", "</id>", gt, end);
        s.label = Between(xml, "<label>", "</label>", gt, end);
        s.value = Between(xml, "<value>", "</value>", gt, end);
        if (!s.id.empty()) out.push_back(std::move(s));
        pos = end + close.size();
    }
    return out;
}

bool PickCpuTemp(const std::vector<Sensor>& sensors, float& c, std::string& from) {
    // AMD: "CPU Diode" (TCPUDIO) is Tctl/Tdie; "CPU" (TCPU) is the board's own
    // reading. Package (TCPUPKG) is Intel's.
    for (const char* id : {"TCPUDIO", "TCPUPKG", "TCPU"}) {
        for (const auto& s : sensors) {
            float v = 0;
            if (s.kind == "temp" && s.id == id && ToFloat(s.value, v) && Plausible(v)) {
                c = v;
                from = "AIDA64 " + s.id;
                return true;
            }
        }
    }
    return false;
}

bool PickGpuTemp(const std::vector<Sensor>& sensors, float& c, std::string& from) {
    // TGPU1, TGPU2 (GPU core) or TGPU1DIO, ... (GPU diode): the hottest GPU.
    // Hotspot / memory / VRM readings have other ids and are skipped.
    bool found = false;
    for (const auto& s : sensors) {
        if (s.kind != "temp" || s.id.rfind("TGPU", 0) != 0) continue;
        std::string rest = s.id.substr(4);
        size_t digits = 0;
        while (digits < rest.size() && std::isdigit(static_cast<unsigned char>(rest[digits]))) ++digits;
        const std::string tail = rest.substr(digits);
        if (!(tail.empty() || tail == "DIO")) continue;
        float v = 0;
        if (!ToFloat(s.value, v) || !Plausible(v)) continue;
        if (!found || v > c) {
            c = v;
            from = "AIDA64 " + s.id;
            found = true;
        }
    }
    return found;
}

}  // namespace Aida64

namespace AmdTctl {

float Decode(uint32_t raw) {
    // Linux drivers/hwmon/k10temp.c: bits 31:21 in 1/8 degree; "range select"
    // (bit 19) or TJ_SEL == 3 (bits 17:16) means the value is offset by 49.
    float c = static_cast<float>(raw >> 21) * 0.125f;
    if ((raw & (1u << 19)) || ((raw >> 16) & 0x3u) == 0x3u) c -= 49.0f;
    return c;
}

}  // namespace AmdTctl

// ---------------------------------------------------------------------------
// Windows
// ---------------------------------------------------------------------------
#ifdef _WIN32

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

std::filesystem::path ExeDir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return std::filesystem::path(buf).parent_path();
}

// AIDA64 shared memory (read-only).
bool ReadAida(std::string& xml) {
    HANDLE map = OpenFileMappingA(FILE_MAP_READ, FALSE, "AIDA64_SensorValues");
    if (!map) return false;
    const char* view = static_cast<const char*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
    bool ok = false;
    if (view) {
        MEMORY_BASIC_INFORMATION mbi{};
        const size_t size = VirtualQuery(view, &mbi, sizeof(mbi)) ? mbi.RegionSize : 0;
        size_t len = 0;
        while (len < size && view[len] != '\0') ++len;
        xml.assign(view, len);
        ok = true;
        UnmapViewOfFile(view);
    }
    CloseHandle(map);
    return ok;
}

// AMD CPU Tctl through PawnIO's signed AMDFamily17 module
// (LibreHardwareMonitor / PawnIO.Modules, LGPL-2.1). Read-only: the module's
// ioctl_read_smn reads one SMN register.
class PawnIOTctl {
public:
    ~PawnIOTctl() {
        if (handle_) close_(handle_);
        if (mutex_) CloseHandle(mutex_);
        if (lib_) FreeLibrary(lib_);
    }

    bool Init(std::string& error) {
        using FnVersion = HRESULT(WINAPI*)(PULONG);
        wchar_t pf[MAX_PATH];
        if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0)
            lib_ = LoadLibraryExW((std::filesystem::path(pf) / L"PawnIO" / L"PawnIOLib.dll").c_str(), nullptr,
                                  LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib_) {
            error = "PawnIO not installed";
            return false;
        }
        auto version = reinterpret_cast<FnVersion>(GetProcAddress(lib_, "pawnio_version"));
        open_ = reinterpret_cast<FnOpen>(GetProcAddress(lib_, "pawnio_open"));
        load_ = reinterpret_cast<FnLoad>(GetProcAddress(lib_, "pawnio_load"));
        execute_ = reinterpret_cast<FnExecute>(GetProcAddress(lib_, "pawnio_execute"));
        close_ = reinterpret_cast<FnClose>(GetProcAddress(lib_, "pawnio_close"));
        ULONG v = 0;
        if (!version || !open_ || !load_ || !execute_ || !close_ || version(&v) != S_OK) {
            error = "PawnIO driver not usable";
            return false;
        }
        std::ifstream f(ExeDir() / L"AMDFamily17.bin", std::ios::binary);
        if (!f) {
            error = "AMDFamily17.bin not found next to the program";
            return false;
        }
        std::vector<char> blob((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (open_(&handle_) != S_OK) {
            handle_ = nullptr;
            error = "PawnIO needs Administrator rights";
            return false;
        }
        if (load_(handle_, reinterpret_cast<const UCHAR*>(blob.data()), blob.size()) != S_OK) {
            error = "PawnIO refused AMDFamily17 (not an AMD Zen CPU?)";
            return false;
        }
        // Shared with other monitoring tools for PCI / SMN access.
        mutex_ = CreateMutexA(nullptr, FALSE, "Global\\Access_PCI");
        return true;
    }

    bool Read(float& c) {
        bool locked = false;
        if (mutex_) {
            const DWORD w = WaitForSingleObject(mutex_, 200);
            locked = (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED);
            if (!locked) return false;
        }
        ULONG64 in[1] = {AmdTctl::kSmnAddress}, out[1] = {0};
        SIZE_T got = 0;
        const HRESULT hr = execute_(handle_, "ioctl_read_smn", in, 1, out, 1, &got);
        if (locked) ReleaseMutex(mutex_);
        if (hr != S_OK || got < 1) return false;
        c = AmdTctl::Decode(static_cast<uint32_t>(out[0]));
        return Plausible(c);
    }

private:
    using FnOpen = HRESULT(WINAPI*)(PHANDLE);
    using FnLoad = HRESULT(WINAPI*)(HANDLE, const UCHAR*, SIZE_T);
    using FnExecute = HRESULT(WINAPI*)(HANDLE, PCSTR, const ULONG64*, SIZE_T, PULONG64, SIZE_T, PSIZE_T);
    using FnClose = HRESULT(WINAPI*)(HANDLE);
    HMODULE lib_ = nullptr;
    FnOpen open_ = nullptr;
    FnLoad load_ = nullptr;
    FnExecute execute_ = nullptr;
    FnClose close_ = nullptr;
    HANDLE handle_ = nullptr;
    HANDLE mutex_ = nullptr;
};

// GPU temperature from the Windows graphics kernel (D3DKMT adapter perf
// data, WDDM 2.4+; what Task Manager shows). Declared here so no DDK header
// is needed. Layouts from the Windows SDK's d3dkmthk.h.
namespace kmt {
using HANDLE_T = UINT;
struct AdapterInfo {
    HANDLE_T hAdapter;
    LUID AdapterLuid;
    ULONG NumOfSources;
    BOOL bPrecisePresentRegionsPreferred;
};
struct EnumAdapters2 {
    ULONG NumAdapters;
    AdapterInfo* pAdapters;
};
struct QueryAdapterInfo {
    HANDLE_T hAdapter;
    int Type;  // KMTQUERYADAPTERINFOTYPE
    VOID* pPrivateDriverData;
    UINT PrivateDriverDataSize;
};
struct CloseAdapter {
    HANDLE_T hAdapter;
};
struct AdapterPerfData {
    UINT32 PhysicalAdapterIndex;
    ULONGLONG MemoryFrequency;
    ULONGLONG MaxMemoryFrequency;
    ULONGLONG MaxMemoryFrequencyOC;
    ULONGLONG MemoryBandwidth;
    ULONGLONG PCIEBandwidth;
    ULONG FanRPM;
    ULONG Power;
    ULONG Temperature;  // deci-Celsius
    UCHAR PowerStateOverride;
};
constexpr int kQueryAdapterPerfData = 62;  // KMTQAITYPE_ADAPTERPERFDATA
using FnEnum = LONG(APIENTRY*)(EnumAdapters2*);
using FnQuery = LONG(APIENTRY*)(const QueryAdapterInfo*);
using FnClose = LONG(APIENTRY*)(const CloseAdapter*);
}  // namespace kmt

bool ReadGpuKmt(float& hottest, std::string& note) {
    HMODULE gdi = GetModuleHandleW(L"gdi32.dll");
    if (!gdi) gdi = LoadLibraryW(L"gdi32.dll");
    if (!gdi) return false;
    auto enumAdapters = reinterpret_cast<kmt::FnEnum>(GetProcAddress(gdi, "D3DKMTEnumAdapters2"));
    auto query = reinterpret_cast<kmt::FnQuery>(GetProcAddress(gdi, "D3DKMTQueryAdapterInfo"));
    auto closeAdapter = reinterpret_cast<kmt::FnClose>(GetProcAddress(gdi, "D3DKMTCloseAdapter"));
    if (!enumAdapters || !query || !closeAdapter) {
        note += "GPU: D3DKMT not available. ";
        return false;
    }
    kmt::EnumAdapters2 e{};
    if (enumAdapters(&e) != 0 || e.NumAdapters == 0 || e.NumAdapters > 64) return false;
    std::vector<kmt::AdapterInfo> adapters(e.NumAdapters);
    e.pAdapters = adapters.data();
    if (enumAdapters(&e) != 0) return false;
    bool found = false;
    for (ULONG i = 0; i < e.NumAdapters; ++i) {
        kmt::AdapterPerfData perf{};
        kmt::QueryAdapterInfo q{adapters[i].hAdapter, kmt::kQueryAdapterPerfData, &perf, sizeof(perf)};
        if (query(&q) == 0) {
            const float c = static_cast<float>(perf.Temperature) / 10.0f;
            if (Plausible(c) && (!found || c > hottest)) {
                hottest = c;
                found = true;
            }
        }
        kmt::CloseAdapter cl{adapters[i].hAdapter};
        closeAdapter(&cl);
    }
    if (!found) note += "GPU: driver reports no temperature. ";
    return found;
}

class WindowsHostSensors : public HostSensors {
public:
    HostReadings Read() override {
        HostReadings r;
        std::string xml;
        if (ReadAida(xml)) {
            r.aidaOk = true;
            r.aida = Aida64::Parse(xml);
            float c = 0;
            if (Aida64::PickCpuTemp(r.aida, c, r.cpuFrom)) r.cpuC = c;
            if (Aida64::PickGpuTemp(r.aida, c, r.gpuFrom)) r.gpuC = c;
        } else {
            r.notes += "AIDA64 shared memory off or AIDA64 not running. ";
        }
        if (!r.cpuC) {
            if (!tctlTried_) {
                tctlTried_ = true;
                auto t = std::make_unique<PawnIOTctl>();
                if (t->Init(tctlError_)) tctl_ = std::move(t);
                else LOG_INFO("CPU temperature via PawnIO unavailable: " << tctlError_);
            }
            float c = 0;
            if (tctl_ && tctl_->Read(c)) {
                r.cpuC = c;
                r.cpuFrom = "PawnIO Tctl";
            } else if (!tctlError_.empty()) {
                r.notes += "CPU: " + tctlError_ + ". ";
            }
        }
        if (!r.gpuC) {
            float c = 0;
            if (ReadGpuKmt(c, r.notes)) {
                r.gpuC = c;
                r.gpuFrom = "Windows GPU sensor";
            }
        }
        return r;
    }

private:
    bool tctlTried_ = false;
    std::string tctlError_;
    std::unique_ptr<PawnIOTctl> tctl_;
};

}  // namespace

std::shared_ptr<HostSensors> HostSensors::Open() { return std::make_shared<WindowsHostSensors>(); }

// ---------------------------------------------------------------------------
// Linux: hwmon (k10temp Tctl, amdgpu edge)
// ---------------------------------------------------------------------------
#else

#include <filesystem>
#include <fstream>

namespace {

std::string ReadFirstLine(const std::filesystem::path& p) {
    std::ifstream f(p);
    std::string s;
    std::getline(f, s);
    return s;
}

class LinuxHostSensors : public HostSensors {
public:
    HostReadings Read() override {
        HostReadings r;
        r.notes = "AIDA64 is Windows-only. ";
        std::error_code ec;
        const std::filesystem::path root("/sys/class/hwmon");
        for (const auto& dir : std::filesystem::directory_iterator(root, ec)) {
            const std::string name = ReadFirstLine(dir.path() / "name");
            float c = 0;
            if (!ToFloat(ReadFirstLine(dir.path() / "temp1_input"), c)) continue;
            c /= 1000.0f;
            if (!Plausible(c)) continue;
            if ((name == "k10temp" || name == "coretemp") && !r.cpuC) {
                r.cpuC = c;
                r.cpuFrom = "hwmon " + name;
            } else if ((name == "amdgpu" || name == "nouveau") && (!r.gpuC || c > *r.gpuC)) {
                r.gpuC = c;
                r.gpuFrom = "hwmon " + name;
            }
        }
        return r;
    }
};

}  // namespace

std::shared_ptr<HostSensors> HostSensors::Open() { return std::make_shared<LinuxHostSensors>(); }

#endif
