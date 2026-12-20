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
    // Paths of *.profile files in `directory` (default: the settings folder).
    // Returns an empty list if the folder does not exist.
    static std::vector<std::string> ListProfiles(const std::string& directory = "");
};
