#include <algorithm>
#include <charconv>
#include <string>

#include "dice.h"
#include "rng.h"

namespace {

bool parseSignedInt(std::string_view text, int& out)
{
    if (text.empty())
        return false;
    bool positiveSign = false;
    if (text.front() == '+') {
        text.remove_prefix(1);
        positiveSign = true;
    }
    if (text.empty() || (positiveSign && text.front() == '-'))
        return false;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, out);
    return ec == std::errc{} && ptr == end;
}

}

namespace dice {
    int roll(int num_dice, int num_sides)
    {
        if (num_dice <= 0 || num_sides <= 0)
            return 0;

        int total = 0;
        for (int i = 0; i < num_dice; ++i)
            total += static_cast<int>(rng::randomize(1, num_sides));
        return total;
    }

    int roll(std::string_view dice_str)
    {
        if (dice_str.empty())
            return 0;

        int num_dice = 1;
        int num_sides = 6;
        int modifier = 0;

        const size_t d_pos = dice_str.find('d');
        if (d_pos != std::string_view::npos) {
            if (d_pos > 0 && !parseSignedInt(dice_str.substr(0, d_pos), num_dice))
                return 0;
            const size_t plus_pos = dice_str.find('+', d_pos);
            const size_t minus_pos = dice_str.find('-', d_pos);
            const size_t mod_pos = std::min(plus_pos, minus_pos);
            if (mod_pos == std::string_view::npos) {
                if (!parseSignedInt(dice_str.substr(d_pos + 1), num_sides))
                    return 0;
            } else {
                if (!parseSignedInt(dice_str.substr(d_pos + 1, mod_pos - d_pos - 1), num_sides))
                    return 0;
                if (!parseSignedInt(dice_str.substr(mod_pos), modifier))
                    return 0;
            }
        } else {
            int flat = 0;
            return parseSignedInt(dice_str, flat) ? flat : 0;
        }

        return roll(num_dice, num_sides) + modifier;
    }
}
