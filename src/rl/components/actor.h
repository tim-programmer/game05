#pragma once

#include <cstdint>

/// Player tag component.
struct player_controlled { };

/// AI controlled tag component.
struct ai_controlled { };

/// Where an AI actor wants to step this turn. The alternate step is tried when
/// the first is blocked; a zero step means none.
struct direction_intent {
    int x;
    int y;
    int alt_x { 0 };
    int alt_y { 0 };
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

/// Coins an actor carries, in copper.
struct purse {
    uint64_t copper { 0 };
};
