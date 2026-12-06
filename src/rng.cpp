#include <algorithm>
#include <random>

#include "rng.h"

namespace rng {

    static std::mt19937& get_random_engine()
    {
        static std::mt19937 mt{ std::random_device{}() };
        return mt;
    }

    int64_t randomize(int64_t minv, int64_t maxv)
    {
        if (minv > maxv)
            std::swap(minv, maxv);
        if (minv == maxv)
            return minv;

        std::uniform_int_distribution<int64_t> r_uniform(minv, maxv);
        return r_uniform(get_random_engine());
    }

    float rand(float a, float b)
    {
        if(a > b) {
            std::swap(a, b);
        }

        std::uniform_real_distribution<float> r_uniform{ a, b };
        return r_uniform(get_random_engine());
    }

    /// Generate a list of random offsets that sum to 0.
    /// Each non-zero offset is paired with its negation and shuffled; odd counts
    /// include a trailing 0.0f before shuffling so the returned size equals count.
    /// @param count The number of offsets to generate.
    /// @param chance The chance for each pair to be non-zero.
    /// @param min The minimum value for non-zero offsets.
    /// @param max The maximum value for non-zero offsets.
    /// @return A vector of `count` floats representing the random offsets.
    std::vector<float> generateRandomOffsets(int count, float chance, float min, float max)
    {
        std::vector<float> random_offsets;
        if (count <= 0)
            return random_offsets;
        random_offsets.reserve(static_cast<size_t>(count));
        for (int x = 0; x < count / 2; ++x) {
            if (chance > 0.0f && rng::rand() < chance) {
                const auto offset = rng::rand(min, max);
                random_offsets.emplace_back(offset);
                random_offsets.emplace_back(-offset);
            } else {
                random_offsets.emplace_back(0.0f);
                random_offsets.emplace_back(0.0f);
            }
        }
        if (count % 2 != 0)
            random_offsets.emplace_back(0.0f);
        std::shuffle(random_offsets.begin(), random_offsets.end(), get_random_engine());
        return random_offsets;
    }

} // namespace rng