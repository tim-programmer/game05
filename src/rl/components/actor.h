#pragma once

#include <cstdint>

/// Player tag component.
struct player_controlled { };

/// AI controlled tag component.
struct ai_controlled { };

/// Direction an AI actor wants to step this turn.
struct direction_intent {
    int x;
    int y;
};

struct perceptive {
    int sight_radius;
    int max_sight_radius;
    int hearing_radius;
};

struct lootable {
    uint64_t amount;
    uint32_t experience;
};
