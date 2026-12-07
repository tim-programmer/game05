#include <gtest/gtest.h>

#include "sprite_motion.h"

TEST(SpriteMotion, StandingStillHasNoMotion)
{
    const auto motion = spriteMotion(-1.0f, 1, -1.0f);
    EXPECT_EQ(motion.bob, 0.0f);
    EXPECT_EQ(motion.lean, 0.0f);
}

TEST(SpriteMotion, AStepStartsAndEndsOnTheGround)
{
    // No jump when a step begins or the sprite lands on its tile.
    for (float step : { 0.0f, 1.0f, 1.5f }) {
        const auto motion = spriteMotion(step, 1, -1.0f);
        EXPECT_NEAR(motion.bob, 0.0f, 1e-5f) << step;
        EXPECT_NEAR(motion.lean, 0.0f, 1e-5f) << step;
    }
}

TEST(SpriteMotion, MidStepHopsAndLeansIntoTheStep)
{
    EXPECT_LT(spriteMotion(0.5f, 1, -1.0f).bob, 0.0f);
    EXPECT_GT(spriteMotion(0.5f, 1, -1.0f).lean, 0.0f);
    EXPECT_LT(spriteMotion(0.5f, -1, -1.0f).lean, 0.0f);
    EXPECT_EQ(spriteMotion(0.5f, 0, -1.0f).lean, 0.0f); // straight up or down
}

TEST(SpriteMotion, AFlinchSettlesBackUpright)
{
    EXPECT_NE(spriteMotion(-1.0f, 0, 0.5f).lean, 0.0f);
    EXPECT_NEAR(spriteMotion(-1.0f, 0, 0.0f).lean, 0.0f, 1e-5f);
    EXPECT_NEAR(spriteMotion(-1.0f, 0, 1.0f).lean, 0.0f, 1e-5f);
    EXPECT_EQ(spriteMotion(-1.0f, 0, 0.5f).bob, 0.0f);
}
