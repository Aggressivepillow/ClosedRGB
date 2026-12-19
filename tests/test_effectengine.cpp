#include <gtest/gtest.h>
#include "EffectEngine.h"
#include <thread>
#include <chrono>

TEST(EffectEngineTest, StaticReturnsSameColor) {
    EffectEngine engine;
    Effect e = Effect::StaticColor(Color(100, 150, 200));
    engine.SetEffect(e);

    Color c1 = engine.Update();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    Color c2 = engine.Update();

    EXPECT_EQ(c1.r, 100);
    EXPECT_EQ(c1.g, 150);
    EXPECT_EQ(c1.b, 200);
    EXPECT_EQ(c2.r, c1.r);
    EXPECT_EQ(c2.g, c1.g);
    EXPECT_EQ(c2.b, c1.b);
}

TEST(EffectEngineTest, OffReturnsBlack) {
    EffectEngine engine;
    Effect e;
    e.type = EffectType::Off;
    engine.SetEffect(e);
    Color c = engine.Update();
    EXPECT_EQ(c.r, 0);
    EXPECT_EQ(c.g, 0);
    EXPECT_EQ(c.b, 0);
}

TEST(EffectEngineTest, BreathingChangesOverTime) {
    EffectEngine engine;
    Effect e;
    e.type = EffectType::Breathing;
    e.color = Color(255, 255, 255);
    e.speed = 5.0f;
    engine.SetEffect(e);

    Color c1 = engine.Update();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    Color c2 = engine.Update();

    // Should differ after some time
    bool changed = (c1.r != c2.r) || (c1.g != c2.g) || (c1.b != c2.b);
    EXPECT_TRUE(changed);
}
