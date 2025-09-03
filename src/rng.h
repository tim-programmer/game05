#pragma once

#include <string_view>

namespace rng {

int roll_dice(std::string_view expression);
size_t randomize(size_t minv, size_t maxv);
float rand();

}
