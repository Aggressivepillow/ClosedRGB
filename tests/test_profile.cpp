#include <gtest/gtest.h>
#include "Color.h"
#include "Config.h"
#include "Effect.h"
#include "Profile.h"
#include "Presets.h"

#include <cstdio>
#include <fstream>

// ---- Color::TryParseHex ----------------------------------------------------

TEST(HexParseTest, AcceptsLongAndShortForms) {
    Color c;
    ASSERT_TRUE(Color::TryParseHex("#FF00aa", c));
    EXPECT_EQ(c, Color(255, 0, 170));
    ASSERT_TRUE(Color::TryParseHex("fff", c));
    EXPECT_EQ(c, Color(255, 255, 255));
    ASSERT_TRUE(Color::TryParseHex("#1a2", c));
    EXPECT_EQ(c, Color(0x11, 0xAA, 0x22));
}

TEST(HexParseTest, RejectsInvalidInput) {
    Color c(1, 2, 3);
    EXPECT_FALSE(Color::TryParseHex("", c));
    EXPECT_FALSE(Color::TryParseHex("#", c));
    EXPECT_FALSE(Color::TryParseHex("zzz", c));
    EXPECT_FALSE(Color::TryParseHex("#12345", c));
    EXPECT_FALSE(Color::TryParseHex("#1234567", c));
    EXPECT_FALSE(Color::TryParseHex("12 456", c));
    EXPECT_EQ(c, Color(1, 2, 3));  // unchanged on failure
}

// ---- Config helpers --------------------------------------------------------

TEST(ConfigHelpersTest, ParseIntIsStrict) {
    int v = -1;
    EXPECT_TRUE(Config::ParseInt("255", 0, 255, v));
    EXPECT_EQ(v, 255);
    EXPECT_FALSE(Config::ParseInt("256", 0, 255, v));
    EXPECT_FALSE(Config::ParseInt("-1", 0, 255, v));
    EXPECT_FALSE(Config::ParseInt("12abc", 0, 255, v));
    EXPECT_FALSE(Config::ParseInt("", 0, 255, v));
    EXPECT_FALSE(Config::ParseInt("Color", 0, 255, v));
    EXPECT_FALSE(Config::ParseInt("99999999999999", 0, 255, v));
}

TEST(ConfigHelpersTest, EscapeRoundTrip) {
    const std::string tricky = "Fan, front 100%\nline";
    const std::string escaped = Config::Escape(tricky);
    EXPECT_EQ(escaped.find(','), std::string::npos);
    EXPECT_EQ(escaped.find('\n'), std::string::npos);
    EXPECT_EQ(Config::Unescape(escaped), tricky);
}

TEST(ConfigHelpersTest, SafeNames) {
    EXPECT_TRUE(Config::IsSafeName("Gaming Night"));
    EXPECT_TRUE(Config::IsSafeName("v1.2_test-a"));
    EXPECT_FALSE(Config::IsSafeName(""));
    EXPECT_FALSE(Config::IsSafeName("../evil"));
    EXPECT_FALSE(Config::IsSafeName("a/b"));
    EXPECT_FALSE(Config::IsSafeName("a\\b"));
    EXPECT_FALSE(Config::IsSafeName(".hidden"));
    EXPECT_FALSE(Config::IsSafeName("C:x"));
    EXPECT_FALSE(Config::IsSafeName(std::string(65, 'a')));
    EXPECT_EQ(Config::ProfilePath("../evil", false), "");
}

TEST(ConfigTest, NamesWithCommasRoundTrip) {
    const std::string path = "test_commas.cfg";
    std::vector<DeviceProfile> original = {{"Strip, top", Color(1, 2, 3), "Static"}};
    ASSERT_TRUE(Config::Save(path, original));
    std::vector<DeviceProfile> loaded;
    ASSERT_TRUE(Config::Load(path, loaded));
    ASSERT_EQ(loaded.size(), 1u);
    EXPECT_EQ(loaded[0].name, "Strip, top");
    EXPECT_EQ(loaded[0].color, Color(1, 2, 3));
    std::remove(path.c_str());
}

