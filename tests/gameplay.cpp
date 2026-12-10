#include <gtest/gtest.h>

#include <algorithm>

#include "actions.h"
#include "components/actor.h"
#include "components/combat_intent.h"
#include "components/harmable.h"
#include "components/mana.h"
#include "components/stats.h"
#include "dice.h"
#include "prefabs.h"
#include "turn_systems.h"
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

TEST(Visibility, EdgeOfSightIsNeverDarkerThanFog)
{
    rl::dungeon_map map;
    map.generateArena(16, 16);
    map.computeVisibility(4, 5, 2, 4);
    ASSERT_TRUE(map.isVisible({ 8, 5 }));
    EXPECT_FLOAT_EQ(map.visibility(8, 5), rl::dungeon_map::fog_visibility);
    EXPECT_GT(map.visibility(7, 5), rl::dungeon_map::fog_visibility);
    EXPECT_FLOAT_EQ(map.visibility(4, 5), 1.0f);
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
        .set<stats>({ .name = "Hero", .race = "Human" })
        .set<allegiance>({ { { "Human", allegiance::reaction::friendly } } });
    auto ally = world.entity()
        .set<location>({ { 4, 3 }, {} })
        .set<harmable>({ 20, 20 })
        .set<stats>({ .name = "Guard", .race = "Human" });
    auto mobA = world.entity()
        .set<location>({ { 2, 3 }, {} })
        .set<stats>({ .name = "GoblinA", .race = "Goblin" });
    auto mobB = world.entity()
        .set<location>({ { 3, 2 }, {} })
        .set<stats>({ .name = "GoblinB", .race = "Goblin" });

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

namespace {

flecs::entity makeActor(flecs::world& world, const char* name, const char* race, map_location at, int hp, int sight)
{
    return world.entity()
        .set<location>({ at, {} })
        .set<harmable>({ hp, hp })
        .set<perceptive>({ .sight_radius = sight, .max_sight_radius = sight + 2, .hearing_radius = 3 })
        .set<inventory>({})
        .set<stats>({ .name = name, .race = race });
}

ability meleeAttack()
{
    ability strike;
    strike.name = "Attack";
    strike.damage = "5";
    strike.dmg_type = damage_type::physical;
    return strike;
}

void runFrames(flecs::world& world, int frames)
{
    for (int frame = 0; frame < frames; ++frame)
        world.progress();
}

}

TEST(Turns, FullTurnResolvesCombatThenWakesAndMovesTheAi)
{
    dungeon_map map;
    map.generateArena(10, 10);
    flecs::world world;
    const auto strike = meleeAttack();

    auto player = makeActor(world, "Hero", "Human", { 3, 3 }, 50, 2).add<player_controlled>();
    auto adjacent = makeActor(world, "GoblinA", "Goblin", { 4, 3 }, 5, 3).add<ai_controlled>();
    auto chaser = makeActor(world, "GoblinB", "Goblin", { 6, 3 }, 10, 3).add<ai_controlled>();
    auto faraway = makeActor(world, "GoblinC", "Goblin", { 9, 9 }, 10, 3).add<ai_controlled>();
    const std::vector<flecs::entity> entities{ player, adjacent, chaser, faraway };

    std::vector<std::string> log;
    std::vector<std::string> died;
    int playerActed = 0;
    turn_hooks hooks;
    hooks.log = [&](const std::string& message) { log.push_back(message); };
    hooks.died = [&](flecs::entity entity) { died.push_back(entity.get<stats>().name); };
    hooks.playerActed = [&] { ++playerActed; };
    registerTurnSystems(world, map, player, strike, entities, hooks);

    size_t turns = 0;
    ASSERT_EQ(takePlayerTurn(map, player, { player_action::type::move, { 1, 0 } }, strike, entities, turns),
        action_result::spent_turn);
    runFrames(world, 3);

    // Combat resolves first, so the struck goblin dies before it can act.
    EXPECT_FALSE(adjacent.is_alive());
    EXPECT_EQ(died, std::vector<std::string>{ "GoblinA" });
    EXPECT_NE(std::find(log.begin(), log.end(), "Hero hits on GoblinA for 5 damage."), log.end());
    EXPECT_NE(std::find(log.begin(), log.end(), "GoblinA is killed."), log.end());

    // The player's action is consumed once and visibility follows the player.
    EXPECT_EQ(playerActed, 1);
    EXPECT_FALSE(player.has<action_intent>());
    EXPECT_TRUE(map.isVisible({ 3, 3 }));

    // A goblin in sight steps towards the player; one out of sight stays put.
    ASSERT_EQ(chaser.get<location>().move_queue.size(), 1u);
    EXPECT_EQ(chaser.get<location>().move_queue.back(), (map_location{ 5, 3 }));
    EXPECT_FALSE(chaser.has<action_intent>());
    EXPECT_TRUE(faraway.get<location>().move_queue.empty());
    EXPECT_FALSE(player.has<combat_intent>());
}

namespace {

void setTile(dungeon_map& map, int x, int y, tile_type type)
{
    auto& tiles = const_cast<std::vector<int>&>(map.getMapData());
    tiles[static_cast<size_t>(x + y * map.getWidth())] = static_cast<int>(type);
}

// A player at (3, 3) and one goblin, with the systems registered and the player's turn spent.
struct ai_fixture {
    dungeon_map map;
    flecs::world world;
    ability strike = meleeAttack();
    flecs::entity player;
    flecs::entity goblin;
    std::vector<flecs::entity> entities;
    std::vector<std::string> log;

    explicit ai_fixture(map_location goblinAt, std::initializer_list<map_location> walls = {})
    {
        map.generateArena(10, 10);
        for (const auto& wall : walls)
            setTile(map, static_cast<int>(wall.x), static_cast<int>(wall.y), tile_type::wall);
        player = makeActor(world, "Hero", "Human", { 3, 3 }, 50, 2).add<player_controlled>();
        goblin = makeActor(world, "GoblinA", "Goblin", goblinAt, 10, 4).add<ai_controlled>();
        entities = { player, goblin };
        turn_hooks hooks;
        hooks.log = [this](const std::string& message) { log.push_back(message); };
        registerTurnSystems(world, map, player, strike, entities, hooks);
    }

    void playerWaits(int frames = 5)
    {
        size_t turns = 0;
        takePlayerTurn(map, player, { player_action::type::wait }, strike, entities, turns);
        runFrames(world, frames);
    }

    const std::deque<map_location>& goblinMoves() const { return goblin.get<location>().move_queue; }
};

}

TEST(MobAi, ChasesAroundAWallUsingTheOtherAxis)
{
    // The diagonal line of sight (5,5) -> (4,4) -> (3,3) is clear, but the first step (up) is a wall.
    ai_fixture fixture({ 5, 5 }, { { 5, 4 } });
    fixture.playerWaits();
    ASSERT_EQ(fixture.goblinMoves().size(), 1u);
    EXPECT_EQ(fixture.goblinMoves().back(), (map_location { 4, 5 }));
}

TEST(MobAi, StaysPutWhenBothStepsAreBlocked)
{
    // No progress: the goblin sees the player but walls block both steps towards it.
    ai_fixture fixture({ 5, 5 }, { { 5, 4 }, { 4, 5 } });
    fixture.playerWaits();
    EXPECT_TRUE(fixture.goblinMoves().empty());
    EXPECT_FALSE(fixture.goblin.has<direction_intent>());
    EXPECT_FALSE(fixture.goblin.has<action_intent>());
}

TEST(MobAi, DoesNotChaseWithoutLineOfSightOrOutOfRange)
{
    // Within sight radius and with a free first step, but a wall blocks the line of sight.
    ai_fixture behindWall({ 7, 3 }, { { 5, 3 } });
    behindWall.playerWaits();
    EXPECT_TRUE(behindWall.goblinMoves().empty());

    // Clear line, but beyond the sight radius of 4.
    ai_fixture tooFar({ 8, 3 });
    tooFar.playerWaits();
    EXPECT_TRUE(tooFar.goblinMoves().empty());

    // Clear line at exactly the sight radius: the goblin chases.
    ai_fixture atEdge({ 7, 3 });
    atEdge.playerWaits();
    ASSERT_EQ(atEdge.goblinMoves().size(), 1u);
    EXPECT_EQ(atEdge.goblinMoves().back(), (map_location { 6, 3 }));
}

TEST(MobAi, AdjacentGoblinAttacksThePlayer)
{
    ai_fixture fixture({ 4, 3 });
    fixture.playerWaits();
    EXPECT_TRUE(fixture.goblinMoves().empty());
    EXPECT_EQ(fixture.player.get<harmable>().cur_hp, 45);
    EXPECT_NE(std::find(fixture.log.begin(), fixture.log.end(), "GoblinA hits on Hero for 5 damage."), fixture.log.end());
}

TEST(MobAi, DownedPlayerDoesNotWakeOrDrawTheAi)
{
    ai_fixture fixture({ 5, 3 });
    fixture.player.set<harmable>({ 0, 50 });

    // The downed player's turn leaves the goblin idle.
    fixture.playerWaits(1);
    EXPECT_FALSE(fixture.goblin.has<action_intent>());

    // A goblin that is already awake doesn't step towards a downed player either.
    fixture.goblin.add<action_intent>();
    runFrames(fixture.world, 3);
    EXPECT_FALSE(fixture.goblin.has<direction_intent>());
    EXPECT_TRUE(fixture.goblinMoves().empty());
}

TEST(Prefabs, LoadsMobTagsAndSpawnsIndependentInstances)
{
    const auto data = nlohmann::json::parse(R"({
        "items": { "Club": { "type": "weapon" } },
        "mobs": {
            "Goblin": { "tags": {
                "harmable": "2d1+1",
                "mana": 4,
                "stats": { "strength": 12, "race": "Goblin" },
                "perceptive": { "sight_range": 4 },
                "inventory": [ { "item": "Club", "equipped": true } ],
                "friendly": [ "Goblin" ],
                "lootable": { "type": "silver", "quantity": 3, "experience": "5" }
            } }
        }
    })");
    items catalog;
    catalog.load(data);
    flecs::world world;
    const auto prefabs = loadMobPrefabs(world, data["mobs"], catalog);

    auto goblin = spawnFromPrefab(world, prefabs, "Goblin");
    EXPECT_EQ(goblin.get<harmable>().cur_hp, 3);
    EXPECT_EQ(goblin.get<mana>().max_mana, 4);
    EXPECT_EQ(goblin.get<stats>().str, 12);
    EXPECT_EQ(goblin.get<stats>().race, "Goblin");
    EXPECT_EQ(goblin.get<perceptive>().sight_radius, 4);
    EXPECT_TRUE(goblin.has<ai_controlled>());
    ASSERT_EQ(goblin.get<inventory>().item_list.size(), 1u);
    EXPECT_TRUE(goblin.get<inventory>().item_list.front().equipped);
    EXPECT_EQ(goblin.get<lootable>().amount, 30u);
    EXPECT_EQ(goblin.get<lootable>().experience, 5u);
    EXPECT_EQ(goblin.get<allegiance>().reactions.at("Goblin"), allegiance::reaction::friendly);

    // Damage to one instance must not leak into the prefab or other instances.
    auto second = spawnFromPrefab(world, prefabs, "Goblin");
    goblin.get_mut<harmable>().cur_hp = 1;
    EXPECT_EQ(second.get<harmable>().cur_hp, 3);

    EXPECT_THROW(spawnFromPrefab(world, prefabs, "Dragon"), std::runtime_error);
}

