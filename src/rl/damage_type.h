#pragma once

#include <string_view>

#include "core_util.h"

namespace rl {

    enum class damage_type {
        none,
        physical,
        arcane,
        fire,
        ice,
        lightning,
        poison,
        healing,
        slashing,
        piercing,
        blunt,
        // Add more as needed.
    };

    damage_type DamageTypeFromString(std::string_view dt_str);

} // namespace rl