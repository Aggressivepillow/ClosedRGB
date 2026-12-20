#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// PC temperatures for the Ryujin LCD (and anything else that wants them).
//
// Sources, in order:
//  1. AIDA64's shared memory ("AIDA64_SensorValues"), when AIDA64 runs with
//     File > Preferences > Hardware Monitoring > External Applications >
//     "Enable shared memory" ticked. Every AIDA64 sensor is available by id.
//  2. CPU: AMD Zen Tctl over PawnIO's signed AMDFamily17 module (Windows,
//     Administrator) or k10temp hwmon (Linux).
//  3. GPU: Windows' own GPU temperature (D3DKMT adapter perf data, what Task
//     Manager shows) or amdgpu hwmon (Linux). The hottest GPU is used.
// Everything here only reads.

namespace Aida64 {

// One <kind><id>..</id><label>..</label><value>..</value></kind> entry.
// kind: sys, temp, fan, duty, volt, pwr, curr.
struct Sensor {
    std::string kind, id, label, value;
};
std::vector<Sensor> Parse(const std::string& xml);

// The CPU / GPU temperature among AIDA64's sensors (best effort; ids differ
// by system). Returns false if none fits.
bool PickCpuTemp(const std::vector<Sensor>& sensors, float& c, std::string& from);
bool PickGpuTemp(const std::vector<Sensor>& sensors, float& c, std::string& from);
// CPU clock (SCPUCLK, MHz).
bool PickCpuClock(const std::vector<Sensor>& sensors, float& mhz);
// GPU utilisation (SGPU1UTI, SGPU2UTI, ...): the busiest GPU.
bool PickGpuLoad(const std::vector<Sensor>& sensors, float& percent);

}  // namespace Aida64

// CPU busy percent from two cumulative (idle, total) tick samples.
// Task Manager's "Speed": base MHz x "% Processor Performance" / 100.
std::optional<float> CpuSpeedMHz(double baseMHz, double performancePercent);

std::optional<float> CpuLoadPercent(uint64_t idle0, uint64_t total0, uint64_t idle1, uint64_t total1);

namespace AmdTctl {
// SMN 0x00059800 (THM_TCON_CUR_TMP). Same decoding as Linux k10temp.
constexpr uint32_t kSmnAddress = 0x00059800;
float Decode(uint32_t raw);
}  // namespace AmdTctl

struct HostReadings {
    bool aidaOk = false;  // AIDA64 shared memory found
    std::vector<Aida64::Sensor> aida;
    std::optional<float> cpuC;
    std::string cpuFrom;  // e.g. "AIDA64 TCPUDIO", "PawnIO Tctl"
    std::optional<float> gpuC;
    std::string gpuFrom;
    std::optional<float> cpuLoad;  // percent, since the previous Read()
    std::optional<float> cpuMHz;   // current speed (AIDA64, else Windows' counters like Task Manager)
    std::optional<float> gpuLoad;  // percent (AIDA64 only)
    std::optional<float> ramUsed;  // percent
    std::optional<float> ramUsedGB;
    std::string notes;  // why a fallback is unavailable (diagnostics)
};

class HostSensors {
public:
    virtual ~HostSensors() = default;
    virtual HostReadings Read() = 0;

    // The real sources for this platform (never null).
    static std::shared_ptr<HostSensors> Open();
};
