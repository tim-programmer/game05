#pragma once

#include <functional>
#include <string>
#include <vector>

#include <flecs.h>

#include "actions.h"
#include "components/harmable.h"

namespace rl {

/// How the turn rules report back to the presentation layer. Every hook is optional.
struct turn_hooks {
    /// A combat or effect message for the player's log.
    std::function<void(const std::string&)> log;
    /// The entity took damage.
    std::function<void(flecs::entity)> hurt;
    /// The entity is about to be destroyed.
    std::function<void(flecs::entity)> died;
    /// The player's action has been resolved and visibility updated.
    std::function<void()> playerActed;
};

/// Positive amounts damage, negative amounts heal. Destroys the entity when it reaches 0 HP.
void applyHealthChange(flecs::entity, harmable&, int amount, const std::string& message, const turn_hooks&);

/// Apply the equip effects of every equipped item once, as when the actor spawns.
void applyStartingEquipment(flecs::entity, const turn_hooks&);

/// Recompute map visibility around the player, using sight and equipped light.
void updateVisibility(dungeon_map&, flecs::entity player);

/// Register the systems that resolve a turn, in order: combat, over-time effects,
/// waking the AI after the player acts, AI choice, then movement.
/// The map, attack and entities must outlive the world.
void registerTurnSystems(flecs::world&, dungeon_map&, flecs::entity player, const ability& attack,
    const std::vector<flecs::entity>& entities, turn_hooks);

}