TEST(ConfigTest, SkipsBadLinesAndOutOfRangeValues) {
    const std::string path = "test_bad.cfg";
    {
        std::ofstream f(path);
        f << "Good,1,2,3,Static\n"
          << "garbage\n"
          << "TooBig,300,0,0,Static\n"
          << "Legacy, raw comma,4,5,6,Static\r\n";
    }
    std::vector<DeviceProfile> loaded;
    ASSERT_TRUE(Config::Load(path, loaded));
    ASSERT_EQ(loaded.size(), 2u);
    EXPECT_EQ(loaded[0].name, "Good");
    EXPECT_EQ(loaded[1].name, "Legacy, raw comma");
    EXPECT_EQ(loaded[1].color, Color(4, 5, 6));
    EXPECT_EQ(loaded[1].mode, "Static");
    std::remove(path.c_str());
}

// ---- Effect names ----------------------------------------------------------

TEST(EffectNameTest, LookupIsCaseInsensitive) {
    EffectType t;
    ASSERT_TRUE(EffectManager::TypeFromName("color cycle", t));
    EXPECT_EQ(t, EffectType::ColorCycle);
    EXPECT_FALSE(EffectManager::TypeFromName("Disco", t));

    Effect e;
    ASSERT_TRUE(EffectManager::FindBuiltIn("SPECTRUM", e));
    EXPECT_EQ(e.type, EffectType::Spectrum);
}

// ---- Profiles --------------------------------------------------------------

TEST(ProfileFormatTest, FullEffectRoundTrip) {
    Profile original;
    original.name = "Night";
    Effect e = EffectManager::Create(EffectType::Wave, Color(7, 8, 9), 1.5f, 0.4f, 0.1f, 0.9f, true);
    original.devices.push_back({"Fan, rear", Color(1, 2, 3), e});

    const std::string path = "test_full.profile";
    ASSERT_TRUE(ProfileManager::Save(path, original));

    Profile loaded;
    ASSERT_TRUE(ProfileManager::Load(path, loaded));
    EXPECT_EQ(loaded.name, "Night");
    ASSERT_EQ(loaded.devices.size(), 1u);
    const DeviceState& s = loaded.devices[0];
    EXPECT_EQ(s.deviceName, "Fan, rear");
    EXPECT_EQ(s.color, Color(1, 2, 3));
    EXPECT_EQ(s.effect.type, EffectType::Wave);
    EXPECT_EQ(s.effect.name, "Wave");
    EXPECT_EQ(s.effect.color, Color(7, 8, 9));
    EXPECT_FLOAT_EQ(s.effect.speed, 1.5f);
    EXPECT_FLOAT_EQ(s.effect.brightness, 0.4f);
    EXPECT_FLOAT_EQ(s.effect.hue, 0.1f);
    EXPECT_FLOAT_EQ(s.effect.saturation, 0.9f);
    EXPECT_TRUE(s.effect.reverse);
    std::remove(path.c_str());
}

