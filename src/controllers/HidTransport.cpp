#include "controllers/HidTransport.h"

#ifdef HAVE_HIDAPI
#include <hidapi.h>
#include <mutex>

namespace {

bool EnsureHidInit() {
    static std::once_flag flag;
    static bool ok = false;
    std::call_once(flag, [] { ok = (hid_init() == 0); });
    return ok;
}

class HidapiTransport : public HidTransport {
public:
    explicit HidapiTransport(hid_device* dev) : dev_(dev) {}
    ~HidapiTransport() override { hid_close(dev_); }

    bool Write(const std::vector<uint8_t>& report) override {
        return hid_write(dev_, report.data(), report.size()) == static_cast<int>(report.size());
    }

    int Read(std::vector<uint8_t>& out, size_t maxLen, int timeoutMs) override {
        out.assign(maxLen, 0);
        int n = hid_read_timeout(dev_, out.data(), maxLen, timeoutMs);
        if (n < 0) {
            out.clear();
            return -1;
        }
        out.resize(static_cast<size_t>(n));
        return n;
    }

    bool SendFeature(const std::vector<uint8_t>& report) override {
        return hid_send_feature_report(dev_, report.data(), report.size()) ==
               static_cast<int>(report.size());
    }

    int GetFeature(uint8_t reportId, std::vector<uint8_t>& out, size_t maxLen) override {
        out.assign(maxLen, 0);
        if (!out.empty()) out[0] = reportId;
        int n = hid_get_feature_report(dev_, out.data(), maxLen);
        if (n < 0) {
            out.clear();
            return -1;
        }
        out.resize(static_cast<size_t>(n));
        return n;
    }

private:
    hid_device* dev_;
};

} // namespace

std::string FindHidPath(uint16_t vid, uint16_t pid, int interfaceNumber,
                        uint16_t usagePage, uint16_t usage) {
    if (!EnsureHidInit()) return "";
    std::string path;
    hid_device_info* info = hid_enumerate(vid, pid);
    for (hid_device_info* cur = info; cur; cur = cur->next) {
        if (interfaceNumber >= 0 && cur->interface_number != interfaceNumber) continue;
        // usage_page/usage are 0 on Linux hidraw builds older than hidapi 0.10;
        // only filter on them when the platform reports them.
        if (usagePage != 0 && cur->usage_page != 0 && cur->usage_page != usagePage) continue;
        if (usage != 0 && cur->usage != 0 && cur->usage != usage) continue;
        if (cur->path) {
            path = cur->path;
            break;
        }
    }
    hid_free_enumeration(info);
    return path;
}

std::vector<HidInterfaceInfo> ListHidInterfaces(uint16_t vid, uint16_t pid) {
    std::vector<HidInterfaceInfo> out;
    if (!EnsureHidInit()) return out;
    hid_device_info* info = hid_enumerate(vid, pid);
    for (hid_device_info* cur = info; cur; cur = cur->next) {
        HidInterfaceInfo i;
        i.path = cur->path ? cur->path : "";
        i.interfaceNumber = cur->interface_number;
        i.usagePage = cur->usage_page;
        i.usage = cur->usage;
        out.push_back(i);
    }
    hid_free_enumeration(info);
    return out;
}

std::unique_ptr<HidTransport> OpenHidTransport(const std::string& path) {
    if (path.empty() || !EnsureHidInit()) return nullptr;
    hid_device* dev = hid_open_path(path.c_str());
    if (!dev) return nullptr;
    return std::make_unique<HidapiTransport>(dev);
}

#else

std::string FindHidPath(uint16_t, uint16_t, int, uint16_t, uint16_t) { return ""; }
std::vector<HidInterfaceInfo> ListHidInterfaces(uint16_t, uint16_t) { return {}; }
std::unique_ptr<HidTransport> OpenHidTransport(const std::string&) { return nullptr; }

#endif
