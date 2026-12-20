#include "Config.h"
#include "Logger.h"
#include "Platform.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace {
const char* kDefaultsFile = "defaults.cfg";
const char* kLastProfileFile = "last_profile.txt";

bool FileExists(const std::string& path) {
    std::error_code ec;
    return fs::is_regular_file(path, ec);
}
}

std::string Config::Escape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '%':  out += "%25"; break;
            case ',':  out += "%2C"; break;
            case '\n': out += "%0A"; break;
            case '\r': out += "%0D"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::string Config::Unescape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            std::string code = text.substr(i + 1, 2);
            if (code == "25") { out += '%'; i += 2; continue; }
            if (code == "2C" || code == "2c") { out += ','; i += 2; continue; }
            if (code == "0A" || code == "0a") { out += '\n'; i += 2; continue; }
            if (code == "0D" || code == "0d") { out += '\r'; i += 2; continue; }
        }
        out += text[i];
    }
    return out;
}

std::vector<std::string> Config::Split(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (char c : line) {
        if (c == ',') {
            fields.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    fields.push_back(current);
    return fields;
}

bool Config::ParseInt(const std::string& text, int minValue, int maxValue, int& out) {
    if (text.empty() || text.size() > 11) return false;
    size_t i = 0;
    bool negative = false;
    if (text[0] == '-' || text[0] == '+') {
        negative = (text[0] == '-');
        i = 1;
        if (text.size() == 1) return false;
    }
    long long value = 0;
    for (; i < text.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return false;
        value = value * 10 + (text[i] - '0');
    }
    if (negative) value = -value;
    if (value < minValue || value > maxValue) return false;
    out = static_cast<int>(value);
    return true;
}

bool Config::Save(const std::string& path, const std::vector<DeviceProfile>& profiles) {
    std::ofstream file(path);
    if (!file) {
        LOG_ERROR("Failed to open config for writing: " << path);
        return false;
    }

    for (const auto& p : profiles) {
        file << Escape(p.name) << ","
             << static_cast<int>(p.color.r) << ","
             << static_cast<int>(p.color.g) << ","
             << static_cast<int>(p.color.b) << ","
             << Escape(p.mode) << "\n";
    }
    file.flush();
    if (!file) {
        LOG_ERROR("Failed while writing config: " << path);
        return false;
    }
    LOG_INFO("Saved " << profiles.size() << " default colors to " << path);
    return true;
}

bool Config::Load(const std::string& path, std::vector<DeviceProfile>& profiles) {
    std::ifstream file(path);
    if (!file) {
        LOG_INFO("Config file not found: " << path);
        return false;
    }

    profiles.clear();
    std::string line;
    int lineNo = 0;
    while (std::getline(file, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        // Parse from the right so names saved by older versions with a raw
        // comma in them still load.
        std::vector<std::string> f = Split(line);
        if (f.size() < 5) {
            LOG_WARN(path << ":" << lineNo << ": skipped malformed line");
            continue;
        }
        const size_t n = f.size();
        int r, g, b;
        if (!ParseInt(f[n - 4], 0, 255, r) || !ParseInt(f[n - 3], 0, 255, g) ||
            !ParseInt(f[n - 2], 0, 255, b)) {
            LOG_WARN(path << ":" << lineNo << ": skipped line with invalid color");
            continue;
        }
        std::string name = f[0];
        for (size_t i = 1; i < n - 4; ++i) name += "," + f[i];

        DeviceProfile p;
        p.name = Unescape(name);
        p.color = Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
        p.mode = Unescape(f[n - 1]);
        profiles.push_back(p);
    }
    LOG_INFO("Loaded " << profiles.size() << " default colors from " << path);
    return true;
}

std::string Config::PathFor(const std::string& fileName) {
    return (fs::path(Platform::GetConfigDir()) / fileName).string();
}

std::string Config::ResolveForRead(const std::string& fileName) {
    std::string preferred = PathFor(fileName);
    if (FileExists(preferred)) return preferred;
    if (FileExists(fileName)) {
        LOG_INFO("Using " << fileName << " from the current folder (older location)");
        return fileName;
    }
    return preferred;
}

bool Config::IsSafeName(const std::string& name) {
    if (name.empty() || name.size() > 64 || name[0] == '.') return false;
    for (char c : name) {
        const bool ok = std::isalnum(static_cast<unsigned char>(c)) ||
                        c == ' ' || c == '-' || c == '_' || c == '.';
        if (!ok) return false;
    }
    return true;
}

std::string Config::ProfilePath(const std::string& name, bool forReading) {
    if (!IsSafeName(name)) {
        LOG_WARN("Invalid profile name '" << name
                 << "'. Use letters, digits, space, '-', '_' or '.' (max 64).");
        return "";
    }
    const std::string fileName = name + ".profile";
    return forReading ? ResolveForRead(fileName) : PathFor(fileName);
}

void Config::SetLastProfile(const std::string& name) {
    std::ofstream file(PathFor(kLastProfileFile));
    if (file) file << name;
}

std::string Config::GetLastProfile() {
    std::ifstream file(ResolveForRead(kLastProfileFile));
    std::string name;
    if (file) std::getline(file, name);
    if (!name.empty() && name.back() == '\r') name.pop_back();
    return IsSafeName(name) ? name : std::string();
}

bool Config::ExportAll(const std::string& path) {
    std::ifstream in(ResolveForRead(kDefaultsFile), std::ios::binary);
    if (!in) {
        LOG_WARN("Nothing to export: no saved defaults yet");
        return false;
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        LOG_ERROR("Cannot write export file: " << path);
        return false;
    }
    out << in.rdbuf();
    LOG_INFO("Exported config to " << path);
    return static_cast<bool>(out);
}

bool Config::ImportAll(const std::string& path) {
    // Validate before overwriting the current defaults.
    std::vector<DeviceProfile> parsed;
    if (!Load(path, parsed)) return false;
    if (parsed.empty()) {
        LOG_WARN("Import file has no valid entries: " << path);
        return false;
    }
    if (!Save(PathFor(kDefaultsFile), parsed)) return false;
    LOG_INFO("Imported config from " << path);
    return true;
}
