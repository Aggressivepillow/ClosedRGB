#include <gtest/gtest.h>
#include "Effect.h"
#include "Profile.h"
#include <filesystem>

TEST(EffectTest, BuiltInEffectsExist) {
    auto effects = EffectManager::GetBuiltInEffects();
    ASSERT_GE(effects.size(), 3);
    EXPECT_EQ(effects[0].type, EffectType::Static);
}

TEST(EffectTest, DefaultIsStaticLilac) {
    auto def = EffectManager::GetDefault();
    EXPECT_EQ(def.type, EffectType::Static);
    EXPECT_EQ(def.color.r, 114);
}

TEST(ProfileTest, SaveAndLoad) {
    Profile original;
    original.name = "TestProfile";
    original.devices.push_back({"Gigabyte", Color(255, 0, 0), Effect::StaticColor(Color(255, 0, 0))});

    const std::string path = "test.profile";
    ASSERT_TRUE(ProfileManager::Save(path, original));

    Profile loaded;
    ASSERT_TRUE(ProfileManager::Load(path, loaded));
    EXPECT_EQ(loaded.name, original.name);
    ASSERT_EQ(loaded.devices.size(), 1);
    EXPECT_EQ(loaded.devices[0].deviceName, "Gigabyte");
    EXPECT_EQ(loaded.devices[0].color.r, 255);

    std::filesystem::remove(path);
}
