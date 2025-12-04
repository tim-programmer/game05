#pragma once

#include <string_view>

namespace dice {
    /// Roll a number of dice with a given number of sides.
    /// \param num_dice The number of dice to roll.
    /// \param num_sides The number of sides on each die.
    /// \return The total result of the dice rolls.
    int roll(int num_dice, int num_sides);

    /// @brief Roll dice using standard dice notation, e.g. "2d6+1"
    /// @param dice_str The dice notation string.
    /// @return The total result of the dice rolls.
    int roll(std::string_view dice_str);
}
