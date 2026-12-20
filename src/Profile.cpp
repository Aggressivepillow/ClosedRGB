#include "Profile.h"
#include "Config.h"
#include "Logger.h"
#include "Platform.h"

#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>

// Profile file format
// -------------------
//   # ClosedRGB Profile: <name>
//   # format: 3
//   <device>,r,g,b,<effect name>,speed,brightness,hue,saturation,reverse,er,eg,eb,<palette>
//
// <palette> is the Color Fade colour list as RRGGBB entries joined by ';'
// (empty for other effects). Format 2 files (no palette field) still load.
//
// Text fields are percent-escaped (see Config::Escape). Numbers always use '.'
// as the decimal separator, whatever the system locale. Files without the
// "format: 2" line are the original format "<device>,r,g,b,<effect name>";
// those load with the effect's default settings.

namespace {

constexpr int kFormatVersion = 3;
constexpr size_t kV3Tail = 13;  // fields after the device name in format 3
constexpr size_t kV2Tail = 12;  // fields after the device name in format 2
constexpr size_t kV1Tail = 4;

bool ParseFloat(const std::string& text, float& out) {
    std::istringstream ss(text);
    ss.imbue(std::locale::classic());
    float v = 0.0f;
    if (!(ss >> v)) return false;
    ss >> std::ws;
    if (!ss.eof()) return false;  // trailing junk
    out = v;
    return true;
}

bool ParseColor(const std::vector<std::string>& f, size_t at, Color& out) {
    int r, g, b;
    if (!Config::ParseInt(f[at], 0, 255, r) || !Config::ParseInt(f[at + 1], 0, 255, g) ||
        !Config::ParseInt(f[at + 2], 0, 255, b)) {
        return false;
    }
    out = Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    return true;
}

float Clamp(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Resolve the effect type from its saved name. Unknown names fall back to Static.
void ApplyEffectName(Effect& e, const std::string& name) {
    EffectType type;
    if (EffectManager::TypeFromName(name, type)) {
        e.type = type;
        e.name = EffectManager::NameOf(type);
    } else {
        LOG_WARN("Unknown effect '" << name << "' in profile, using Static");
        e.type = EffectType::Static;
        e.name = "Static";
    }
}

std::string PaletteToText(const std::vector<Color>& palette) {
    std::string s;
    for (const auto& c : palette) {
        if (!s.empty()) s += ";";
        s += c.ToHex().substr(1);  // drop '#'
    }
    return s;
}

std::vector<Color> PaletteFromText(const std::string& text) {
    std::vector<Color> out;
    std::string item;
    std::istringstream ss(text);
    while (std::getline(ss, item, ';')) {
        Color c;
        if (!item.empty() && Color::TryParseHex(item, c)) out.push_back(c);
    }
    return out;
}

} // namespace

bool ProfileManager::Save(const std::string& path, const Profile& profile) {
    std::ofstream file(path);
    if (!file) {
        LOG_ERROR("Failed to save profile: " << path);
        return false;
    }
    file.imbue(std::locale::classic());

    file << "# ClosedRGB Profile: " << profile.name << "\n";
    file << "# format: " << kFormatVersion << "\n";
    for (const auto& d : profile.devices) {
        const Effect& e = d.effect;
        file << Config::Escape(d.deviceName) << ","
             << static_cast<int>(d.color.r) << ","
             << static_cast<int>(d.color.g) << ","
             << static_cast<int>(d.color.b) << ","
             << Config::Escape(e.name) << ","
             << e.speed << ","
             << e.brightness << ","
             << e.hue << ","
             << e.saturation << ","
             << (e.reverse ? 1 : 0) << ","
             << static_cast<int>(e.color.r) << ","
             << static_cast<int>(e.color.g) << ","
             << static_cast<int>(e.color.b) << ","
             << PaletteToText(e.palette) << "\n";
    }
    file.flush();
    if (!file) {
        LOG_ERROR("Failed while writing profile: " << path);
        return false;
    }
    LOG_INFO("Saved profile '" << profile.name << "' to " << path);
    return true;
}

bool ProfileManager::Load(const std::string& path, Profile& profile) {
    std::ifstream file(path);
    if (!file) {
        LOG_WARN("Profile not found: " << path);
        return false;
    }

    profile.devices.clear();
    int format = 1;
    std::string line;
    int lineNo = 0;
    while (std::getline(file, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '#') {
            const std::string nameTag = "# ClosedRGB Profile: ";
            const std::string formatTag = "# format: ";
            if (line.compare(0, nameTag.size(), nameTag) == 0) {
                profile.name = line.substr(nameTag.size());
            } else if (line.compare(0, formatTag.size(), formatTag) == 0) {
                int v;
                if (Config::ParseInt(line.substr(formatTag.size()), 1, 1000, v)) format = v;
            }
            continue;
        }

        const size_t tail = (format >= 3) ? kV3Tail : (format >= 2) ? kV2Tail : kV1Tail;
        std::vector<std::string> f = Config::Split(line);
        if (f.size() < tail + 1) {
            LOG_WARN(path << ":" << lineNo << ": skipped malformed line");
            continue;
        }
        const size_t base = f.size() - tail;  // index of the first field after the name

        std::string name = f[0];
        for (size_t i = 1; i < base; ++i) name += "," + f[i];

        DeviceState s;
        s.deviceName = Config::Unescape(name);
        if (!ParseColor(f, base, s.color)) {
            LOG_WARN(path << ":" << lineNo << ": skipped line with invalid color");
            continue;
        }

        ApplyEffectName(s.effect, Config::Unescape(f[base + 3]));

        if (format >= 2) {
            float speed, brightness, hue, saturation;
            int reverse;
            Color effectColor;
            if (!ParseFloat(f[base + 4], speed) || !ParseFloat(f[base + 5], brightness) ||
                !ParseFloat(f[base + 6], hue) || !ParseFloat(f[base + 7], saturation) ||
                !Config::ParseInt(f[base + 8], 0, 1, reverse) ||
                !ParseColor(f, base + 9, effectColor)) {
                LOG_WARN(path << ":" << lineNo << ": skipped line with invalid effect settings");
                continue;
            }
            s.effect.speed = Clamp(speed, 0.0f, 100.0f);
            s.effect.brightness = Clamp(brightness, 0.0f, 1.0f);
            s.effect.hue = Clamp(hue, 0.0f, 1.0f);
            s.effect.saturation = Clamp(saturation, 0.0f, 1.0f);
            s.effect.reverse = (reverse != 0);
            s.effect.color = effectColor;
            if (format >= 3) s.effect.palette = PaletteFromText(f[base + 12]);
        } else {
            // Original format had no effect settings; a static effect should
            // at least show the saved color.
            s.effect.color = s.color;
        }
        profile.devices.push_back(s);
    }
    LOG_INFO("Loaded profile '" << profile.name << "' (" << profile.devices.size() << " devices)");
    return true;
}

std::vector<std::string> ProfileManager::ListProfiles(const std::string& directory) {
    std::vector<std::string> result;
    const std::string dir = directory.empty() ? Platform::GetConfigDir() : directory;
    std::error_code ec;
    std::filesystem::directory_iterator it(dir, ec);
    if (ec) return result;
    for (const auto& entry : it) {
        if (entry.path().extension() == ".profile") {
            result.push_back(entry.path().string());
        }
    }
    return result;
}
