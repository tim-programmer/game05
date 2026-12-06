#pragma once

#include <string>

struct stats
{
    std::string name;
    float age{ 0.0f };
    int str{ 0 };
    int dex{ 0 };
    int con{ 0 };
    int intel{ 0 };
    int wis{ 0 };
    int cha{ 0 };
    int experience{ 0 };
    float movement_speed{ 1.0f };
    std::string race;
};

struct derived_stats
{
    float physical_critical_strike_chance{ 0.0f };
    float physical_critical_strike_damage{ 0.0f };
    float physical_damage_modifier{ 0.0f };
    float physical_evasion{ 0.0f };
    float magical_critical_strike_chance{ 0.0f };
    float magical_critical_strike_damage{ 0.0f };
    float magical_damage_modifier{ 0.0f };
    float magical_evasion{ 0.0f };
};

derived_stats compute_derived_stats(const stats& base_stats);
