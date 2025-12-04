#pragma once

#include "tr/particles/particles.h"
#include "rl/abilities.h"
#include "rl/rl_map.h"

std::unique_ptr<tr::particles::particle_system> CreateSpellParticleSystem(
    float scale,
    const rl::ability* ability,
    const rl::map_location& target,
    const rl::map_location& caster
);
