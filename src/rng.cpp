#include <random>

#include "rng.h"

namespace rng {

static std::mt19937& get_random_engine()
{
    static std::mt19937 mt{ std::random_device{}() };
    return mt;
}

int roll_dice(std::string_view expression)
{
    (void) expression; // Unused parameter
    // Parse the expresion then roll the dice.
    return 0;
}

size_t randomize(size_t minv, size_t maxv)
{
    if(minv > maxv) {
        std::swap(minv, maxv);
    }

    std::uniform_int_distribution<> r_uniform{ static_cast<int>(minv), static_cast<int>(maxv - 1) };
    return static_cast<size_t>(r_uniform(get_random_engine()));
}

float rand()
{
    std::uniform_real_distribution<float> r_uniform{ };
    return r_uniform(get_random_engine());
}

}