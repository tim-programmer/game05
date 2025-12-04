#include <string>

#include "dice.h"
#include "rng.h"

namespace dice {
    int roll(int num_dice, int num_sides) {
        if(num_dice <= 0 || num_sides <= 0) {
            return 0;
        }

        int total = 0;
        for(int i = 0; i < num_dice; ++i) {
            total += rng::randomize(1, num_sides);
        }
        return total;
    }

    int roll(std::string_view dice_str) {
        // See https://github.com/NunoCastanho/d7 for an example of how crazy this can get.
        // This is a very simple implementation that only handles "XdY+Z" format.

        // Simple parser for dice notation "XdY+Z" where:
        // X = number of dice
        // Y = number of sides
        // Z = modifier (optional)
        
        int num_dice = 1;
        int num_sides = 6;
        int modifier = 0;

        size_t d_pos = dice_str.find('d');
        if(d_pos != std::string_view::npos) {
            if(d_pos > 0) {
                num_dice = std::stoi(std::string(dice_str.substr(0, d_pos)));
            }
            size_t plus_pos = dice_str.find('+', d_pos);
            size_t minus_pos = dice_str.find('-', d_pos);
            size_t mod_pos = std::min(plus_pos, minus_pos);
            if(mod_pos == std::string_view::npos) {
                num_sides = std::stoi(std::string(dice_str.substr(d_pos + 1)));
            } else {
                num_sides = std::stoi(std::string(dice_str.substr(d_pos + 1, mod_pos - d_pos - 1)));
                modifier = std::stoi(std::string(dice_str.substr(mod_pos)));
            }
        } else {
            // No 'd' found, treat as a flat modifier.
            modifier = std::stoi(std::string(dice_str));
        }

        return roll(num_dice, num_sides) + modifier;
    }
}
