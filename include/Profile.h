#pragma once

#include <string>
#include <vector>
#include "Color.h"
#include "Effect.h"

struct DeviceState {
    std::string deviceName;
    Color color;
    Effect effect;
};

struct Profile {
    std::string name;
    std::vector<DeviceState> devices;
};

class ProfileManager {
public:
    static bool Save(const std::string& path, const Profile& profile);
    static bool Load(const std::string& path, Profile& profile);
    static std::vector<std::string> ListProfiles(const std::string& directory = ".");
};
