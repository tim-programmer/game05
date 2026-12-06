#include <gtest/gtest.h>

#include "actions.h"
#include "components/combat_intent.h"
#include "components/harmable.h"
#include "components/mana.h"
#include "components/stats.h"
#include "dice.h"
#include "rng.h"
#include "signal_queue.h"
#include "viewport_layout.h"

using namespace rl;

TEST(MapGeneration, BspStopsAtUnsplittableLeaves)
{
    for (int size : { 24, 66 }) {
        const auto config = nlohmann::json::parse(R"({
            "techniques": [{ "algorithm": "bsp", "border": 1, "min_leaf": 16, "max_leaf": 20 }]
        })");
        rl::dungeon_map map;
        map.generate(config, size, size);

        ASSERT_EQ(map.getSpawnPoints().size(), 1u);
        EXPECT_TRUE(map.isWalkable(map.getSpawnPoints().front()));
    }
}

TEST(Fireball, IncludesFullRadiusAndRespectsWalls)
{
    rl::dungeon_map map;
    map.generateArena(16, 16);
    // Insert one wall into the otherwise empty fixture.
    auto& tiles = const_cast<std::vector<int>&>(map.getMapData());
    tiles[7 + 6 * map.getWidth()] = static_cast<int>(rl::tile_type::wall);
    map.computeVisibility(3, 5, 3, 9);

    flecs::world world;
    auto caster = world.entity().set<location>({ { 3, 5 }, {} }).set<mana>({ 100, 100 });
    auto atRadius = world.entity().set<location>({ { 9, 5 }, {} }).set<harmable>({ 20, 20 });
    auto behindWall = world.entity().set<location>({ { 7, 7 }, {} }).set<harmable>({ 20, 20 });
    size_t turns = 0;
    const std::vector<flecs::entity> foes{ atRadius, behindWall };

    rl::ability fireball;
    fireball.range = 5;
    fireball.area_of_effect = 2;
    fireball.cst_type = rl::cost_type::mana;
    fireball.base_cost = 20;
    fireball.damage = "15";

    EXPECT_EQ(takePlayerTurn(map, caster, { player_action::type::cast, { 9, 5 }, &fireball }, fireball, foes, turns), action_result::invalid_target);
    EXPECT_EQ(turns, 0u);
    EXPECT_FALSE(caster.has<action_intent>());
    EXPECT_EQ(caster.get<mana>().cur_mana, 100);
    EXPECT_FALSE(atRadius.has<combat_intent>());

    EXPECT_EQ(takePlayerTurn(map, caster, { player_action::type::cast, { 7, 5 }, &fireball }, fireball, foes, turns), action_result::spent_turn);
    EXPECT_EQ(turns, 1u);
    EXPECT_TRUE(caster.has<action_intent>());
    EXPECT_EQ(caster.get<mana>().cur_mana, 80);
    ASSERT_TRUE(atRadius.has<combat_intent>());
    ASSERT_EQ(atRadius.get<combat_intent>().attacks.size(), 1u);
    EXPECT_EQ(atRadius.get<combat_intent>().attacks.front().result.damage, 15);
    EXPECT_FALSE(behindWall.has<combat_intent>());

    caster.remove<action_intent>().set<mana>({ 0, 100 });
    EXPECT_EQ(takePlayerTurn(map, caster, { player_action::type::cast, { 7, 5 }, &fireball }, fireball, foes, turns),
        action_result::insufficient_resources);
    EXPECT_EQ(turns, 1u);
    EXPECT_FALSE(caster.has<action_intent>());
}

TEST(Fireball, FogOfWarDoesNotCountAsCurrentVisibility)
{
    rl::dungeon_map map;
    map.generateArena(16, 16);
    map.computeVisibility(4, 5, 2, 4);
    ASSERT_TRUE(map.isVisible({ 5, 5 }));
    map.computeVisibility(10, 5, 2, 4);

    EXPECT_GT(map.visibility(5, 5), 0.0f);
    EXPECT_FALSE(canTarget(map, { 10, 5 }, { 5, 5 }, 5));
    EXPECT_TRUE(canTarget(map, { 10, 5 }, { 6, 5 }, 4));
    EXPECT_FALSE(map.isWalkable(-1, 2));
}

