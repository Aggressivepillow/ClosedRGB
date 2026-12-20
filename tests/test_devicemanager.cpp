#include <gtest/gtest.h>
#include "DeviceManager.h"
#include "Config.h"
#include <cstdio>

namespace {
bool HasDevice(const DeviceManager& mgr, const std::string& name, const std::string& type) {
    for (const auto& d : mgr.GetDevices()) {
        if (d->GetName() == name) return d->GetType() == type;
    }
    return false;
}
}

TEST(DeviceManagerTest, RegistersOwnerHardware) {
    DeviceManager mgr;
    mgr.DetectDevices();

    // The four RAM sticks and the LCD are always registered (the RAM is
    // simulated without Administrator rights and PawnIO, as here).
    EXPECT_TRUE(HasDevice(mgr, "ENE DRAM (0x70)", "DRAM"));
    EXPECT_TRUE(HasDevice(mgr, "ENE DRAM (0x71)", "DRAM"));
    EXPECT_TRUE(HasDevice(mgr, "ENE DRAM (0x72)", "DRAM"));
    EXPECT_TRUE(HasDevice(mgr, "ENE DRAM (0x73)", "DRAM"));
    EXPECT_TRUE(HasDevice(mgr, "ASUS Ryujin II LCD", "Display"));

#ifndef HAVE_HIDAPI
    // Without hidapi the USB devices cannot be probed, so they are simulated.
    ASSERT_EQ(mgr.GetDevices().size(), 7u);
    EXPECT_TRUE(HasDevice(mgr, "X870E AORUS PRO X3D ICE", "Motherboard"));
    EXPECT_TRUE(HasDevice(mgr, "Corsair Commander Core XT", "Cooler"));
    for (const auto& d : mgr.GetDevices()) {
        if (d->GetType() != "Display") EXPECT_TRUE(d->IsSimulated()) << d->GetName();
    }
#else
    // With hidapi, USB devices appear only if they are plugged in.
    EXPECT_GE(mgr.GetDevices().size(), 5u);
    EXPECT_LE(mgr.GetDevices().size(), 7u);
#endif
}

TEST(DeviceManagerTest, SetAllColorUpdatesDefaultsAndEffects) {
    DeviceManager mgr;
    mgr.DetectDevices();
    mgr.SetAllColor(100, 150, 200);
    for (size_t i = 0; i < mgr.GetDevices().size(); ++i) {
        Effect e = mgr.GetEffect(static_cast<int>(i));
        EXPECT_EQ(e.type, EffectType::Static);
        EXPECT_EQ(e.color, Color(100, 150, 200));
    }
}

TEST(DeviceManagerTest, SetColorRejectsBadIndex) {
    DeviceManager mgr;
    mgr.DetectDevices();
    EXPECT_FALSE(mgr.SetColor(-1, 1, 2, 3));
    EXPECT_FALSE(mgr.SetColor(static_cast<int>(mgr.GetDevices().size()), 1, 2, 3));
    EXPECT_TRUE(mgr.SetColor(0, 1, 2, 3));
    EXPECT_EQ(mgr.GetEffect(0).color, Color(1, 2, 3));
}

TEST(DeviceManagerTest, ListDevicesDoesNotCrash) {
    DeviceManager mgr;
    mgr.DetectDevices();
    mgr.ListDevices();
}

TEST(DeviceManagerTest, ProfileRoundTripKeepsEffectAndMatchesByName) {
    DeviceManager mgr;
    mgr.DetectDevices();
    const int ram = mgr.FindDevice("ENE DRAM (0x72)");
    ASSERT_GE(ram, 0);

    Effect breathing = EffectManager::Create(EffectType::Breathing, Color(10, 20, 30),
                                             2.5f, 0.5f, 0.25f, 0.75f, true);
    mgr.SetEffect(ram, breathing);

    const std::string path = "test_mgr.profile";
    ASSERT_TRUE(mgr.SaveProfile(path, "Test"));

    DeviceManager other;
    other.DetectDevices();
    ASSERT_TRUE(other.LoadAndApplyProfile(path));

    Effect loaded = other.GetEffect(other.FindDevice("ENE DRAM (0x72)"));
    EXPECT_EQ(loaded.type, EffectType::Breathing);
    EXPECT_EQ(loaded.color, Color(10, 20, 30));
    EXPECT_FLOAT_EQ(loaded.speed, 2.5f);
    EXPECT_FLOAT_EQ(loaded.brightness, 0.5f);
    EXPECT_FLOAT_EQ(loaded.hue, 0.25f);
    EXPECT_FLOAT_EQ(loaded.saturation, 0.75f);
    EXPECT_TRUE(loaded.reverse);

    // The other RAM controller kept the default effect.
    EXPECT_EQ(other.GetEffect(other.FindDevice("ENE DRAM (0x70)")).type, EffectType::Static);
    std::remove(path.c_str());
}

TEST(DeviceManagerTest, DefaultsMatchByNameNotPosition) {
    const std::string path = "test_defaults_by_name.cfg";
    {
        std::vector<DeviceProfile> saved = {
            {"Some device that is gone", Color(1, 1, 1), "Static"},
            {"ENE DRAM (0x70)", Color(9, 8, 7), "Static"},
        };
        ASSERT_TRUE(Config::Save(path, saved));
    }
    DeviceManager mgr;
    mgr.DetectDevices();
    ASSERT_TRUE(mgr.LoadDefaults(path));
    mgr.ApplyDefaults();
    EXPECT_EQ(mgr.GetEffect(mgr.FindDevice("ENE DRAM (0x70)")).color, Color(9, 8, 7));
    EXPECT_NE(mgr.GetEffect(mgr.FindDevice("ENE DRAM (0x72)")).color, Color(1, 1, 1));
    std::remove(path.c_str());
}
