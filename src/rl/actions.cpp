#include "actions.h"

#include <algorithm>
#include <charconv>

#include "../dice.h"
#include "../rng.h"
#include "components/combat_intent.h"
#include "components/harmable.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

namespace rl {

static map_location effectiveLocation(const location& loc)
{
    return loc.move_queue.empty() ? loc.cur_loc : loc.move_queue.back();
}

void queueAttack(flecs::entity target, flecs::entity attacker, const ability& spell, int damage)
{
    auto stagedTarget = target.stage(attacker);
    const flecs::entity worldAttacker(attacker.view().world(), attacker.id());
    stagedTarget.ensure<combat_intent>().attacks.push_back({ worldAttacker, &spell, { damage } });
}

bool canPayAbilityCost(flecs::entity entity, const ability& spell)
{
    if (spell.base_cost <= 0)
        return true;
    switch (spell.cst_type) {
    case cost_type::none:
        return true;
    case cost_type::mana:
        if (const auto* pool = entity.try_get<mana>())
            return pool->cur_mana >= spell.base_cost;
        return false;
    case cost_type::stamina:
        if (const auto* pool = entity.try_get<stamina>())
            return pool->cur_stamina >= spell.base_cost;
        return false;
    case cost_type::health:
        if (const auto* pool = entity.try_get<harmable>())
            return pool->cur_hp > spell.base_cost;
        return false;
    }
    return false;
}

static void payAbilityCost(flecs::entity entity, const ability& spell)
{
    if (spell.base_cost <= 0)
        return;
    switch (spell.cst_type) {
    case cost_type::none:
        break;
    case cost_type::mana:
        if (auto* pool = entity.try_get_mut<mana>())
            pool->cur_mana -= spell.base_cost;
        break;
    case cost_type::stamina:
        if (auto* pool = entity.try_get_mut<stamina>())
            pool->cur_stamina -= spell.base_cost;
        break;
    case cost_type::health:
        if (auto* pool = entity.try_get_mut<harmable>())
            pool->cur_hp -= spell.base_cost;
        break;
    }
}

bool canTarget(const rl::dungeon_map& map, const rl::map_location& caster, const rl::map_location& target, int range)
{
    return map.isWithinRange(caster, target, range) && map.isWalkable(target)
        && map.isVisible(target) && map.visibleFrom(caster, target);
}

bool affectsTile(const rl::dungeon_map& map, const rl::map_location& target, const rl::map_location& tile, int radius)
{
    return map.isWithinRange(target, tile, radius) && map.isWalkable(tile)
        && map.visibleFrom(target, tile);
}

static bool isEnemy(flecs::entity a, flecs::entity b)
{
    if (!b.has<stats>())
        return false;
    if (const auto* group = a.try_get<allegiance>()) {
        const auto it = group->reactions.find(b.get<stats>().race);
        if (it != group->reactions.end())
            return it->second == allegiance::reaction::hostile;
    }
    return true;
}

bool tryMove(const dungeon_map& map, flecs::entity mover, const map_location& direction,
    const ability& attack, std::span<const flecs::entity> entities)
{
    auto* loc = mover.try_get_mut<location>();
    if (!loc)
        return false;
    const auto base = effectiveLocation(*loc);
    const map_location destination{ base.x + direction.x, base.y + direction.y };
    if (destination == base || !map.isWalkable(destination))
        return false;

    for (auto other : entities) {
        if (other == mover || !other.is_alive())
            continue;
        const auto* otherLoc = other.try_get<location>();
        if (!otherLoc)
            continue;
        if (effectiveLocation(*otherLoc) != destination)
            continue;
        if (!isEnemy(mover, other))
            return false;
        queueAttack(other, mover, attack, dice::roll(attack.damage));
        return true;
    }

    loc->move_queue.push_back(destination);
    return true;
}

action_result takePlayerTurn(const dungeon_map& map, flecs::entity player, const player_action& action,
    const ability& attack, std::span<const flecs::entity> entities, size_t& turns)
{
    switch (action.kind) {
    case player_action::type::move:
        if (!tryMove(map, player, action.tile, attack, entities))
            return action_result::blocked;
        break;
    case player_action::type::wait:
        break;
    case player_action::type::cast: {
        if (!action.spell)
            return action_result::invalid_target;
        const auto* playerLoc = player.try_get<location>();
        if (!playerLoc)
            return action_result::invalid_target;
        const auto& spell = *action.spell;
        if (!canTarget(map, effectiveLocation(*playerLoc), action.tile, spell.range))
            return action_result::invalid_target;
        if (!canPayAbilityCost(player, spell))
            return action_result::insufficient_resources;

        payAbilityCost(player, spell);
        const int damage = dice::roll(spell.damage);
        for (auto entity : entities) {
            if (!entity.is_alive() || !entity.has<harmable>())
                continue;
            const auto* target = entity.try_get<location>();
            if (target && affectsTile(map, action.tile, effectiveLocation(*target), spell.area_of_effect))
                queueAttack(entity, player, spell, damage);
        }
        break;
    }
    }

    ++turns;
    player.add<action_intent>();
    return action_result::spent_turn;
}

int equipmentLightRadius(const inventory& equipment)
{
    int radius = 0;
    for (const auto& item : equipment.item_list) {
        if (!item.equipped)
            continue;
        for (const auto& effect : item.equip_effects) {
            if (effect.type != rl::effect_type::light_source)
                continue;
            int value = 0;
            const char* begin = effect.value.data();
            const char* end = begin + effect.value.size();
            const auto [ptr, ec] = std::from_chars(begin, end, value);
            if (ec == std::errc{} && ptr == end)
                radius = std::max(radius, value);
        }
    }
    return radius;
}

health_change advanceHealingEffect(over_time_effect& effect, std::string_view targetName)
{
    if (effect.elapsed_turns >= effect.duration)
        return {};
    ++effect.elapsed_turns;
    if (effect.elapsed_turns % std::max(1, effect.period) != 0
        || (effect.chance < 1.0f && rng::rand() >= effect.chance))
        return {};

    const int amount = std::max(0, dice::roll(effect.value));
    return { fmt::format("{} healed for {} from {}", targetName, amount, effect.item_name), -amount };
}

}