TEST(Equipment, LightComesFromEquippedItems)
{
    rl::item torch{};
    torch.equip_effects.push_back(rl::ParseEffect(nlohmann::json{ { "light_source", 3 } }));
    inventory equipment{ { torch } };
    EXPECT_EQ(equipmentLightRadius(equipment), 0);
    equipment.item_list.front().equipped = true;
    EXPECT_EQ(equipmentLightRadius(equipment), 3);
}

TEST(Equipment, HealingUsesOneRollAndStopsAfterItsDuration)
{
    over_time_effect effect{ "1d1+3", 3, 2, 1.0f, "Ring" };

    EXPECT_EQ(advanceHealingEffect(effect, "Player").value, 0);
    auto change = advanceHealingEffect(effect, "Player");
    EXPECT_EQ(change.value, -4);
    EXPECT_EQ(change.msg, "Player healed for 4 from Ring");
    EXPECT_EQ(advanceHealingEffect(effect, "Player").value, 0);
    EXPECT_EQ(advanceHealingEffect(effect, "Player").value, 0);
    EXPECT_EQ(effect.elapsed_turns, 3);

    over_time_effect neverApplies{ "4", 1, 1, 0.0f, "Ring" };
    EXPECT_EQ(advanceHealingEffect(neverApplies, "Player").value, 0);
    EXPECT_EQ(neverApplies.elapsed_turns, 1);
}

TEST(Turns, MovementAndWaitUseTheSameTurnPath)
{
    dungeon_map map;
    map.generateArena(8, 8);
    flecs::world world;
    auto player = world.entity().set<location>({ { 1, 1 }, {} });
    const ability attack{};
    size_t turns = 0;

    EXPECT_EQ(takePlayerTurn(map, player, { player_action::type::move, { -1, 0 } }, attack, {}, turns),
        action_result::blocked);
    EXPECT_EQ(turns, 0u);
    EXPECT_TRUE(player.get<location>().move_queue.empty());

    EXPECT_EQ(takePlayerTurn(map, player, { player_action::type::move, { 1, 0 } }, attack, {}, turns),
        action_result::spent_turn);
    EXPECT_EQ(turns, 1u);
    ASSERT_EQ(player.get<location>().move_queue.size(), 1u);
    EXPECT_EQ(player.get<location>().move_queue.front(), (map_location{ 2, 1 }));
    player.remove<action_intent>();

    EXPECT_EQ(takePlayerTurn(map, player, { player_action::type::wait }, attack, {}, turns),
        action_result::spent_turn);
    EXPECT_EQ(turns, 2u);
    EXPECT_TRUE(player.has<action_intent>());
}

TEST(Layout, DrawableViewportScalesWithWindowDensity)
{
    const ViewportLayout normal({ 1000, 750 }, { 1000, 750 });
    const ViewportLayout doubled({ 1000, 750 }, { 2000, 1500 });
    EXPECT_EQ(normal.logicalMapSize(), doubled.logicalMapSize());
    EXPECT_EQ(normal.drawableMapSize(), (glm::ivec2{ 800, 600 }));
    EXPECT_EQ(doubled.drawableMapSize(), (glm::ivec2{ 1600, 1200 }));
    EXPECT_EQ(doubled.toDrawable({ 400, 300 }), (glm::vec2{ 800, 600 }));
}

TEST(RngAndDice, HandlesEqualNegativeBoundsAndMalformedInput)
{
    EXPECT_EQ(rng::randomize(0, 0), 0);
    EXPECT_EQ(rng::randomize(5, 5), 5);
    for (int i = 0; i < 32; ++i) {
        const auto negativeRange = rng::randomize(-3, 2);
        EXPECT_GE(negativeRange, -3);
        EXPECT_LE(negativeRange, 2);
        const auto swappedRange = rng::randomize(4, 2);
        EXPECT_GE(swappedRange, 2);
        EXPECT_LE(swappedRange, 4);
    }

    EXPECT_TRUE(rng::generateRandomOffsets(0, 1.0f).empty());
    EXPECT_EQ(rng::generateRandomOffsets(5, 1.0f).size(), 5u);
    EXPECT_EQ(rng::generateRandomOffsets(6, 1.0f).size(), 6u);

    EXPECT_EQ(dice::roll(""), 0);
    EXPECT_EQ(dice::roll("not_a_die"), 0);
    EXPECT_EQ(dice::roll("1d1"), 1);
    EXPECT_EQ(dice::roll("3d1+2"), 5);
    EXPECT_EQ(dice::roll("2d1-1"), 1);
    EXPECT_EQ(dice::roll("7"), 7);
}

