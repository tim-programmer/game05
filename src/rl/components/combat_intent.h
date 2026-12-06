#pragma once

#include <vector>

#include <flecs.h>
#include "abilities.h"
#include "resolved_ability.h"

struct pending_attack
{
    flecs::entity attacker;
    const rl::ability* ability{ nullptr };
    resolved_ability result;
};

struct combat_intent
{
    std::vector<pending_attack> attacks;
};