TEST(Spawning, FindsAFreeTileAndGivesUpWhenNoneIsLeft)
{
    // Only (1, 1) and (2, 1) are floor.
    dungeon_map map;
    map.generateArena(4, 4);
    auto& tiles = const_cast<std::vector<int>&>(map.getMapData());
    std::fill(tiles.begin(), tiles.end(), static_cast<int>(tile_type::wall));
    setTile(map, 1, 1, tile_type::floor);
    setTile(map, 2, 1, tile_type::floor);
    flecs::world world;
    auto first = world.entity().set<location>({ { 1, 1 }, {} });

    const auto free = findFreeSpawn(map, std::vector<flecs::entity> { first });
    ASSERT_TRUE(free.has_value());
    EXPECT_EQ(*free, (map_location { 2, 1 }));

    // No progress possible: every floor tile is taken, so it gives up after its attempts.
    auto second = world.entity().set<location>({ { 2, 1 }, {} });
    EXPECT_FALSE(findFreeSpawn(map, std::vector<flecs::entity> { first, second }, 32).has_value());

    // A dead occupant no longer blocks its tile.
    second.destruct();
    EXPECT_TRUE(findFreeSpawn(map, std::vector<flecs::entity> { first, second }).has_value());
}

TEST(Prefabs, PlayerIsBuiltFromConfigTags)
{
    const auto data = nlohmann::json::parse(R"({
        "items": { "Torch": { "type": "light", "equip_effects": [{ "light_source": 4 }] } },
        "tags": {
            "harmable": 50,
            "mana": 100,
            "inventory": [{ "item": "Torch", "equipped": true }],
            "stats": { "age": 18, "strength": 11, "movement_speed": 5.0, "race": "Human" },
            "perceptive": { "sight_range": 2, "max_sight_radius": 5 }
        }
    })");
    items catalog;
    catalog.load(data);
    flecs::world world;
    auto player = world.entity();
    applyActorTags(player, "Aricel", data["tags"], catalog);

    EXPECT_EQ(player.get<harmable>().max_hp, 50);
    EXPECT_EQ(player.get<mana>().cur_mana, 100);
    EXPECT_EQ(player.get<stats>().name, "Aricel");
    EXPECT_FLOAT_EQ(player.get<stats>().age, 18.0f);
    EXPECT_EQ(player.get<stats>().str, 11);
    EXPECT_EQ(player.get<perceptive>().sight_radius, 2);
    EXPECT_FALSE(player.has<ai_controlled>());
    EXPECT_EQ(equipmentLightRadius(player.get<inventory>()), 4);
}

