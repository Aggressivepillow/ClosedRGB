#include <gtest/gtest.h>
#include "Color.h"

TEST(ColorTest, DefaultIsBlack) {
    Color c;
    EXPECT_EQ(c.r, 0);
    EXPECT_EQ(c.g, 0);
    EXPECT_EQ(c.b, 0);
}

TEST(ColorTest, Constructor) {
    Color c(10, 20, 30);
    EXPECT_EQ(c.r, 10);
    EXPECT_EQ(c.g, 20);
    EXPECT_EQ(c.b, 30);
}

TEST(ColorTest, HexRoundTrip) {
    Color original(0x72, 0x8C, 0xD5); // lilac-ish
    std::string hex = original.ToHex();
    Color parsed = Color::FromHex(hex);
    EXPECT_EQ(parsed.r, original.r);
    EXPECT_EQ(parsed.g, original.g);
    EXPECT_EQ(parsed.b, original.b);
}

TEST(ColorTest, HexWithoutHash) {
    Color c = Color::FromHex("FF00AA");
    EXPECT_EQ(c.r, 255);
    EXPECT_EQ(c.g, 0);
    EXPECT_EQ(c.b, 170);
}
