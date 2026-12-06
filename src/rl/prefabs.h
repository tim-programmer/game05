#pragma once

#include <map>
#include <optional>
#include <span>
#include <string>

#include <flecs.h>
#include <nlohmann/json.hpp>

#include "items.h"
#include "rl_map.h"

namespace rl {

using prefab_map = std::map<std::string, flecs::entity>;

/// An integer, or a dice string such as "2d6+1" that is rolled once.
int diceValue(const nlohmann::json&);

/// Set an actor's components from a "tags" block, as used by mobs and the player in the game data.
void applyActorTags(flecs::entity, const std::string& name, const nlohmann::json& tags, const items&);

/// Build one flecs prefab per entry of the "mobs" game data. Render data is not read here.
prefab_map loadMobPrefabs(flecs::world&, const nlohmann::json& mobs, const items&);

flecs::entity spawnFromPrefab(flecs::world&, const prefab_map&, const std::string& name);

/// A random walkable tile that none of the occupants stands on, or nothing if `attempts` tries all fail.
std::optional<map_location> findFreeSpawn(const dungeon_map&, std::span<const flecs::entity> occupants, int attempts = 256);

}