namespace {

// The player at (3, 3) attacks a goblin at (4, 3) once and the turn resolves.
struct loot_fixture {
    dungeon_map map;
    flecs::world world;
    ability strike = meleeAttack();
    flecs::entity player;
    flecs::entity goblin;
    std::vector<flecs::entity> entities;
    std::vector<std::string> log;

    loot_fixture(int goblinHp, bool goblinHasLoot, bool playerHasPurse)
    {
        map.generateArena(10, 10);
        player = makeActor(world, "Hero", "Human", { 3, 3 }, 50, 2).add<player_controlled>();
        if (playerHasPurse)
            player.set<purse>({ .copper = 4 });
        goblin = makeActor(world, "GoblinA", "Goblin", { 4, 3 }, goblinHp, 3).add<ai_controlled>();
        if (goblinHasLoot)
            goblin.set<lootable>({ .amount = 30, .experience = 12 });
        entities = { player, goblin };
        turn_hooks hooks;
        hooks.log = [this](const std::string& message) { log.push_back(message); };
        registerTurnSystems(world, map, player, strike, entities, hooks);

        size_t turns = 0;
        takePlayerTurn(map, player, { player_action::type::move, { 1, 0 } }, strike, entities, turns);
        runFrames(world, 3);
    }

    bool logged(const std::string& line) const { return std::find(log.begin(), log.end(), line) != log.end(); }
};

}

