#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "character.h"

namespace {

// Every option of every feature is visible on this character: short hair, no helmet,
// tunic, no armour, nothing in either hand.
character_spec plainCharacter()
{
    character_spec spec;
    spec.set(feature::hair, 1);
    return spec;
}

bool frameIsTransparent(const image& img)
{
    for (int step = 0; step < img.getWidth(); ++step) {
        if (img.getPixel(step, 0).a || img.getPixel(step, img.getHeight() - 1).a
            || img.getPixel(0, step).a || img.getPixel(img.getWidth() - 1, step).a)
            return false;
    }
    return true;
}

}

TEST(Characters, EveryFeatureHasNamedOptions)
{
    for (size_t part = 0; part < feature_count; ++part) {
        const auto which = static_cast<feature>(part);
        ASSERT_NE(featureName(which), nullptr);
        EXPECT_GE(featureOptions(which).size(), 2u) << featureName(which);
        for (const char* option : featureOptions(which))
            EXPECT_NE(option, nullptr);
    }
    // The name table follows the enum's order, so the editor's labels match.
    EXPECT_STREQ(featureName(feature::sex), "Sex");
    EXPECT_STREQ(featureName(feature::hair_colour), "Hair colour");
    EXPECT_STREQ(featureName(feature::weapon), "Weapon");
    EXPECT_STREQ(featureName(feature::shield), "Shield");
    EXPECT_STREQ(featureOptions(feature::weapon)[3], "Spear");

    // Out-of-range choices wrap around the feature's list.
    character_spec spec;
    spec.set(feature::sex, 3);
    EXPECT_EQ(spec[feature::sex], 1);
    spec.set(feature::weapon, -1);
    EXPECT_EQ(spec[feature::weapon], static_cast<int>(featureOptions(feature::weapon).size()) - 1);
}

TEST(Characters, SameSpecGivesTheSameImage)
{
    const auto spec = character_spec::random(42);
    const auto first = drawCharacter(spec);
    EXPECT_EQ(first.getData(), drawCharacter(spec).getData());
    EXPECT_EQ(first.getWidth(), 128);
    EXPECT_EQ(first.getHeight(), 128);

    // The seed changes the hand-drawn wobble even when every option matches.
    auto wobbled = spec;
    wobbled.seed = 43;
    EXPECT_NE(first.getData(), drawCharacter(wobbled).getData());
}

TEST(Characters, EveryOptionChangesTheDrawing)
{
    for (size_t part = 0; part < feature_count; ++part) {
        const auto which = static_cast<feature>(part);
        std::vector<std::vector<uint8_t>> drawings;
        for (int option = 0; option < static_cast<int>(featureOptions(which).size()); ++option) {
            auto spec = plainCharacter();
            spec.set(which, option);
            const auto pixels = drawCharacter(spec).getData();
            for (size_t other = 0; other < drawings.size(); ++other)
                EXPECT_NE(pixels, drawings[other]) << featureName(which) << ": " << featureOptions(which)[static_cast<size_t>(option)]
                                                   << " looks the same as " << featureOptions(which)[other];
            drawings.push_back(pixels);
        }
    }
}

TEST(Characters, EmptyHandsShowSkinBeyondBothWrists)
{
    auto spec = plainCharacter();
    spec.set(feature::height, 1).set(feature::stance, 1);
    const auto pale = drawCharacter(spec);
    const auto dark = drawCharacter(spec.set(feature::skin, 5));

    // Sample each palm just below the end of the braced forearm.
    EXPECT_NE(pale.getPixel(40, 76), dark.getPixel(40, 76));
    EXPECT_NE(pale.getPixel(84, 80), dark.getPixel(84, 80));
}

TEST(Characters, StancesHaveDistinctLegSilhouettesAtSpriteSize)
{
    std::vector<image> stances;
    auto spec = plainCharacter();
    for (size_t stance = 0; stance < featureOptions(feature::stance).size(); ++stance) {
        auto figure = drawCharacter(spec.set(feature::stance, static_cast<int>(stance)), 64);
        for (const auto& previous : stances) {
            int changed = 0;
            for (int y = 48; y < 64; ++y) {
                for (int x = 0; x < 64; ++x)
                    changed += (figure.getPixel(x, y).a >= 128) != (previous.getPixel(x, y).a >= 128);
            }
            EXPECT_GT(changed, 15) << featureOptions(feature::stance)[stance];
        }
        stances.push_back(std::move(figure));
    }
}

TEST(Characters, RobeLeavesALiftedBootVisible)
{
    // Compare the mid-step boot under a robe with the same boot under a short tunic.
    auto spec = plainCharacter();
    spec.set(feature::stance, 2);
    const auto tunic = drawCharacter(spec.set(feature::clothing, 0));
    const auto robe = drawCharacter(spec.set(feature::clothing, 1));
    int differing = 0;
    for (int y = 112; y < 117; ++y) {
        for (int x = 46; x < 60; ++x)
            differing += tunic.getPixel(x, y) != robe.getPixel(x, y);
    }
    EXPECT_EQ(differing, 0);
}

TEST(Characters, InkStaysInsideATransparentFrame)
{
    for (int size : { 32, 64, 128, 256 }) {
        for (uint32_t seed = 1; seed <= 60; ++seed) {
            const auto figure = drawCharacter(character_spec::random(seed), size);
            ASSERT_TRUE(frameIsTransparent(figure)) << "size " << size << ", seed " << seed;
            EXPECT_GT(figure.getPixel(size / 2, size / 2).a, 0) << "size " << size << ", seed " << seed;
        }
    }
    // The tallest, widest options together: heavy, tall, a bun or spiky hair, a spear, a kite shield.
    for (int hair : { 4, 5 }) {
        character_spec big;
        big.set(feature::build, 2).set(feature::height, 2).set(feature::hair, hair).set(feature::weapon, 3)
            .set(feature::shield, 2).set(feature::armour, 3).set(feature::clothing, 1).set(feature::beard, 3);
        EXPECT_TRUE(frameIsTransparent(drawCharacter(big))) << "hair " << hair;
        big.set(feature::helmet, 3);
        EXPECT_TRUE(frameIsTransparent(drawCharacter(big))) << "hair " << hair << " with a helm";
    }
}

TEST(Characters, RandomCharactersAvoidOddMixes)
{
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        const auto spec = character_spec::random(seed);
        for (size_t part = 0; part < feature_count; ++part)
            ASSERT_LT(spec.choice[part], featureOptions(static_cast<feature>(part)).size());
        if (spec[feature::sex] == 1) {
            EXPECT_EQ(spec[feature::beard], 0) << "seed " << seed;
        }
        const int weapon = spec[feature::weapon];
        if (weapon == 3 || weapon == 4 || weapon == 5) {
            EXPECT_EQ(spec[feature::shield], 0) << "seed " << seed;
        }
    }
}