TEST(ProfileFormatTest, PaletteRoundTrip) {
    Profile original;
    original.name = "Theme";
    Effect spin = EffectManager::Create(EffectType::Spin, Color(128, 0, 255), 1.0f, 0.6f);
    spin.palette = {Color(128, 0, 255), Color(255, 255, 255), Color(64, 224, 208)};
    Effect fade = EffectManager::Create(EffectType::ColorFade, Color(255, 255, 255));
    fade.palette = {Color(255, 255, 255), Color(128, 0, 255)};
    original.devices.push_back({"X870E AORUS PRO X3D ICE", Color(128, 0, 255), spin});
    original.devices.push_back({"Commander Core XT", Color(255, 255, 255), fade});

    const std::string path = "test_palette.profile";
    ASSERT_TRUE(ProfileManager::Save(path, original));
    Profile loaded;
    ASSERT_TRUE(ProfileManager::Load(path, loaded));
    ASSERT_EQ(loaded.devices.size(), 2u);
    EXPECT_EQ(loaded.devices[0].effect.type, EffectType::Spin);
    EXPECT_EQ(loaded.devices[0].effect.palette, spin.palette);
    EXPECT_FLOAT_EQ(loaded.devices[0].effect.brightness, 0.6f);
    EXPECT_EQ(loaded.devices[1].effect.type, EffectType::ColorFade);
    EXPECT_EQ(loaded.devices[1].effect.palette, fade.palette);
    std::remove(path.c_str());

    // Glitch keeps its name and palette too.
    Profile g;
    g.name = "Glitch";
    Effect glitch = EffectManager::Create(EffectType::Glitch, Color(0, 240, 255), 1.0f, 0.35f);
    glitch.palette = {Color(0, 240, 255), Color(255, 43, 214), Color(128, 0, 255)};
    g.devices.push_back({"X870E AORUS PRO X3D ICE", Color(0, 240, 255), glitch});
    ASSERT_TRUE(ProfileManager::Save(path, g));
    Profile gl;
    ASSERT_TRUE(ProfileManager::Load(path, gl));
    ASSERT_EQ(gl.devices.size(), 1u);
    EXPECT_EQ(gl.devices[0].effect.type, EffectType::Glitch);
    EXPECT_EQ(gl.devices[0].effect.name, "Glitch");
    EXPECT_EQ(gl.devices[0].effect.palette, glitch.palette);
    std::remove(path.c_str());

    // So does Solid Glitch (name has a space).
    Profile sp;
    sp.name = "Pump";
    Effect sg = EffectManager::Create(EffectType::SolidGlitch, Color(255, 255, 255), 1.0f, 1.0f);
    sg.palette = {Color(255, 255, 255), Color(128, 0, 255), Color(0, 240, 255)};
    sp.devices.push_back({"Corsair Commander Core XT", Color(255, 255, 255), sg});
    ASSERT_TRUE(ProfileManager::Save(path, sp));
    Profile sl;
    ASSERT_TRUE(ProfileManager::Load(path, sl));
    ASSERT_EQ(sl.devices.size(), 1u);
    EXPECT_EQ(sl.devices[0].effect.type, EffectType::SolidGlitch);
    EXPECT_EQ(sl.devices[0].effect.palette, sg.palette);
    std::remove(path.c_str());
}

TEST(ProfileFormatTest, LoadsOriginalFormat) {
    const std::string path = "test_v1.profile";
    {
        std::ofstream f(path);
        f << "# ClosedRGB Profile: Old\n"
          << "Gigabyte RGB Fusion,255,0,0,Breathing\n"
          << "RAM,0,255,0,Static\n";
    }
    Profile loaded;
    ASSERT_TRUE(ProfileManager::Load(path, loaded));
    EXPECT_EQ(loaded.name, "Old");
    ASSERT_EQ(loaded.devices.size(), 2u);
    EXPECT_EQ(loaded.devices[0].effect.type, EffectType::Breathing);
    EXPECT_EQ(loaded.devices[1].effect.type, EffectType::Static);
    EXPECT_EQ(loaded.devices[1].effect.color, Color(0, 255, 0));
    std::remove(path.c_str());
}

TEST(ProfileFormatTest, MissingFileReturnsFalse) {
    Profile p;
    EXPECT_FALSE(ProfileManager::Load("does_not_exist.profile", p));
}

TEST(ProfileFormatTest, ListProfilesOnMissingFolderIsEmpty) {
    EXPECT_TRUE(ProfileManager::ListProfiles("no_such_folder_xyz").empty());
}

// ---- Presets ---------------------------------------------------------------

TEST(PresetTest, EffectPresetKeepsTypeAndColor) {
    const std::string path = PresetManager::EffectPresetPath("UnitTestPreset");
    ASSERT_FALSE(path.empty());

    EffectPreset original;
    original.name = "UnitTestPreset";
    original.effect = EffectManager::Create(EffectType::Raindrops, Color(5, 6, 7), 2.0f);
    ASSERT_TRUE(PresetManager::SaveEffectPreset(path, original));

    EffectPreset loaded;
    ASSERT_TRUE(PresetManager::LoadEffectPreset(path, loaded));
    EXPECT_EQ(loaded.effect.type, EffectType::Raindrops);
    EXPECT_EQ(loaded.effect.color, Color(5, 6, 7));
    EXPECT_FLOAT_EQ(loaded.effect.speed, 2.0f);
    std::remove(path.c_str());

    EXPECT_EQ(PresetManager::EffectPresetPath("../x"), "");
}
