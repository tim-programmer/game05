#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "ink.h"

/// The adjustable parts of a generated character. Each has a fixed list of options.
enum class feature : uint8_t {
    sex,
    build,
    height,
    skin,
    face,
    eyes,
    brows,
    nose,
    mouth,
    hair,
    hair_colour,
    beard,
    clothing,
    cloth_colour,
    armour,
    helmet,
    weapon,
    shield,
    stance,
    accessory,
    species,
    count
};
constexpr size_t feature_count = static_cast<size_t>(feature::count);

/// Display name of a feature, and the names of its options (the span's size is the option count).
const char* featureName(feature);
std::span<const char* const> featureOptions(feature);

/// A character: one option per feature, plus the seed for the hand-drawn wobble.
struct character_spec {
    std::array<uint8_t, feature_count> choice {};
    uint32_t seed { 1 };

    int operator[](feature part) const { return choice[static_cast<size_t>(part)]; }
    /// Set an option; out-of-range values wrap around the feature's list.
    character_spec& set(feature part, int option);

    /// A human with every other feature picked at random from `seed`, avoiding odd mixes (a shield
    /// with a two-handed weapon).
    static character_spec random(uint32_t seed);
    /// A humanoid monster (any species but human) picked at random from `seed`.
    static character_spec randomMonster(uint32_t seed);
    /// Drop what the species can't show: beards on skulls and snouts, hair under crests, hats over
    /// horns or crests, armour over a loincloth. Call it after changing the species.
    character_spec& suitSpecies();
};

/// Draw a character facing the viewer, in the ink style of the scribble tiles, on a transparent
/// `size` x `size` image (laid out for 128). The same spec always gives the same image.
image drawCharacter(const character_spec&, int size = 128);
