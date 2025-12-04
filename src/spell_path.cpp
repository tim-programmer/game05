#include <cmath>

#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "spell_path.h"

namespace {

    // Helper: Find two orthogonal vectors in the circle's plane
    void GetCircleBasis(const glm::vec3& normal, glm::vec3& u, glm::vec3& v)
    {
        glm::vec3 helper = fabs(normal.x) < 0.99f ? glm::vec3(1,0,0) : glm::vec3(0,1,0);
        u = glm::normalize(glm::cross(normal, helper));
        v = glm::normalize(glm::cross(normal, u));
    }

    // Quadratic Bezier interpolation
    glm::vec3 BezierQuadratic(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, float t)
    {
        float u = 1.0f - t;
        return u*u*p0 + 2*u*t*p1 + t*t*p2;
    }
}

std::vector<glm::vec3> GenerateSpellPath(
    const glm::vec3& center,
    float radius,
    const glm::vec3& normal,
    float arc_fraction,      // e.g. 1.0 for full, 0.5 for half
    int num_circle_points,
    const glm::vec3& target,
    int num_line_points
) {
    std::vector<glm::vec3> path;

    // Circle basis
    glm::vec3 u, v;
    GetCircleBasis(normal, u, v);

    // Circle points
    float total_arc = glm::two_pi<float>() * arc_fraction;
    for (int i = 0; i < num_circle_points; ++i) {
        float t = float(i) / (num_circle_points - 1);
        float angle = t * total_arc;
        glm::vec3 pt = center + radius * (std::cos(angle) * u + std::sin(angle) * v);
        path.push_back(pt);
    }

    // Line from last circle point to target
    glm::vec3 start = path.back();
    for (int i = 1; i <= num_line_points; ++i) {
        float t = float(i) / num_line_points;
        glm::vec3 pt = glm::mix(start, target, t);
        path.push_back(pt);
    }

    return path;
}

std::vector<glm::vec3> GenerateSpellPathSmooth(
    const glm::vec3& center,
    float radius,
    const glm::vec3& normal,
    float arc_fraction,
    int num_circle_points,
    const glm::vec3& target,
    int num_curve_points
) {
    std::vector<glm::vec3> path;

    glm::vec3 u, v;
    GetCircleBasis(normal, u, v);

    float total_arc = glm::two_pi<float>() * arc_fraction;
    // Last angle on the arc
    float last_angle = total_arc;
    glm::vec3 circle_exit = center + radius * (std::cos(last_angle) * u + std::sin(last_angle) * v);

    // Tangent direction at exit point (derivative of the parametric circle)
    glm::vec3 tangent = -std::sin(last_angle) * u + std::cos(last_angle) * v;
    tangent = glm::normalize(tangent);

    // Circle points
    for (int i = 0; i < num_circle_points; ++i) {
        float t = float(i) / (num_circle_points - 1);
        float angle = t * total_arc;
        glm::vec3 pt = center + radius * (std::cos(angle) * u + std::sin(angle) * v);
        path.push_back(pt);
    }

    // Bezier curve: start at circle_exit, control point is outwards along tangent, end at target
    float curve_length = glm::length(target - circle_exit);
    glm::vec3 control = circle_exit + tangent * curve_length * 0.5f; // adjust 0.5 for curve "tightness"

    for (int i = 1; i <= num_curve_points; ++i) {
        float t = float(i) / num_curve_points;
        glm::vec3 pt = BezierQuadratic(circle_exit, control, target, t);
        path.push_back(pt);
    }

    return path;
}
