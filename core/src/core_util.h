#pragma once

#include <concepts>
#include <cstdint>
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

    static inline std::vector<std::string> split_string(const std::string& str, const std::string &delimiters = " \t")
    {
        std::regex re("[" + delimiters + "]");
        return std::vector<std::string>(
            std::sregex_token_iterator(str.begin(), str.end(), re, -1),
                std::sregex_token_iterator()
        );
    }

    using code_location = std::pair<int, int>;
}

template <typename... Args>
static inline void log_throw(fmt::format_string<Args...> fmt, Args &&...args)
{
    auto formatted_msg = fmt::format(fmt, std::forward<Args>(args)...);
    spdlog::critical(formatted_msg);
    cpptrace::generate_trace().print();
    throw std::runtime_error(formatted_msg);
}
