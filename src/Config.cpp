#include "Config.h"
#include "Logger.h"
#include <fstream>
#include <sstream>

// Extremely simple text format for now:
// name,r,g,b,mode
// One device per line.

bool Config::Save(const std::string& path, const std::vector<DeviceProfile>& profiles) {
    std::ofstream file(path);
    if (!file) {
        LOG_ERROR("Failed to open config for writing: " << path);
        return false;
    }

    for (const auto& p : profiles) {
        file << p.name << ","
             << static_cast<int>(p.color.r) << ","
             << static_cast<int>(p.color.g) << ","
             << static_cast<int>(p.color.b) << ","
             << p.mode << "\n";
    }
    LOG_INFO("Saved " << profiles.size() << " profiles to " << path);
    return true;
}

bool Config::Load(const std::string& path, std::vector<DeviceProfile>& profiles) {
    std::ifstream file(path);
    if (!file) {
        LOG_WARN("Config file not found: " << path);
        return false;
    }

    profiles.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string name, mode;
        int r, g, b;
        char comma;

        if (std::getline(ss, name, ',') &&
            (ss >> r >> comma >> g >> comma >> b >> comma) &&
            std::getline(ss, mode)) {
            DeviceProfile p;
            p.name = name;
            p.color = Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
            p.mode = mode;
            profiles.push_back(p);
        }
    }
    LOG_INFO("Loaded " << profiles.size() << " profiles from " << path);
    return true;
}
