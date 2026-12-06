#pragma once

#include <concepts>
#include <cstdint>
#include <numbers>
#include <regex>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>
#include <cpptrace/cpptrace.hpp>

namespace core {

    template<typename T>
    requires std::floating_point<T>
    static bool are_equal(T f1, T f2) { 
        return (std::fabs(f1 - f2) <= std::numeric_limits<T>::epsilon() * std::fmax(std::fabs(f1), std::fabs(f2)));
    }
    
    template<typename T> requires std::floating_point<T> static bool not_equal(T f1, T f2) { return !are_equal(f1, f2); }

    template<typename T>
    requires std::floating_point<T>
    static T deg_to_rad(T angle)
    {
        return static_cast<T>(static_cast<double>(angle) * std::numbers::pi / 180.0);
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

    static inline std::vector<std::string> split_string(const std::string& str, const std::string &delimiters = " \t")
    {
        std::regex re("[" + delimiters + "]");
        return std::vector<std::string>(
            std::sregex_token_iterator(str.begin(), str.end(), re, -1),
                std::sregex_token_iterator()
        );
    }

    using code_location = std::pair<int, int>;

    /// Linear interpolation function between u0 and u1.
    /// Imprecise method, which does not guarantee v = v1 when t = 1, due to floating-point arithmetic error.
    /// This method is monotonic. This form may be used when the hardware has a native fused multiply-add instruction.
    /// @tparam T The type of the values to interpolate.
    /// @tparam U The floating-point type used for interpolation.
    /// @param t The interpolation factor, typically in the range [0, 1].
    /// @param u0 The start value.
    /// @param u1 The end value.
    /// @return The interpolated value.
    template<typename T, typename U=float> 
    requires std::floating_point<U>
    T lerp_imprecise(U t, T u0, T u1)
    {
        // This method is monotonic. This form may be used when the hardware has a native fused multiply-add instruction.
        return static_cast<T>(static_cast<U>(u0) + t * (static_cast<U>(u1) - static_cast<U>(u0)));
    }

    /// Linear interpolation function between u0 and u1.
    /// Precise method to avoid loss of precision when t is close to 0 or 1.
    /// This method is monotonic only when u0 * u1 < 0.
    /// @tparam T The type of the values to interpolate.
    /// @tparam U The floating-point type used for interpolation.
    /// @param t The interpolation factor, typically in the range [0, 1].
    /// @param u0 The start value.
    /// @param u1 The end value.
    /// @return The interpolated value.
    template<typename T, typename U=float> 
    requires std::floating_point<U>
    T lerp_precise(U t, T u0, T u1)
    {
        // Precise version to avoid loss of precision when t is close to 0 or 1.
        // This method is monotonic only when u0 * u1 < 0.
        return static_cast<T>(static_cast<U>(u0) * (static_cast<U>(1.0) - t) + (static_cast<U>(u1) * t));
    }
}

template <typename... Args>
[[noreturn]] static inline void log_throw(fmt::format_string<Args...> fmt, Args &&...args)
{
    auto formatted_msg = fmt::format(fmt, std::forward<Args>(args)...);
    spdlog::critical(formatted_msg);
    cpptrace::generate_trace().print();
    throw std::runtime_error(formatted_msg);
}
