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
        } else if(et == "hearing_loss") {
            return effect_type::hearing_loss;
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

    effect ParseEffect(const nlohmann::json& j)
    {
        effect ef;
        for(auto& [key, value] : j.items()) {
            ef.type = EffectTypeFromString(key);

            if(value.is_string()) {
                ef.value = value.get<std::string>();
            } else if(value.is_number_integer()) {
                ef.value = std::to_string(value.get<int>());
            } else if(value.is_number_float()) {
                ef.value = std::to_string(value.get<float>());
            } else if(value.is_object()) {

                if(value.contains("value")) {
                    if(value["value"].is_string()) {
                        ef.value = value["value"].get<std::string>();
                    } else if(value["value"].is_number_integer()) {
                        ef.value = std::to_string(value["value"].get<int>());
                    } else if(value["value"].is_number_float()) {
                        ef.value = std::to_string(value["value"].get<float>());
                    }
                } else {
                    log_throw("boost_stat effect missing 'value' field.");
                }

                if(value.contains("damage_type") && value["damage_type"].is_string()) {
                    std::string dt = value["damage_type"].get<std::string>();
                    ef.dmg_type = DamageTypeFromString(dt);
                }

                if(ef.type == effect_type::boost_stat) {
                    if(value.contains("stat") && value["stat"].is_string()) {
                        std::string stat_str = value["stat"].get<std::string>();
                        ef.stat = StatFromString(stat_str);
                    } else {
                        log_throw("boost_stat effect missing 'stat' field or 'stat' is not a string.");
                    }
                }

                if(value.contains("duration") && value["duration"].is_number_integer()) {
                    ef.duration = value["duration"].get<int>();
                }
                if(value.contains("period") && value["period"].is_number_integer()) {
                    ef.period = value["period"].get<int>();
                }
                if(value.contains("chance") && value["chance"].is_number_float()) {
                    ef.chance = value["chance"].get<float>();
                }
            }
        }
        return ef;
    }
}