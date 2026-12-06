#include "turn_systems.h"

#include <algorithm>
#include <cstdlib>

#include "../dice.h"
#include "components/actor.h"
#include "components/combat_intent.h"
#include "components/inventory.h"
#include "components/stats.h"

namespace rl {

static std::string_view nameOf(flecs::entity entity, std::string_view fallback)
{
    const auto* info = entity.try_get<stats>();
    return info ? std::string_view(info->name) : fallback;
}

void applyHealthChange(flecs::entity entity, harmable& target, int amount, const std::string& message, const turn_hooks& hooks)
{
    if (target.cur_hp <= 0)
        return;
    if (amount > 0 && target.invulnerable)
        return;

    target.cur_hp = std::min(target.max_hp, target.cur_hp - amount);
    if (hooks.log && !message.empty())
        hooks.log(message);
    if (target.cur_hp > 0)
        return;

    if (hooks.log)
        hooks.log(fmt::format("{} is killed.", nameOf(entity, "Entity")));
    if (hooks.died)
        hooks.died(entity);
    entity.destruct();
}

void applyStartingEquipment(flecs::entity entity, const turn_hooks& hooks)
{
    const auto equipment = entity.get<inventory>();
    for (const auto& item : equipment.item_list) {
        if (!item.equipped)
            continue;
        for (const auto& effect : item.equip_effects) {
            if (effect.type == effect_type::heal_over_time) {
                entity.set<over_time_effect>({ effect.value, effect.duration, effect.period, effect.chance, item.name });
            } else if (effect.type == effect_type::damage || effect.type == effect_type::restore_health) {
                const int roll = std::max(0, dice::roll(effect.value));
                const bool healing = effect.type == effect_type::restore_health;
                applyHealthChange(entity, entity.get_mut<harmable>(), healing ? -roll : roll,
                    fmt::format("{} {} {} from equipping {}", nameOf(entity, "Entity"),
                        healing ? "healed for" : "took", roll, item.name), hooks);
            }
            if (!entity.is_alive())
                return;
        }
    }
}

void updateVisibility(dungeon_map& map, flecs::entity player)
{
    const auto& tile = player.get<location>().cur_loc;
    const auto& sight = player.get<perceptive>();
    const int lightRadius = equipmentLightRadius(player.get<inventory>());
    map.computeVisibility(tile.x, tile.y, std::max(sight.sight_radius, lightRadius),
        std::max(sight.max_sight_radius, lightRadius));
}

static std::string attackVerb(const ability& attack)
{
    switch (attack.dmg_type) {
    case damage_type::none:
        return {};
    case damage_type::physical:
        return "hits";
    case damage_type::arcane:
    case damage_type::fire:
    case damage_type::ice:
    case damage_type::lightning:
        return fmt::format("casts {}", attack.name);
    case damage_type::poison:
        return "poisons";
    case damage_type::healing:
        return "heals";
    case damage_type::slashing:
        return "slashes";
    case damage_type::piercing:
        return "pierces";
    case damage_type::blunt:
        return "bludgeons";
    }
    return {};
}

// The killer takes the fallen actor's experience, and its coins if it has a purse.
static void awardLoot(flecs::entity winner, flecs::entity fallen, const turn_hooks& hooks)
{
    const auto* loot = fallen.try_get<lootable>();
    auto* winnerStats = winner.try_get_mut<stats>();
    if (!loot || !winnerStats)
        return;
    winnerStats->experience += static_cast<int>(loot->experience);
    auto* wallet = winner.try_get_mut<purse>();
    if (wallet)
        wallet->copper += loot->amount;
    if (!hooks.log)
        return;
    if (wallet)
        hooks.log(fmt::format("{} gains {} experience and {} copper.", winnerStats->name, loot->experience, loot->amount));
    else
        hooks.log(fmt::format("{} gains {} experience.", winnerStats->name, loot->experience));
}

static void resolveCombat(flecs::entity target, harmable& health, const combat_intent& intent, const turn_hooks& hooks)
{
    for (const auto& attack : intent.attacks) {
        if (!target.is_alive() || health.cur_hp <= 0)
            break;
        if (!attack.attacker.is_alive() || !attack.ability)
            continue;

        const auto verb = attackVerb(*attack.ability);
        if (verb.empty()) {
            spdlog::warn("Ability '{}' has no damage type; skipping attack.", attack.ability->name);
            continue;
        }

        const bool healing = attack.ability->dmg_type == damage_type::healing;
        const int amount = healing ? -attack.result.damage : attack.result.damage;
        if (amount > 0 && !health.invulnerable && hooks.hurt)
            hooks.hurt(target);

        applyHealthChange(target, health, amount, fmt::format("{} {} on {} for {} {}.",
            nameOf(attack.attacker, "Attacker"), verb, nameOf(target, "Target"), attack.result.damage,
            healing ? "healing" : "damage"), hooks);
        // destruct() is deferred inside a system, so the fallen entity and its components are still readable.
        if (health.cur_hp <= 0)
            awardLoot(attack.attacker, target, hooks);
    }

    if (target.is_alive())
        target.remove<combat_intent>();
}

static bool isDown(flecs::entity entity)
{
    if (!entity.is_alive())
        return true;
    const auto* health = entity.try_get<harmable>();
    return health && health->cur_hp <= 0;
}

void registerTurnSystems(flecs::world& world, dungeon_map& map, flecs::entity player, const ability& attack,
    const std::vector<flecs::entity>& entities, turn_hooks hooks)
{
    // Systems look these up on other entities. Flecs can't register a component type
    // in the middle of an update, so register them now in case no entity has one yet.
    world.component<stats>();
    world.component<harmable>();
    world.component<lootable>();
    world.component<purse>();

    world.system<harmable, combat_intent>("CombatSystem").kind(flecs::OnUpdate).each(
        [hooks](flecs::entity entity, harmable& health, combat_intent& intent) {
            resolveCombat(entity, health, intent, hooks);
        });

    world.system<over_time_effect, harmable>("ApplyOverTimeEffect").with<action_intent>().kind(flecs::OnUpdate).each(
        [hooks](flecs::entity entity, over_time_effect& effect, harmable& health) {
            const auto change = advanceHealingEffect(effect, nameOf(entity, "Unknown"));
            if (effect.elapsed_turns >= effect.duration)
                entity.remove<over_time_effect>();
            if (change.value)
                applyHealthChange(entity, health, change.value, change.msg, hooks);
        });

    world.system<>("PlayerTookAction").with<action_intent>().with<player_controlled>().kind(flecs::OnUpdate).each(
        [&map, &entities, hooks](flecs::entity actingPlayer) {
            if (!isDown(actingPlayer)) {
                for (auto actor : entities) {
                    if (!isDown(actor) && actor.has<ai_controlled>())
                        actor.stage(actingPlayer).add<action_intent>();
                }
                updateVisibility(map, actingPlayer);
            }
            if (hooks.playerActed)
                hooks.playerActed();
            actingPlayer.remove<action_intent>();
        });

    world.system<const perceptive>("ActionSystem").with<action_intent>().with<ai_controlled>().kind(flecs::OnUpdate).each(
        [&map, player](flecs::entity entity, const perceptive& senses) {
            entity.remove<action_intent>();
            if (isDown(player))
                return;
            const auto from = effectiveLocation(entity.get<location>());
            const auto to = effectiveLocation(player.get<location>());
            if (!map.isWithinRange(from, to, senses.sight_radius) || !map.visibleFrom(from, to))
                return;
            // Step along the longer axis first, falling back to the other one; no diagonals.
            const int sx = (to.x > from.x) - (to.x < from.x);
            const int sy = (to.y > from.y) - (to.y < from.y);
            if (std::abs(to.x - from.x) > std::abs(to.y - from.y))
                entity.set<direction_intent>({ sx, 0, 0, sy });
            else
                entity.set<direction_intent>({ 0, sy, sx, 0 });
        });

    world.system<location, const direction_intent>("MovementSystem").kind(flecs::OnUpdate).each(
        [&map, &attack, &entities](flecs::entity entity, location&, const direction_intent& intent) {
            if (!tryMove(map, entity, { intent.x, intent.y }, attack, entities) && (intent.alt_x || intent.alt_y))
                tryMove(map, entity, { intent.alt_x, intent.alt_y }, attack, entities);
            entity.remove<direction_intent>();
        });
}

}
