#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "character.h"
#include "ink.h"

/// Non-humanoid monsters. Each kind has its own body plan, drawn facing the viewer.
enum class creature : uint8_t { slime, ooze, spider, beetle, bat, wolf, rat, floating_eye, drake, count };
constexpr size_t creature_count = static_cast<size_t>(creature::count);

/// The adjustable parts of a creature. Not every kind uses every trait (see creatureUses).
enum class trait : uint8_t { colour, size, eyes, horns, teeth, pattern, count };
constexpr size_t trait_count = static_cast<size_t>(trait::count);

const char* creatureName(creature);
const char* traitName(trait);
/// The names of a trait's options (the span's size is the option count).
std::span<const char* const> traitOptions(trait);
/// Whether a kind of creature shows a trait; the editor only offers the ones it does.
bool creatureUses(creature, trait);

/// A creature: its kind, one option per trait, and the seed for the hand-drawn wobble.
struct creature_spec {
    creature kind { creature::slime };
    std::array<uint8_t, trait_count> choice {};
    uint32_t seed { 1 };

    int operator[](trait part) const { return choice[static_cast<size_t>(part)]; }
    /// Set an option; out-of-range values wrap around the trait's list.
    creature_spec& set(trait part, int option);
    static creature_spec random(uint32_t seed);
};

/// Draw a creature facing the viewer, in the ink style, on a transparent `size` x `size` image.
image drawCreature(const creature_spec&, int size = 128);

/// Any monster: a humanoid (a character of a non-human species) or a creature.
struct monster_spec {
    bool humanoid { false };
    character_spec body;
    creature_spec beast;

    /// Half humanoids, half creatures.
    static monster_spec random(uint32_t seed);
    /// A species ("Human", "Goblin") or creature ("Wolf") by its display name, with the rest picked
    /// from `seed`; nothing if no species or creature has that name.
    static std::optional<monster_spec> named(std::string_view kind, uint32_t seed);
};

image drawMonster(const monster_spec&, int size = 128);

/// Where a standee's base sits, as a fraction of its height from the top.
constexpr float standee_ground = 0.9f;
/// A monster mounted like a board game piece: the figure, a little smaller, on a white card cut
/// around it and edged in ink, standing in an oval base centred at standee_ground.
image drawStandee(const monster_spec&, int size = 128);
