#include "items.h"

namespace rl {

    effect_type EffectTypeFromString(std::string_view et)
    {
        if(et == "damage") {
            return effect_type::damage;
        } else if(et == "restore_health") {
            return effect_type::restore_health;
        } else if(et == "heal_over_time") {
            return effect_type::heal_over_time;
        } else if(et == "restore_mana") {
            return effect_type::restore_mana;
        } else if(et == "mana_over_time") {
            return effect_type::mana_over_time;
        } else if(et == "restore_stamina") {
            return effect_type::restore_stamina;
        } else if(et == "stamina_over_time") {
            return effect_type::stamina_over_time;
        } else if(et == "boost_health") {
            return effect_type::boost_health;
        } else if(et == "boost_mana") {
            return effect_type::boost_mana;
        } else if(et == "boost_stamina") {
            return effect_type::boost_stamina;
        } else if(et == "boost_stat") {
            return effect_type::boost_stat;
        } else if(et == "poison") {
            return effect_type::poison;
        } else if(et == "slow") {
            return effect_type::slow;
        } else if(et == "haste") {
            return effect_type::haste;
        } else if(et == "burn") {
            return effect_type::burn;
        } else if(et == "bleed") {
            return effect_type::bleed;
        } else if(et == "blindness") {
            return effect_type::blindness;
        } else if(et == "stun") {
            return effect_type::stun;
        } else if(et == "hearing") {
            return effect_type::hearing;
        } else if(et == "vision") {
            return effect_type::vision;
        } else if(et == "light_source") {
            return effect_type::light_source;
        } else if(et == "invisibility") {
            return effect_type::invisibility;
        } else {
            log_throw("Unknown effect_type string: '{}'", et);
        }
    }

    boostable_stats StatFromString(std::string_view stat_str)
    {
        if(stat_str == "strength") {
            return boostable_stats::strength;
        } else if(stat_str == "dexterity") {
            return boostable_stats::dexterity;
        } else if(stat_str == "constitution") {
            return boostable_stats::constitution;
        } else if(stat_str == "intelligence") {
            return boostable_stats::intelligence;
        } else if(stat_str == "wisdom") {
            return boostable_stats::wisdom;
        } else if(stat_str == "charisma") {
            return boostable_stats::charisma;
        } else {
            log_throw("Unknown boostable_stats string: '{}'", stat_str);
        }
    }

    std::vector<effect> ParseEffects(const nlohmann::json& j)
    {
        if (!j.is_object() || j.empty())
            log_throw("Effect definition must be a non-empty JSON object.");

        std::vector<effect> effects;
        effects.reserve(j.size());

        for (const auto& [key, value] : j.items()) {
            effect ef;
            ef.type = EffectTypeFromString(key);

            if (value.is_string()) {
                ef.value = value.get<std::string>();
            } else if (value.is_number_integer()) {
                ef.value = std::to_string(value.get<int>());
            } else if (value.is_number_float()) {
                ef.value = std::to_string(value.get<float>());
            } else if (value.is_object()) {
                if (value.contains("value")) {
                    if (value["value"].is_string())
                        ef.value = value["value"].get<std::string>();
                    else if (value["value"].is_number_integer())
                        ef.value = std::to_string(value["value"].get<int>());
                    else if (value["value"].is_number_float())
                        ef.value = std::to_string(value["value"].get<float>());
                    else
                        log_throw("effect '{}' has invalid 'value' type.", key);
                } else {
                    log_throw("effect '{}' missing 'value' field.", key);
                }

                if (value.contains("damage_type") && value["damage_type"].is_string())
                    ef.dmg_type = DamageTypeFromString(value["damage_type"].get<std::string>());

                if (ef.type == effect_type::boost_stat) {
                    if (value.contains("stat") && value["stat"].is_string())
                        ef.stat = StatFromString(value["stat"].get<std::string>());
                    else
                        log_throw("boost_stat effect missing 'stat' field or 'stat' is not a string.");
                }

                if (value.contains("duration") && value["duration"].is_number_integer())
                    ef.duration = value["duration"].get<int>();
                if (value.contains("period") && value["period"].is_number_integer())
                    ef.period = value["period"].get<int>();
                if (value.contains("chance") && value["chance"].is_number())
                    ef.chance = value["chance"].get<float>();
            } else {
                log_throw("effect '{}' has unsupported value type.", key);
            }

            effects.emplace_back(std::move(ef));
        }

        return effects;
    }

    effect ParseEffect(const nlohmann::json& j)
    {
        auto effects = ParseEffects(j);
        if (effects.size() != 1)
            log_throw("ParseEffect expected a single effect entry, got {}.", effects.size());
        return std::move(effects.front());
    }
}