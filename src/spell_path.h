#pragma once

#include <vector>
#include <glm/glm.hpp>

[[maybe_unused]]
std::vector<glm::vec3> GenerateSpellPath(
    const glm::vec3& center,
    float radius,
    const glm::vec3& normal,
    float arc_fraction,      // e.g. 1.0 for full, 0.5 for half
    int num_circle_points,
    const glm::vec3& target,
    int num_line_points
);

std::vector<glm::vec3> GenerateSpellPathSmooth(
    const glm::vec3& center,
    float radius,
    const glm::vec3& normal,
    float arc_fraction,
    int num_circle_points,
    const glm::vec3& target,
    int num_curve_points
);