TEST(Loot, KillerTakesExperienceAndCopper)
{
    loot_fixture fixture(5, true, true);
    EXPECT_FALSE(fixture.goblin.is_alive());
    EXPECT_EQ(fixture.player.get<stats>().experience, 12);
    EXPECT_EQ(fixture.player.get<purse>().copper, 34u);
    EXPECT_TRUE(fixture.logged("Hero gains 12 experience and 30 copper."));
}

TEST(Loot, KillerWithoutAPurseOnlyGainsExperience)
{
    loot_fixture fixture(5, true, false);
    EXPECT_EQ(fixture.player.get<stats>().experience, 12);
    EXPECT_FALSE(fixture.player.has<purse>());
    EXPECT_TRUE(fixture.logged("Hero gains 12 experience."));
}

TEST(Loot, NothingForASurvivorOrAMobWithoutLoot)
{
    loot_fixture survivor(10, true, true);
    EXPECT_TRUE(survivor.goblin.is_alive());
    EXPECT_EQ(survivor.player.get<stats>().experience, 0);
    EXPECT_EQ(survivor.player.get<purse>().copper, 4u);

    loot_fixture noLoot(5, false, true);
    EXPECT_FALSE(noLoot.goblin.is_alive());
    EXPECT_EQ(noLoot.player.get<stats>().experience, 0);
    EXPECT_EQ(noLoot.player.get<purse>().copper, 4u);
}
