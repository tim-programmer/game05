#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

/// UI to game: use the ability bound to a hotbar slot.
struct UseAbility {
    std::string name;
};

/// Game to UI: the player died and the run is over.
struct GameOver {
    size_t turns { 0 };
    int experience { 0 };
    uint64_t copper { 0 };
};

/// UI to game: start a new run after a game over.
struct RestartRun { };
