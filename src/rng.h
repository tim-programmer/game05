#pragma once

#include <string_view>
#include <vector>

namespace rng {

    size_t randomize(size_t minv, size_t maxv);
    float rand(float a = 0.0f, float b = 1.0f);

    std::vector<float> generateRandomOffsets(int count, float chance, float min = -1.0f, float max = 1.0f);
}
