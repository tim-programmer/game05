#pragma once

#include <concepts>
#include <type_traits>

namespace tr {

template<typename T>
requires std::floating_point<T>
static bool are_equal(T f1, T f2) { 
    return (std::fabs(f1 - f2) <= std::numeric_limits<T>::epsilon() * std::fmax(std::fabs(f1), std::fabs(f2)));
}

template<typename T>
requires std::floating_point<T>
static T deg_to_rad(T angle)
{
    return static_cast<T>(static_cast<double>(angle) * M_PI /180.0);
}

template<typename T>
requires std::floating_point<T>
T constrain_angle(T angle)
{
    angle = std::fmod<T>(angle, T(360.0));
    if(angle < T(0)) {
        angle += T(360.0);
    }
    return angle;
}

}
