#include <algorithm>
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

// ---- Palette effects (Color Fade, Pattern, Spin) ---------------------------

static const Color kWhite(255, 255, 255), kPurple(128, 0, 255), kTurq(64, 224, 208);

TEST(PaletteTest, PaletteAtHitsEachColourAndWraps) {
    const std::vector<Color> pal = {kWhite, kPurple, kTurq};
    EXPECT_EQ(EffectManager::PaletteAt(pal, 0.0f), kWhite);
    EXPECT_EQ(EffectManager::PaletteAt(pal, 1.0f / 3.0f), kPurple);
    EXPECT_EQ(EffectManager::PaletteAt(pal, 2.0f / 3.0f), kTurq);
    EXPECT_EQ(EffectManager::PaletteAt(pal, 1.0f), kWhite);
    EXPECT_EQ(EffectManager::PaletteAt(pal, -1.0f / 3.0f), kTurq);
    // Half-way from white to purple: an even mix.
    const Color mid = EffectManager::PaletteAt(pal, 1.0f / 6.0f);
    EXPECT_NEAR(mid.r, 192, 1);
    EXPECT_NEAR(mid.g, 128, 1);
    EXPECT_EQ(mid.b, 255);
    EXPECT_EQ(EffectManager::PaletteAt({}, 0.3f), Color(0, 0, 0));
    EXPECT_EQ(EffectManager::PaletteAt({kPurple}, 0.3f), kPurple);
}

TEST(PaletteTest, ColorFadeStartsOnFirstColour) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::ColorFade, kWhite);
    e.palette = {kWhite, kPurple, kTurq};
    engine.SetEffect(e);
    const Color c = engine.Update();  // t ~ 0
    EXPECT_GE(c.r, 250);
    EXPECT_GE(c.g, 250);
    EXPECT_FALSE(engine.IsPatternEffect());
}

TEST(PaletteTest, PatternIsStaticWithBrightness) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::Pattern, kPurple, 1.0f, 0.6f);
    e.palette = {kPurple, kWhite, kTurq};
    engine.SetEffect(e);
    ASSERT_TRUE(engine.IsPatternEffect());
    const auto a = engine.PatternAt(0.0f);
    const auto b = engine.PatternAt(7.5f);
    EXPECT_EQ(a, b);
    ASSERT_EQ(a.size(), 3u);
    EXPECT_EQ(a[0], Color(76, 0, 153));
    EXPECT_EQ(a[1], Color(153, 153, 153));
    EXPECT_EQ(a[2], Color(38, 134, 124));
}

TEST(PaletteTest, SpinMovesColoursRoundTheRing) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::Spin, kPurple);
    e.palette = {kPurple, kWhite, kTurq};
    engine.SetEffect(e);
    ASSERT_TRUE(engine.IsPatternEffect());
    const auto t0 = engine.PatternAt(0.0f);
    ASSERT_EQ(t0.size(), 3u * Effect::kSpinLedsPerColor);
    EXPECT_EQ(t0[0], kPurple);
    EXPECT_EQ(t0[4], kWhite);
    EXPECT_EQ(t0[8], kTurq);
    // A third of a loop later each colour has moved 4 LEDs along.
    const auto t1 = engine.PatternAt(Effect::kFadeLoopSeconds / 3.0f);
    EXPECT_EQ(t1[4], kPurple);
    EXPECT_EQ(t1[8], kWhite);
    EXPECT_EQ(t1[0], kTurq);
    // Full loop: back where it started.
    EXPECT_EQ(engine.PatternAt(Effect::kFadeLoopSeconds), t0);
    // Reverse runs the other way.
    e.reverse = true;
    engine.SetEffect(e);
    EXPECT_EQ(engine.PatternAt(Effect::kFadeLoopSeconds / 3.0f)[0], kWhite);
}

TEST(PaletteTest, SpinNeedsTwoColours) {
    EffectEngine engine;
    Effect e = EffectManager::Create(EffectType::Spin, kPurple);
    e.palette = {kPurple};
    engine.SetEffect(e);
    EXPECT_FALSE(engine.IsPatternEffect());
    EXPECT_TRUE(engine.PatternAt(1.0f).empty());
}

