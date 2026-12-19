#pragma once

#include <string>
#include <vector>
#include "Color.h"

struct DeviceProfile {
    std::string name;
    Color color;
    std::string mode = "Static";
};

class Config {
public:
    static bool Save(const std::string& path, const std::vector<DeviceProfile>& profiles);
    static bool Load(const std::string& path, std::vector<DeviceProfile>& profiles);

    static void SetLastProfile(const std::string& name);
    static std::string GetLastProfile();

    static bool ExportAll(const std::string& path);
    static bool ImportAll(const std::string& path);
};
