#include "prefabs.h"

#include <algorithm>

#include "../dice.h"
#include "actions.h"
#include "components/actor.h"
#include "components/harmable.h"
#include "components/inventory.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

namespace rl {

int diceValue(const nlohmann::json& j)
{
    if (j.is_number_integer())
        return j.get<int>();
    if (j.is_string())
        return dice::roll(j.get<std::string_view>());
    log_throw("Invalid dice value in JSON: must be integer or dice string.");
}

static uint64_t coinMultiplier(const nlohmann::json& type)
{
    if (!type.is_string())
        return 0;
    const auto name = type.get<std::string>();
    if (name == "copper")
        return 1;
    if (name == "silver")
        return 10;
    if (name == "gold")
        return 100;
    if (name == "platinum")
        return 1000;
    log_throw("Unknown lootable type string: {}", name);
}

static allegiance loadAllegiance(const std::string& mob, const nlohmann::json& tags)
{
    allegiance groups;
    const std::pair<const char*, allegiance::reaction> keys[] = {
        { "friendly", allegiance::reaction::friendly },
        { "neutral", allegiance::reaction::neutral },
        { "hostile", allegiance::reaction::hostile },
    };
    for (const auto& [key, reaction] : keys) {
        if (!tags.contains(key))
            continue;
        if (!tags[key].is_array())
            log_throw("Mob {} {} tag is not an array!", mob, key);
        for (const auto& race : tags[key])
            groups.reactions.emplace(race.get<std::string>(), reaction);
    }
    return groups;
}

void applyActorTags(flecs::entity actor, const std::string& name, const nlohmann::json& tags, const items& itemCatalog)
{
    const auto attributes = tags.value("stats", nlohmann::json::object());
    const auto senses = tags.value("perceptive", nlohmann::json::object());
    const int health = diceValue(tags.value("harmable", nlohmann::json(1)));
    const int energy = diceValue(tags.value("stamina", nlohmann::json(0)));
    const int magic = diceValue(tags.value("mana", nlohmann::json(0)));

    std::vector<item> carried;
    for (const auto& entry : tags.value("inventory", nlohmann::json::array())) {
        const std::string itemName { entry.value("item", "") };
        if (itemName.empty())
            log_throw("{} has an inventory item with no name!", name);
        carried.emplace_back(itemCatalog.getItem(itemName));
        carried.back().quantity = entry.value("quantity", 1);
        carried.back().equipped = entry.value("equipped", false);
    }

    actor.set<harmable>({ .cur_hp = health, .max_hp = health })
        .set<mana>({ .cur_mana = magic, .max_mana = magic })
        .set<stamina>({ .cur_stamina = energy, .max_stamina = energy })
        .set<inventory>({ carried })
        .set<stats>({
            .name = name,
            .age = attributes.value("age", 0.0f),
            .str = attributes.value("strength", 10),
            .dex = attributes.value("dexterity", 10),
            .con = attributes.value("constitution", 10),
            .intel = attributes.value("intelligence", 10),
            .wis = attributes.value("wisdom", 10),
            .cha = attributes.value("charisma", 10),
            .experience = attributes.value("experience", 0),
            .movement_speed = attributes.value("movement_speed", 1.0f),
            .race = attributes.value("race", std::string {}),
        })
        .set<perceptive>({
            .sight_radius = senses.value("sight_range", 3),
            .max_sight_radius = senses.value("max_sight_radius", 5),
            .hearing_radius = senses.value("hearing_range", 3),
        });

    // Hostile is the default for anything not listed.
    if (auto groups = loadAllegiance(name, tags); !groups.reactions.empty())
        actor.set<allegiance>(groups);

    if (tags.contains("purse"))
        actor.set<purse>({ .copper = static_cast<uint64_t>(diceValue(tags["purse"])) });

    if (tags.contains("lootable")) {
        const auto& loot = tags["lootable"];
        // Roll experience before quantity, as the original loader did.
        const auto experience = static_cast<uint32_t>(diceValue(loot["experience"]));
        const auto coins = static_cast<uint64_t>(diceValue(loot["quantity"])) * coinMultiplier(loot["type"]);
        actor.set<lootable>({ .amount = coins, .experience = experience });
    }
}

prefab_map loadMobPrefabs(flecs::world& world, const nlohmann::json& mobs, const items& itemCatalog)
{
    prefab_map prefabs;
    for (const auto& [name, data] : mobs.items()) {
        if (!data.contains("tags"))
            log_throw("Mob {} has no tags defined!", name);
        auto prefab = world.prefab(name.c_str()).add<ai_controlled>();
        applyActorTags(prefab, name, data.at("tags"), itemCatalog);
        prefabs.emplace(name, prefab);
    }
    return prefabs;
}

flecs::entity spawnFromPrefab(flecs::world& world, const prefab_map& prefabs, const std::string& name)
{
    const auto it = prefabs.find(name);
    if (it == prefabs.end())
        log_throw("Prefab entity {} not found!", name);
    return world.entity().is_a(it->second);
}

std::optional<map_location> findFreeSpawn(const dungeon_map& map, std::span<const flecs::entity> occupants, int attempts)
{
    for (int attempt = 0; attempt < attempts; ++attempt) {
        const auto candidate = map.getMobSpawnPoint();
        const bool taken = std::ranges::any_of(occupants, [&](flecs::entity occupant) {
            const auto* at = occupant.is_alive() ? occupant.try_get<location>() : nullptr;
            return at && effectiveLocation(*at) == candidate;
        });
        if (!taken)
            return candidate;
    }
    return std::nullopt;
}

}