TEST(PaletteTest, SolidGlitchHoldsWhiteAndBreaksToAccents) {
    Effect sg;
    ASSERT_TRUE(EffectManager::FindBuiltIn("solid glitch", sg));
    EXPECT_EQ(sg.type, EffectType::SolidGlitch);
    const std::vector<Color> pal = {Color(255, 255, 255), Color(128, 0, 255), Color(0, 240, 255)};
    ASSERT_EQ(sg.palette, pal);

    // Single colour (the pump): 40 s at 50 ms steps.
    int base = 0, purple = 0, cyan = 0, black = 0;
    for (int i = 0; i < 800; ++i) {
        const Color c = EffectEngine::SolidGlitchColorAt(pal, i * 0.05f, 4.0f);
        if (c == pal[0]) ++base;
        else if (c == pal[1]) ++purple;
        else if (c == pal[2]) ++cyan;
        else if (c == Color(0, 0, 0)) ++black;
        else ADD_FAILURE() << "unexpected colour " << c.ToHex();
    }
    EXPECT_GT(base, 700);  // mostly solid white
    EXPECT_GT(purple, 0);
    EXPECT_GT(cyan, 0);
    EXPECT_GT(black, 0);   // dropout flicker
    // Bursts are short: at most 0.6 s of every 4 s window.
    EXPECT_LE(800 - base, 10 * 12 + 10);

    // Strip view: all white between bursts, accents/black only during them.
    // One burst per interval: count burst starts over 120 s at 12 s.
    int starts = 0;
    bool was = false;
    for (int i = 0; i < 2400; ++i) {
        const bool now = EffectEngine::SolidGlitchColorAt(pal, i * 0.05f, 12.0f) != pal[0] ||
                         (i % 2 == 1 && was);  // dropout slots can show white
        if (now && !was) ++starts;
        was = now;
    }
    EXPECT_GE(starts, 8);
    EXPECT_LE(starts, 30);  // ~10 bursts; a flicker may split one

    EffectEngine engine;
    sg.speed = Effect::kFadeLoopSeconds / 4.0f;  // one burst every 4 s
    engine.SetEffect(sg);
    ASSERT_TRUE(engine.IsPatternEffect());
    int brokenFrames = 0;
    for (int i = 0; i < 800; ++i) {
        const auto g = engine.PatternAt(i * 0.05f);
        ASSERT_EQ(g.size(), 60u);
        bool broken = false;
        for (const auto& c : g) {
            if (c != pal[0]) broken = true;
            EXPECT_TRUE(c == pal[0] || c == pal[1] || c == pal[2] || c == Color(0, 0, 0)) << c.ToHex();
        }
        brokenFrames += broken;
    }
    EXPECT_GT(brokenFrames, 0);
    EXPECT_LT(brokenFrames, 130);

    EffectType t;
    ASSERT_TRUE(EffectManager::TypeFromName("solid glitch", t));
    EXPECT_EQ(t, EffectType::SolidGlitch);
}

TEST(PaletteTest, GlitchIsTwinkleWithBursts) {
    EffectEngine engine;
    Effect glitch;
    ASSERT_TRUE(EffectManager::FindBuiltIn("glitch", glitch));
    EXPECT_EQ(glitch.type, EffectType::Glitch);
    ASSERT_EQ(glitch.palette.size(), 3u);
    engine.SetEffect(glitch);
    ASSERT_TRUE(engine.IsPatternEffect());

    // Sample 40 s at the background's 50 ms rate.
    int dark = 0, white = 0, changes = 0, bright = 0;
    std::vector<Color> prev;
    for (int i = 0; i < 800; ++i) {
        const float s = i * 0.05f;
        const auto g = engine.PatternAt(s);
        ASSERT_EQ(g.size(), 60u);
        EXPECT_EQ(g, engine.PatternAt(s));  // deterministic
        if (!prev.empty() && g != prev) ++changes;
        prev = g;
        int off = 0;
        for (const auto& c : g) {
            if (c == Color(0, 0, 0)) ++off;
            if (c == Color(255, 255, 255)) ++white;
            if (std::max({c.r, c.g, c.b}) > 200) ++bright;
        }
        if (off >= static_cast<int>(g.size()) / 2) ++dark;  // blackout burst
    }
    EXPECT_GT(changes, 600);  // always twinkling
    EXPECT_GT(bright, 0);     // stars reach full colour
    EXPECT_GT(dark, 0);       // blackout bursts happen
    EXPECT_GT(white, 0);      // and white sparks

    // Between bursts the sky is never fully off: every LED has the dim glow.
    const auto quiet = engine.PatternAt(0.0f);
    int lit = 0;
    for (const auto& c : quiet) lit += (c.r | c.g | c.b) != 0;
    EXPECT_GT(lit, 50);
    EXPECT_EQ(EffectManager::NameOf(EffectType::Glitch), "Glitch");
    EffectType t;
    ASSERT_TRUE(EffectManager::TypeFromName("GLITCH", t));
    EXPECT_EQ(t, EffectType::Glitch);
}

TEST(EffectEngineTest, BreathingLevelStaysInRangeAndIsSmooth) {
    float previous = EffectEngine::BreathingLevel(-10.0f);
    for (float t = -10.0f; t < 10.0f; t += 0.01f) {
        const float level = EffectEngine::BreathingLevel(t);
        EXPECT_GE(level, 0.0f);
        EXPECT_LE(level, 1.0f);
        EXPECT_NEAR(level, previous, 0.02f);
        previous = level;
    }
}
