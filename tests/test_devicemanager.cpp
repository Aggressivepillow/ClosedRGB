#include <gtest/gtest.h>
#include "DeviceManager.h"

TEST(DeviceManagerTest, DetectsPlaceholderDevices) {
    DeviceManager mgr;
    mgr.DetectDevices();

    const auto& devices = mgr.GetDevices();
    ASSERT_EQ(devices.size(), 4);

    EXPECT_EQ(devices[0]->GetName(), "Gigabyte RGB Fusion");
    EXPECT_EQ(devices[0]->GetType(), "Motherboard");

    EXPECT_EQ(devices[1]->GetName(), "G.Skill Trident Z Royal");
    EXPECT_EQ(devices[1]->GetType(), "RAM");

    EXPECT_EQ(devices[2]->GetName(), "Corsair Commander Core XT");
    EXPECT_EQ(devices[2]->GetType(), "Controller");

    EXPECT_EQ(devices[3]->GetName(), "ASUS Ryujin II LCD");
    EXPECT_EQ(devices[3]->GetType(), "Display");
}

TEST(DeviceManagerTest, SetAllColorDoesNotCrash) {
    DeviceManager mgr;
    mgr.DetectDevices();
    mgr.SetAllColor(100, 150, 200);
}

TEST(DeviceManagerTest, ListDevicesDoesNotCrash) {
    DeviceManager mgr;
    mgr.DetectDevices();
    mgr.ListDevices();
}
