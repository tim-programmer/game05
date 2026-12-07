#pragma once

#include <cmath>

#include <glm/glm.hpp>

/// Procedural motion for a still sprite: a hop and lean into each step, and a flinch when hurt.
struct sprite_motion {
    float bob { 0 }; // Vertical offset in tiles; negative is up.
    float lean { 0 }; // Sideways shear of the top against the feet, in pixels per pixel of height.
};

/// `step` is how far through a step the sprite is (0-1), or negative when standing; `stepX` is the
/// step's sideways direction (-1, 0 or 1). `hurt` is how far through a flinch it is (0-1), or negative.
inline sprite_motion spriteMotion(float step, int stepX, float hurt)
{
    constexpr float pi = 3.14159265f;
    constexpr float hop = 0.1f;
    constexpr float strideLean = 0.08f;
    constexpr float flinchLean = 0.2f;
    sprite_motion motion;
    if (step >= 0) {
        const float arc = std::sin(pi * glm::clamp(step, 0.0f, 1.0f));
        motion.bob = -hop * arc;
        motion.lean = strideLean * static_cast<float>(stepX) * arc;
    }
    if (hurt >= 0)
        motion.lean -= flinchLean * std::sin(pi * glm::clamp(hurt, 0.0f, 1.0f));
    return motion;
}
