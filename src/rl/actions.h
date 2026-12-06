#pragma once

#include <deque>
#include <span>
#include <string>
#include <string_view>

#include <flecs.h>

#include "abilities.h"
#include "components/inventory.h"
#include "rl_map.h"

namespace rl {

struct action_intent { };

struct allegiance
{
    enum class reaction {
        hostile,
        friendly,
        neutral
    };
    std::map<std::string, reaction> reactions;
};

struct location {
    map_location cur_loc;
    std::deque<map_location> move_queue;
};

struct over_time_effect
{
    /// Dice expression for the amount healed per tick.
    std::string value{ };
    /// Number of ticks/turns the effect lasts for.
    int duration{ 0 };
    /// ticks/turns in-between the application of thhe damage/heal.
    int period{ 0 };
    /// Chance of the effect occurring on the given application. <= 0 is none, >= 1 is always.
    float chance{ 1.0f };
    std::string item_name;
    int elapsed_turns{ 0 };
};

struct health_change {
    std::string msg;
    int value{ 0 };
};

struct player_action {
    enum class type { move, wait, cast };
    type kind;
    map_location tile{};
    const ability* spell{ nullptr };
};

enum class action_result { spent_turn, blocked, invalid_target, insufficient_resources };

/// Where the actor will stand once its queued moves finish.
map_location effectiveLocation(const location&);
void queueAttack(flecs::entity target, flecs::entity attacker, const ability& spell, int damage);
bool canPayAbilityCost(flecs::entity, const ability&);
bool canTarget(const dungeon_map&, const map_location& caster, const map_location& target, int range);
bool affectsTile(const dungeon_map&, const map_location& target, const map_location& tile, int radius);
bool tryMove(const dungeon_map&, flecs::entity, const map_location& direction, const ability& attack, std::span<const flecs::entity>);
action_result takePlayerTurn(const dungeon_map&, flecs::entity, const player_action&, const ability& attack,
    std::span<const flecs::entity>, size_t& turns);
int equipmentLightRadius(const inventory&);
health_change advanceHealingEffect(over_time_effect&, std::string_view targetName);

}
