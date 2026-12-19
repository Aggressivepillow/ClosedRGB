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

    bool changed = (c1.r != c2.r) || (c1.g != c2.g) || (c1.b != c2.b);
    EXPECT_TRUE(changed);
}

TEST(EffectEngineTest, StarlightProducesBrightFlashes) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::Starlight, Color(200, 200, 255), 3.0f);
    engine.SetEffect(e);

    bool sawBright = false;
    for (int i = 0; i < 20; ++i) {
        Color c = engine.Update();
        if (c.r > 200 && c.g > 200 && c.b > 200) {
            sawBright = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    EXPECT_TRUE(sawBright);
}

TEST(EffectEngineTest, SpectrumChangesColor) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::Spectrum, Color(255, 255, 255), 2.0f);
    engine.SetEffect(e);

    Color c1 = engine.Update();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    Color c2 = engine.Update();

    bool changed = (c1.r != c2.r) || (c1.g != c2.g) || (c1.b != c2.b);
    EXPECT_TRUE(changed);
}
