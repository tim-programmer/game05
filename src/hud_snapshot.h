#pragma once

#include <cstdint>

#include "components/harmable.h"
#include "components/mana.h"
#include "components/stamina.h"
#include "components/stats.h"

struct HudSnapshot {
    stats attributes;
    harmable health;
    mana magic;
    stamina energy;
    uint64_t copper { 0 };
};
