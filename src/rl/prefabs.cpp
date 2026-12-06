#include "prefabs.h"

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

prefab_map loadMobPrefabs(flecs::world& world, const nlohmann::json& mobs, const items& itemCatalog)
{
    prefab_map prefabs;
    for (const auto& [name, data] : mobs.items()) {
        if (!data.contains("tags"))
            log_throw("Mob {} has no tags defined!", name);

        const auto& tags = data.at("tags");
        const auto attributes = tags.value("stats", nlohmann::json::object());
        const auto senses = tags.value("perceptive", nlohmann::json::object());
        const int health = diceValue(tags.value("harmable", nlohmann::json(1)));
        const int energy = diceValue(tags.value("stamina", nlohmann::json(0)));
        const int magic = diceValue(tags.value("mana", nlohmann::json(0)));

        std::vector<item> carried;
        for (const auto& entry : tags.value("inventory", nlohmann::json::array())) {
            const std::string itemName{ entry.value("item", "") };
            if (itemName.empty())
                log_throw("Mob {} has an inventory item with no name!", name);
            carried.emplace_back(itemCatalog.getItem(itemName));
            carried.back().quantity = entry.value("quantity", 1);
            carried.back().equipped = entry.value("equipped", false);
        }

        auto prefab = world.prefab()
            .set<harmable>({ health, health })
            .set<mana>({ magic, magic })
            .set<stamina>({ energy, energy })
            .set<inventory>({ carried })
            .add<ai_controlled>()
            .set<stats>({
                name,
                2.0f,
                attributes.value("strength", 10),
                attributes.value("dexterity", 10),
                attributes.value("constitution", 10),
                attributes.value("intelligence", 10),
                attributes.value("wisdom", 10),
                attributes.value("charisma", 10),
                attributes.value("experience", 0),
                attributes.value("movement_speed", 1.0f),
                attributes.value("race", std::string{}),
            })
            .set<perceptive>({
                senses.value("sight_range", 3),
                senses.value("max_sight_radius", 5),
                senses.value("hearing_range", 3),
            });
        prefab.set_name(name.c_str());

        // Hostile is the default for anything not listed.
        if (auto groups = loadAllegiance(name, tags); !groups.reactions.empty())
            prefab.set<allegiance>(groups);

        if (tags.contains("lootable")) {
            const auto& loot = tags["lootable"];
            // Roll experience before quantity, as the original loader did.
            const auto experience = static_cast<uint32_t>(diceValue(loot["experience"]));
            const auto coins = static_cast<uint64_t>(diceValue(loot["quantity"])) * coinMultiplier(loot["type"]);
            prefab.set<lootable>({ coins, experience });
        }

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

}
