#include <algorithm>
#include <random>

#include "rng.h"

namespace rng {

    static std::mt19937& get_random_engine()
    {
        static std::mt19937 mt{ std::random_device{}() };
        return mt;
    }

    size_t randomize(size_t minv, size_t maxv)
    {
        if(minv > maxv) {
            std::swap(minv, maxv);
        }

        std::uniform_int_distribution<> r_uniform{ static_cast<int>(minv), static_cast<int>(maxv - 1) };
        return static_cast<size_t>(r_uniform(get_random_engine()));
    }

    float rand(float a, float b)
    {
        if(a > b) {
            std::swap(a, b);
        }

        std::uniform_real_distribution<float> r_uniform{ a, b };
        return r_uniform(get_random_engine());
    }

    /// Generate a list of random offsets, which sum to (max+min), more or less.
    /// The list will be of even length.
    /// Each offset has a chance of 'chance' to be non-zero, and will be in the range [min, max].
    /// The offsets are paired such that for each offset 'x' there is a corresponding '-x' and the list is shuffled.
    /// This is useful for adding random perturbations to line drawing while keeping the overall line centered.
    /// @param count The number of offsets to generate. If odd, it will be decreased by 1.
    /// @param chance The chance for each offset to be non-zero.
    /// @param min The minimum value for non-zero offsets.
    /// @param max The maximum value for non-zero offsets.
    /// @return A vector of integers representing the random offsets.
    std::vector<float> generateRandomOffsets(int count, float chance, float min, float max)
    {
        std::vector<float> random_offsets;
        if(count % 2 != 0) {
            count -= 1;
        }
        for(int x = 0; x < count / 2; ++x) {
            if(chance > 0 && rng::rand() < chance) {
                const auto offset = rng::rand(min, max);
                random_offsets.emplace_back(offset);
                random_offsets.emplace_back(-offset);
            } else {
                random_offsets.emplace_back(0);
                random_offsets.emplace_back(0);
            }
        }
        std::shuffle(random_offsets.begin(), random_offsets.end(), get_random_engine());
        return random_offsets;
    }

} // namespace rng