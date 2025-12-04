#include "damage_type.h"

namespace rl {

damage_type DamageTypeFromString(std::string_view dt_str)
    {
        if(dt_str == "physical") {
            return damage_type::physical;
        } else if(dt_str == "arcane") {
            return damage_type::arcane;
        } else if(dt_str == "fire") {
            return damage_type::fire;
        } else if(dt_str == "ice") {
            return damage_type::ice;
        } else if(dt_str == "lightning") {
            return damage_type::lightning;
        } else if(dt_str == "poison") {
            return damage_type::poison;
        } else if(dt_str == "healing") {
            return damage_type::healing;
        } else if(dt_str == "slashing") {
            return damage_type::slashing;
        } else if(dt_str == "piercing") {
            return damage_type::piercing;
        } else if(dt_str == "blunt") {
            return damage_type::blunt;
        } else {
            log_throw("Unknown damage_type string: '{}'", dt_str);
        }
    }

} // namespace rl