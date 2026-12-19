#include <gtest/gtest.h>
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
