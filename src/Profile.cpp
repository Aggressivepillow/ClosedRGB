#include "Profile.h"
#include "Logger.h"
#include <fstream>
#include <sstream>
#include <filesystem>

bool ProfileManager::Save(const std::string& path, const Profile& profile) {
    std::ofstream file(path);
    if (!file) {
        LOG_ERROR("Failed to save profile: " << path);
        return false;
    }

    file << "# ClosedRGB Profile: " << profile.name << "\n";
    for (const auto& d : profile.devices) {
        file << d.deviceName << ","
             << static_cast<int>(d.color.r) << ","
             << static_cast<int>(d.color.g) << ","
             << static_cast<int>(d.color.b) << ","
             << d.effect.name << "\n";
    }
    LOG_INFO("Saved profile '" << profile.name << "' to " << path);
    return true;
}

bool ProfileManager::Load(const std::string& path, Profile& profile) {
    std::ifstream file(path);
    if (!file) return false;

    profile.devices.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            if (line.find("Profile:") != std::string::npos) {
                profile.name = line.substr(line.find(':') + 2);
            }
            continue;
        }
        std::stringstream ss(line);
        std::string name, effectName;
        int r, g, b;
        char comma;
        if (std::getline(ss, name, ',') &&
            (ss >> r >> comma >> g >> comma >> b >> comma) &&
            std::getline(ss, effectName)) {
            DeviceState s;
            s.deviceName = name;
            s.color = Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
            s.effect.name = effectName;
            profile.devices.push_back(s);
        }
    }
    LOG_INFO("Loaded profile '" << profile.name << "'");
    return true;
}

std::vector<std::string> ProfileManager::ListProfiles(const std::string& directory) {
    std::vector<std::string> result;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().extension() == ".profile") {
            result.push_back(entry.path().string());
        }
    }
    return result;
}
