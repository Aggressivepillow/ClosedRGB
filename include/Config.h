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
    // Default-color file: one "name,r,g,b,mode" line per device.
    // Text fields are percent-escaped (',' -> %2C), so names may contain commas.
    static bool Save(const std::string& path, const std::vector<DeviceProfile>& profiles);
    static bool Load(const std::string& path, std::vector<DeviceProfile>& profiles);

    static void SetLastProfile(const std::string& name);
    static std::string GetLastProfile();

    // Copy the defaults file to / from a user-chosen path.
    static bool ExportAll(const std::string& path);
    static bool ImportAll(const std::string& path);

    // Full path of a file in the settings folder (Platform::GetConfigDir()).
    static std::string PathFor(const std::string& fileName);

    // For reading: the settings-folder path if that file exists; otherwise the
    // same name in the current directory if it exists there (files written by
    // older versions); otherwise the settings-folder path.
    static std::string ResolveForRead(const std::string& fileName);

    // Profile names become file names. Allowed: letters, digits, space, '-',
    // '_' and '.', 1-64 characters, not starting with '.'.
    static bool IsSafeName(const std::string& name);

    // Path of "<name>.profile" in the settings folder (ResolveForRead rules
    // when forReading is true). Returns "" if the name is not safe.
    static std::string ProfilePath(const std::string& name, bool forReading);

    // Percent-escaping for text fields in comma-separated files.
    static std::string Escape(const std::string& text);
    static std::string Unescape(const std::string& text);

    // Split a line on ',' (no escaping applied).
    static std::vector<std::string> Split(const std::string& line);

    // Parse a whole-string integer in [minValue, maxValue].
    static bool ParseInt(const std::string& text, int minValue, int maxValue, int& out);
};
