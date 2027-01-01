#include <gtest/gtest.h>

#include <vector>

#include "GameLink.h"

namespace {
std::vector<std::uint8_t> Block(std::uint64_t tick, std::uint8_t flags = 0, std::uint32_t version = 1) {
    std::vector<std::uint8_t> b = {'D', 'V', 'P', 'C'};
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(version >> (8 * i)));
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<std::uint8_t>(tick >> (8 * i)));
    b.insert(b.end(), {10, 20, 30, flags});
    return b;
}

bool Parse(const std::vector<std::uint8_t>& b, std::uint64_t now, GameLink::Signal& s) {
    return GameLink::Parse(b.data(), b.size(), now, s);
}
}  // namespace

TEST(GameLinkTest, FreshBlockGivesColourAndWarning) {
    GameLink::Signal s;
    ASSERT_TRUE(Parse(Block(5000000000ull), 5000000100ull, s));
    EXPECT_EQ(s.color, Color(10, 20, 30));
    EXPECT_FALSE(s.warning);
    ASSERT_TRUE(Parse(Block(5000000200ull, GameLink::kWarning), 5000000100ull, s));
    EXPECT_TRUE(s.warning);
}

TEST(GameLinkTest, StaleEmptyOrForeignBlocksAreIgnored) {
    GameLink::Signal s;
    EXPECT_FALSE(Parse(Block(1000), 1000 + GameLink::kFreshMs + 1, s));
    EXPECT_FALSE(Parse(Block(100000), 1000, s));
    EXPECT_FALSE(Parse(Block(0), 100, s));
    EXPECT_FALSE(Parse(Block(1000, 0, 2), 1000, s));
    auto other = Block(1000);
    other[0] = 'X';
    EXPECT_FALSE(Parse(other, 1000, s));
    auto cut = Block(1000);
    cut.pop_back();
    EXPECT_FALSE(Parse(cut, 1000, s));
}

#ifdef _WIN32
#include <windows.h>

#include <cstring>

TEST(GameLinkTest, ReadsTheNamedBlockOnlyWhileItExists) {
    GameLink::Signal s;
    // A real Dreamview running on this PC would own the block.
    if (GameLink::Read(s)) GTEST_SKIP() << "Dreamview is sending";
    HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, GameLink::kSize,
                                    L"Local\\DreamviewPcLights");
    ASSERT_NE(map, nullptr);
    void* view = MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, GameLink::kSize);
    ASSERT_NE(view, nullptr);
    const auto block = Block(GetTickCount64());
    std::memcpy(view, block.data(), block.size());
    EXPECT_TRUE(GameLink::Read(s));
    EXPECT_EQ(s.color, Color(10, 20, 30));
    UnmapViewOfFile(view);
    CloseHandle(map);
    EXPECT_FALSE(GameLink::Read(s));
}
#endif
