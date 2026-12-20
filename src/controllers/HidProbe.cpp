#include "controllers/HidProbe.h"

#ifdef HAVE_HIDAPI
#include <hidapi.h>
#include <mutex>

HidPresence ProbeHid(uint16_t vid, uint16_t pid) {
    static std::once_flag initFlag;
    static bool initOk = false;
    std::call_once(initFlag, [] { initOk = (hid_init() == 0); });
    if (!initOk) return HidPresence::Unavailable;

    hid_device_info* info = hid_enumerate(vid, pid);
    const bool found = (info != nullptr);
    hid_free_enumeration(info);
    return found ? HidPresence::Found : HidPresence::NotFound;
}

#else

HidPresence ProbeHid(uint16_t, uint16_t) {
    return HidPresence::Unavailable;
}

#endif
