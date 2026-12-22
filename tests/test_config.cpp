#include <gtest/gtest.h>
#include "Handover.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include "Config.h"
#include <filesystem>

TEST(ConfigTest, SaveAndLoadRoundTrip) {
    std::vector<DeviceProfile> original = {
        {"Gigabyte", Color(100, 150, 200), "Static"},
        {"RAM", Color(255, 0, 128), "Direct"}
    };

    const std::string path = "test_profile.cfg";
    ASSERT_TRUE(Config::Save(path, original));

    std::vector<DeviceProfile> loaded;
    ASSERT_TRUE(Config::Load(path, loaded));

    ASSERT_EQ(loaded.size(), original.size());
    EXPECT_EQ(loaded[0].name, original[0].name);
    EXPECT_EQ(loaded[0].color.r, original[0].color.r);
    EXPECT_EQ(loaded[0].color.g, original[0].color.g);
    EXPECT_EQ(loaded[0].color.b, original[0].color.b);
    EXPECT_EQ(loaded[0].mode, original[0].mode);

    std::filesystem::remove(path);
}

TEST(ConfigTest, LoadMissingFileReturnsFalse) {
    std::vector<DeviceProfile> profiles;
    EXPECT_FALSE(Config::Load("does_not_exist.cfg", profiles));
}

TEST(ConfigTest, BackupAndRestoreCoverProfilesAndColours) {
    const std::string cfg = Config::PathFor("defaults.cfg");
    const std::string profile = Config::PathFor("BackupTest.profile");
    ASSERT_TRUE(Config::Save(cfg, {{"A", Color(1, 2, 3), "Static"}}));
    { std::ofstream(profile) << "original\n"; }
    ASSERT_TRUE(Config::Backup());

    ASSERT_TRUE(Config::Save(cfg, {{"A", Color(9, 9, 9), "Static"}}));
    { std::ofstream(profile) << "changed\n"; }
    ASSERT_TRUE(Config::RestoreBackup());

    std::vector<DeviceProfile> back;
    ASSERT_TRUE(Config::Load(cfg, back));
    ASSERT_EQ(back.size(), 1u);
    EXPECT_EQ(back[0].color, Color(1, 2, 3));
    std::string line;
    { std::ifstream in(profile); std::getline(in, line); }
    EXPECT_EQ(line, "original");

    std::filesystem::remove_all(Config::BackupDir());
    std::filesystem::remove(profile);
    std::filesystem::remove(cfg);
    EXPECT_FALSE(Config::RestoreBackup());
}

TEST(HandoverTest, ReconnectRequestChangesTheToken) {
    ASSERT_TRUE(Handover::RequestReconnect());
    const std::string first = Handover::ReconnectToken();
    EXPECT_FALSE(first.empty());
    EXPECT_EQ(Handover::ReconnectToken(), first);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    ASSERT_TRUE(Handover::RequestReconnect());
    EXPECT_NE(Handover::ReconnectToken(), first);
}
