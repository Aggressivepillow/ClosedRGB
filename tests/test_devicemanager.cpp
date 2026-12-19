#include <gtest/gtest.h>
#include "DeviceManager.h"

TEST(DeviceManagerTest, DetectsStubDevice) {
    DeviceManager mgr;
    mgr.DetectDevices();
    EXPECT_FALSE(mgr.GetDevices().empty());
    EXPECT_EQ(mgr.GetDevices()[0]->GetName(), "Stub Device");
    EXPECT_EQ(mgr.GetDevices()[0]->GetType(), "Stub");
}

TEST(DeviceManagerTest, SetAllColorDoesNotCrash) {
    DeviceManager mgr;
    mgr.DetectDevices();
    // Should not throw or crash
    mgr.SetAllColor(100, 150, 200);
}

TEST(DeviceManagerTest, ListDevicesDoesNotCrash) {
    DeviceManager mgr;
    mgr.DetectDevices();
    // Capture would be better, but this at least verifies it runs
    mgr.ListDevices();
}
