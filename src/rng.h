#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace rng {

    int64_t randomize(int64_t minv, int64_t maxv);
    float rand(float a = 0.0f, float b = 1.0f);

    std::vector<float> generateRandomOffsets(int count, float chance, float min = -1.0f, float max = 1.0f);
}
