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

TEST(TrayArtTest, IconFileLayout) {
    const auto file = IconFile({16, 256});
    auto le = [&](size_t at, int bytes) {
        uint32_t v = 0;
        for (int i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(file.at(at + i)) << (8 * i);
        return v;
    };
    EXPECT_EQ(le(2, 2), 1u);  // an icon, not a cursor
    ASSERT_EQ(le(4, 2), 2u);
    EXPECT_EQ(le(6, 1), 16u);
    EXPECT_EQ(le(22, 1), 0u);  // 256
    // Each image is header + 32-bit pixels + padded 1-bit mask, back to back.
    const uint32_t small = 40 + 16 * 16 * 4 + 4 * 16;
    const uint32_t large = 40 + 256 * 256 * 4 + 32 * 256;
    EXPECT_EQ(le(14, 4), small);
    EXPECT_EQ(le(18, 4), 38u);
    EXPECT_EQ(le(30, 4), large);
    EXPECT_EQ(le(34, 4), 38u + small);
    EXPECT_EQ(file.size(), 38u + small + large);
    EXPECT_EQ(le(38 + 8, 4), 32u);  // colour rows plus mask rows
    // Rows are stored bottom up.
    const auto px = DrawTrayIcon(16, false);
    EXPECT_EQ(le(38 + 40 + (15 - 3) * 16 * 4 + 5 * 4, 4), px[3 * 16 + 5]);
}

TEST(TrayArtTest, StatusText) {
    EXPECT_EQ(TrayStatusText(true, {}), "All devices connected");
    EXPECT_EQ(TrayStatusText(false, {}), "No startup lighting saved");
    EXPECT_EQ(TrayStatusText(true, {"RAM", "cooler screen"}), "Not found: RAM, cooler screen");
}
