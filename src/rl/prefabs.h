#pragma once

#include <map>
#include <string>

#include <flecs.h>
#include <nlohmann/json.hpp>

#include "items.h"

namespace rl {

using prefab_map = std::map<std::string, flecs::entity>;

/// An integer, or a dice string such as "2d6+1" that is rolled once.
int diceValue(const nlohmann::json&);

/// Build one flecs prefab per entry of the "mobs" game data. Render data is not read here.
prefab_map loadMobPrefabs(flecs::world&, const nlohmann::json& mobs, const items&);

flecs::entity spawnFromPrefab(flecs::world&, const prefab_map&, const std::string& name);

}
