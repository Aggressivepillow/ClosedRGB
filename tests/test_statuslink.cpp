#include <gtest/gtest.h>

#include <limits>

#include "StatusLink.h"

TEST(StatusLinkTest, TextListsWhatIsThereAndSkipsWhatIsNot) {
    HostReadings host;
    EXPECT_EQ(StatusLink::Text(host, nullptr), "");
    host.cpuC = 54.26f;
    CorsairCommanderCoreXT::Status xt;
    xt.live = true;
    xt.fansAtMax = true;
    xt.fanRpm = {1200, 0, 900};
    xt.fanConnected = {true, false, true};
    xt.probeTempsC = {std::numeric_limits<float>::quiet_NaN(), 31.5f};
    xt.lastError = "a\nb";
    EXPECT_EQ(StatusLink::Text(host, &xt),
              "cpu=54.3\ncommander.live=1\ncommander.safety=0\ncommander.max=1\n"
              "fan.1=1200\nfan.3=900\nprobe.2=31.5\ncommander.error=a b\n");
}