TEST(MapGeneration, VoronoiCellularRandomWalkAndConnectAreasEdgeCases)
{
    {
        const auto config = nlohmann::json::parse(R"({
            "techniques": [{ "algorithm": "voronoi", "border": 1, "points": 4, "relaxations": 0 }]
        })");
        rl::dungeon_map map;
        map.generate(config, 20, 20);
        ASSERT_EQ(map.getSpawnPoints().size(), 1u);
        EXPECT_TRUE(map.isWalkable(map.getSpawnPoints().front()));
    }
    {
        const auto config = nlohmann::json::parse(R"({
            "techniques": [
                { "algorithm": "random", "border": 1, "live_cells": 0.4 },
                { "algorithm": "cellular", "border": 1, "iterations": 2, "connected_areas": true }
            ]
        })");
        rl::dungeon_map map;
        map.generate(config, 16, 16);
        ASSERT_EQ(map.getSpawnPoints().size(), 1u);
        EXPECT_TRUE(map.isWalkable(map.getSpawnPoints().front()));
    }
    {
        // 3x3 with border 1 leaves a single interior cell (no-progress walk stop condition).
        const auto config = nlohmann::json::parse(R"({
            "techniques": [
                { "algorithm": "random_walk", "border": 1 },
                { "algorithm": "connect_areas", "border": 1 }
            ]
        })");
        rl::dungeon_map map;
        map.generate(config, 3, 3);
        EXPECT_TRUE(map.isWalkable(1, 1));
    }
}

TEST(MapGeneration, MobSpawnHandlesVisitedTilesAndNoProgressMaps)
{
    rl::dungeon_map empty;
    EXPECT_FALSE(empty.begin() != empty.end());
    EXPECT_TRUE(empty.isOpaque(0, 0));
    EXPECT_THROW(empty.getMobSpawnPoint(), std::runtime_error);

    rl::dungeon_map map;
    map.generateArena(6, 6);
    EXPECT_TRUE(map.isOpaque(-1, 0));
    map.computeVisibility(1, 1, 10, 10);
    const auto spawn = map.getMobSpawnPoint();
    EXPECT_TRUE(map.isWalkable(spawn));

    auto& tiles = const_cast<std::vector<int>&>(map.getMapData());
    std::fill(tiles.begin(), tiles.end(), static_cast<int>(rl::tile_type::wall));
    EXPECT_THROW(map.getMobSpawnPoint(), std::runtime_error);
}

TEST(ItemsAndAbilities, ParsesMultiKeyEffectsIntegerFloatsAndFallbacks)
{
    const auto data = nlohmann::json::parse(R"({
        "items": {
            "Wand of Fire": {
                "type": "weapon",
                "subtype": "magic",
                "weight": 2,
                "cooldown": 1,
                "use_effects": [{
                    "damage": { "damage_type": "fire", "value": "2d6+4" },
                    "burn": { "damage_type": "fire", "period": 1, "duration": 3, "value": "1d4", "chance": 1 }
                }]
            }
        },
        "abilities": {
            "Fireball": {
                "icon": "fireball-icon",
                "cost_type": "none",
                "level_required": 5,
                "damage": 15,
                "damage_type": "fire"
            }
        }
    })");

    rl::items items;
    items.load(data);
    const auto wand = items.getItem("Wand of Fire");
    EXPECT_EQ(wand.subtype, rl::item_subtype::magic);
    EXPECT_FLOAT_EQ(wand.weight, 2.0f);
    EXPECT_FLOAT_EQ(wand.cooldown, 1.0f);
    ASSERT_EQ(wand.use_effects.size(), 2u);
    EXPECT_EQ(wand.use_effects[0].type, rl::effect_type::burn);
    EXPECT_EQ(wand.use_effects[0].duration, 3);
    EXPECT_FLOAT_EQ(wand.use_effects[0].chance, 1.0f);
    EXPECT_EQ(wand.use_effects[1].type, rl::effect_type::damage);
    EXPECT_EQ(wand.use_effects[1].value, "2d6+4");
    EXPECT_EQ(wand.use_effects[1].duration, 0);

    rl::abilities abilities;
    abilities.load(data);
    const auto* fireball = abilities.getAbility("Fireball");
    ASSERT_NE(fireball, nullptr);
    EXPECT_EQ(fireball->level_requirement, 5);
    EXPECT_EQ(fireball->cst_type, rl::cost_type::none);

    rl::item brokenLight{};
    brokenLight.equipped = true;
    brokenLight.equip_effects.push_back(rl::ParseEffect(nlohmann::json{ { "light_source", "1d4" } }));
    EXPECT_EQ(equipmentLightRadius({ { brokenLight } }), 0);
}

