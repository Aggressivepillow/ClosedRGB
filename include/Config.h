#pragma once

#include <string>
#include <vector>
#include "Color.h"

// Very simple profile storage stub.
// Can later be replaced with JSON or a proper config file.
struct DeviceProfile {
    std::string name;
    Color color;
    std::string mode = "Static";
};

class Config {
public:
    static bool Save(const std::string& path, const std::vector<DeviceProfile>& profiles);
    static bool Load(const std::string& path, std::vector<DeviceProfile>& profiles);
};
