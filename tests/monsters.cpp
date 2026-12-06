#include <gtest/gtest.h>

#include <vector>

#include "monster.h"

namespace {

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

TEST(Monsters, EveryKindAndTraitHasNamedOptions)
{
    for (size_t kind = 0; kind < creature_count; ++kind) {
        ASSERT_NE(creatureName(static_cast<creature>(kind)), nullptr);
        EXPECT_TRUE(creatureUses(static_cast<creature>(kind), trait::colour));
        EXPECT_TRUE(creatureUses(static_cast<creature>(kind), trait::size));
    }
    for (size_t part = 0; part < trait_count; ++part) {
        EXPECT_GE(traitOptions(static_cast<trait>(part)).size(), 2u) << traitName(static_cast<trait>(part));
    }
    EXPECT_STREQ(traitName(trait::teeth), "Teeth");
    EXPECT_STREQ(creatureName(creature::floating_eye), "Floating eye");
    EXPECT_STREQ(featureOptions(feature::species)[9], "Demon");
}

TEST(Monsters, SameSpecGivesTheSameImage)
{
    for (uint32_t seed : { 3u, 4u }) {
        const auto spec = monster_spec::random(seed);
        EXPECT_EQ(drawMonster(spec).getData(), drawMonster(spec).getData()) << "seed " << seed;
    }
}

// Each kind's traits are honest: the ones it uses change the drawing, option by option, and the
// ones it doesn't use (which the editor hides) change nothing.
TEST(Monsters, UsedTraitsChangeTheDrawingAndUnusedOnesDoNot)
{
    for (size_t kind = 0; kind < creature_count; ++kind) {
        creature_spec base;
        base.kind = static_cast<creature>(kind);
        const auto plain = drawCreature(base).getData();
        for (size_t part = 0; part < trait_count; ++part) {
            const auto which = static_cast<trait>(part);
            std::vector<std::vector<uint8_t>> drawings { plain };
            for (int option = 1; option < static_cast<int>(traitOptions(which).size()); ++option) {
                auto spec = base;
                spec.set(which, option);
                const auto pixels = drawCreature(spec).getData();
                if (!creatureUses(base.kind, which)) {
                    EXPECT_EQ(pixels, plain) << creatureName(base.kind) << " ignores " << traitName(which);
                    continue;
                }
                for (size_t other = 0; other < drawings.size(); ++other)
                    EXPECT_NE(pixels, drawings[other]) << creatureName(base.kind) << ": " << traitName(which) << " "
                                                       << traitOptions(which)[static_cast<size_t>(option)] << " looks like "
                                                       << traitOptions(which)[other];
                drawings.push_back(pixels);
            }
        }
    }
}

TEST(Monsters, InkStaysInsideATransparentFrame)
{
    for (int size : { 32, 64, 128, 256 }) {
        for (uint32_t seed = 1; seed <= 80; ++seed) {
            const auto figure = drawMonster(monster_spec::random(seed), size);
            ASSERT_TRUE(frameIsTransparent(figure)) << "size " << size << ", seed " << seed;
        }
    }
    // Every creature at its largest, and every species tall and heavy with horns, wings and tails.
    for (size_t kind = 0; kind < creature_count; ++kind) {
        creature_spec big;
        big.kind = static_cast<creature>(kind);
        big.set(trait::size, 2).set(trait::horns, 2).set(trait::eyes, 2).set(trait::teeth, 2);
        EXPECT_TRUE(frameIsTransparent(drawCreature(big))) << creatureName(big.kind);
    }
    for (int species = 1; species < static_cast<int>(featureOptions(feature::species).size()); ++species) {
        character_spec big;
        big.set(feature::species, species).set(feature::height, 2).set(feature::build, 2).set(feature::hair, 5)
            .set(feature::weapon, 3).set(feature::shield, 2);
        EXPECT_TRUE(frameIsTransparent(drawCharacter(big))) << featureOptions(feature::species)[static_cast<size_t>(species)];
    }
}

TEST(Monsters, ChangingSpeciesTidiesWhatItCannotShow)
{
    // A bearded, haired, helmeted human in plate and a loincloth, turned into a skeleton and a lizardfolk.
    for (int species : { 4, 6 }) {
        character_spec spec;
        spec.set(feature::beard, 3).set(feature::hair, 2).set(feature::helmet, 3).set(feature::clothing, 4).set(feature::armour, 3);
        spec.set(feature::species, species).suitSpecies();
        EXPECT_EQ(spec[feature::beard], 0);
        EXPECT_EQ(spec[feature::hair], 0);
        EXPECT_EQ(spec[feature::helmet], species == 6 ? 0 : 3); // a crest pushes the helm off; a skull can wear one
        EXPECT_EQ(spec[feature::armour], 0);
    }
}

TEST(Monsters, RandomHumanoidsAreNeverHumanAndCharactersAlwaysAre)
{
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        const auto monster = character_spec::randomMonster(seed);
        EXPECT_NE(monster[feature::species], 0) << "seed " << seed;
        const int species = monster[feature::species];
        if (species == 8 || species == 9 || species == 7) { // horned: minotaur, demon, kobold
            EXPECT_EQ(monster[feature::helmet], 0) << "seed " << seed;
        }
        if (monster[feature::clothing] == 4) {
            EXPECT_EQ(monster[feature::armour], 0) << "seed " << seed;
        }
        EXPECT_EQ(character_spec::random(seed)[feature::species], 0) << "seed " << seed;
        EXPECT_LT(character_spec::random(seed)[feature::clothing], 4) << "seed " << seed; // no loincloths on people
    }
}