TEST(CombatAndSignals, QueuesMultipleAttackersAndRejectsFriendlyBump)
{
    rl::dungeon_map map;
    map.generateArena(10, 10);
    flecs::world world;

    auto player = world.entity()
        .set<location>({ { 3, 3 }, {} })
        .set<harmable>({ 50, 50 })
        .set<stats>({ "Hero", 20.0f, 10, 10, 10, 10, 10, 10, 0, 1.0f, "Human" })
        .set<allegiance>({ { { "Human", allegiance::reaction::friendly } } });
    auto ally = world.entity()
        .set<location>({ { 4, 3 }, {} })
        .set<harmable>({ 20, 20 })
        .set<stats>({ "Guard", 25.0f, 10, 10, 10, 10, 10, 10, 0, 1.0f, "Human" });
    auto mobA = world.entity()
        .set<location>({ { 2, 3 }, {} })
        .set<stats>({ "GoblinA", 2.0f, 8, 8, 8, 8, 8, 8, 0, 1.0f, "Goblin" });
    auto mobB = world.entity()
        .set<location>({ { 3, 2 }, {} })
        .set<stats>({ "GoblinB", 2.0f, 8, 8, 8, 8, 8, 8, 0, 1.0f, "Goblin" });

    rl::ability strike;
    strike.name = "Attack";
    strike.damage = "5";
    strike.dmg_type = rl::damage_type::physical;

    const std::vector<flecs::entity> entities{ player, ally, mobA, mobB };
    size_t turns = 0;

    // Bumping into a friendly actor must be blocked and not spend a turn.
    EXPECT_EQ(takePlayerTurn(map, player, { player_action::type::move, { 1, 0 } }, strike, entities, turns),
        action_result::blocked);
    EXPECT_EQ(turns, 0u);
    EXPECT_FALSE(ally.has<combat_intent>());

    // Two attackers hitting the same target in one turn must both be preserved,
    // including when invoked from inside a staged Flecs system during world.progress().
    struct step_intent { int x{ 0 }; int y{ 0 }; };
    world.system<const step_intent>("TestMovementSystem").each([&](flecs::entity entity, const step_intent& intent) {
        EXPECT_TRUE(tryMove(map, entity, { intent.x, intent.y }, strike, entities));
        entity.remove<step_intent>();
    });
    mobA.set<step_intent>({ 1, 0 });
    mobB.set<step_intent>({ 0, 1 });
    world.progress();

    ASSERT_TRUE(player.has<combat_intent>());
    ASSERT_EQ(player.get<combat_intent>().attacks.size(), 2u);
    EXPECT_EQ(player.get<combat_intent>().attacks[0].attacker, mobA);
    EXPECT_EQ(player.get<combat_intent>().attacks[1].attacker, mobB);

    // SignalQueue must handle re-entrant connect() during process() safely.
    core::SignalQueue<int&> queue;
    int calls = 0;
    queue.connect([&](int& value) {
        ++calls;
        EXPECT_EQ(value, 42);
        queue.connect([&](int&) { ++calls; });
    });
    {
        int temp = 42;
        queue.emit(temp);
    }
    queue.process();
    EXPECT_EQ(calls, 1);
}
