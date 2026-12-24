#include <gtest/gtest.h>

#include "TrayArt.h"

namespace {
uint32_t At(const std::vector<uint32_t>& px, int size, int x, int y) { return px[static_cast<size_t>(y) * size + x]; }
}  // namespace

TEST(TrayArtTest, IconHasDotRingAndTransparentCorners) {
    for (int size : {16, 20, 24, 32, 40, 48}) {
        const auto px = DrawTrayIcon(size, false);
        ASSERT_EQ(px.size(), static_cast<size_t>(size) * size);
        EXPECT_EQ(At(px, size, 0, 0) >> 24, 0u) << size;
        EXPECT_EQ(At(px, size, size / 2, size / 2), 0xFFB79CEDu) << size;
        EXPECT_GT(At(px, size, size / 2, size / 8) >> 24, 200u) << size;  // ring
    }
}

TEST(TrayArtTest, AttentionAddsAmberBadge) {
    const int size = 32;
    const auto px = DrawTrayIcon(size, true);
    EXPECT_EQ(At(px, size, 24, 24), 0xFFFFB347u);
    EXPECT_NE(px, DrawTrayIcon(size, false));
}

TEST(TrayArtTest, StatusText) {
    EXPECT_EQ(TrayStatusText(true, {}), "All devices connected");
    EXPECT_EQ(TrayStatusText(false, {}), "No startup lighting saved");
    EXPECT_EQ(TrayStatusText(true, {"RAM", "cooler screen"}), "Not found: RAM, cooler screen");
}
