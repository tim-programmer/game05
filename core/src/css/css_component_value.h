#pragma once

#include <concepts>
#include <memory>
#include <type_traits>
#include <variant>
#include <vector>

#include <spdlog/spdlog.h>

#include "css_token.h"

namespace css {
    
    using css_component_value_list = std::vector<css_token_ptr>;

    struct css_number {
        css_number() = default;
        static css_number from_float(double value) { css_number n; n.m_numeric_value = value; return n; }
        static css_number from_int(uint64_t value) { css_number n; n.m_numeric_value = value; return n; }
        static css_number from_percent(double value) { css_number n; n.m_numeric_value = value; n.m_is_percentage = true; return n; }
        std::variant<double, uint64_t> m_numeric_value;
        bool m_is_percentage{ false };
        // Return the stored value as a number of type S.
        // N.B. percentange values are returned from 0-1
        template <typename T>
        typename std::enable_if<std::is_floating_point<T>::value, bool>::type as() const { 
            if(m_is_percentage) {
                return static_cast<T>(std::get<double>(m_numeric_value)) / 100.0;
            } else if(std::holds_alternative<double>(m_numeric_value)) {
                return static_cast<T>(std::get<double>(m_numeric_value));
            } else {
                return static_cast<T>(std::get<uint64_t>(m_numeric_value));
            }
        }
        // Return stored value as an integral value
        // N.B. percentage values are returned in the range 0-100.
        template <typename T>
        typename std::enable_if<std::is_integral<T>::value, bool>::type as() const { 
            if(m_is_percentage) {
                return static_cast<T>(std::get<double>(m_numeric_value));
            } else if(std::holds_alternative<double>(m_numeric_value)) {
                return static_cast<T>(std::get<double>(m_numeric_value));
            } else {
                return static_cast<T>(std::get<uint64_t>(m_numeric_value));
            }
        }
        std::string to_string() {
            if(std::holds_alternative<double>(m_numeric_value)) {
                return fmt::format("{}{}", std::get<double>(m_numeric_value), m_is_percentage ? "%" : "");
            } else {
                return fmt::format("{}{}", std::get<uint64_t>(m_numeric_value), m_is_percentage ? "%" : "");
            }
        }
        template <typename T>
        typename std::enable_if<std::is_floating_point<T>::value, bool>::type operator==(T value) const { 
            if(std::holds_alternative<double>(m_numeric_value)) {
                return static_cast<T>(std::get<double>(m_numeric_value)) == value;
            } else {
                return static_cast<T>(std::get<uint64_t>(m_numeric_value)) == value;
            }
       }
        template <typename T>
        typename std::enable_if<std::is_integral<T>::value, bool>::type operator==(T value) const { 
            if(std::holds_alternative<double>(m_numeric_value)) {
                return static_cast<T>(std::get<double>(m_numeric_value)) == value;
            } else {
                return static_cast<T>(std::get<uint64_t>(m_numeric_value)) == value;
            }
       }
    };

    // struct css_angle {
    //     enum class units{ degrees, radians, gradians, turns };
    //     css_angle() = default;
    //     explicit css_angle(double angle, units u = units::degrees) : m_angle(angle), m_units(u) {}
    //     double m_angle{ 0 };
    //     units m_units{ units::degrees };
    // };


    // namespace parse {

    //     struct css_function;
    //     using css_function_ptr = std::shared_ptr<css_function>;
    //     struct css_simple_block;
    //     using css_simple_block_ptr = std::shared_ptr<css_simple_block>;

    //     using css_component_value = std::variant<css_token_ptr, css_function_ptr, css_simple_block_ptr>;
    //     // using css_component_value_ptr = std::shared_ptr<css_component_value>;
    //     using css_component_value_list = std::vector<css_component_value>;

    //     struct css_function {
    //         std::string name;
    //         css_component_value_list value;
    //         size_t row;
    //         size_t col;
    //         std::string to_string();
    //     };

    //     struct css_simple_block {
    //         std::string association;
    //         css_component_value_list value;
    //         size_t row;
    //         size_t col;
    //         std::string to_string();
    //     };
    //     /**
    //      * @brief Parse a list of component values to a series of numbers. N.B. The list may/may not be
    //      *  seperated by commas.
    //      * @note Things that aren't numbers, commas and optionally solidus will cause a parse error.
    //      * @param[in] cv_list The list of component values to process.
    //      * @param[in] allow_solidus Lets the seperator for the components be the solidus '/' character.
    //      * @return A parsed list of numbers.
    //      */
    //     std::vector<css_number> parse_cv_list_to_numbers(const css_component_value_list& cv_list, bool allow_solidus = false);
    // }
}

// template <> struct fmt::formatter<css::parse::css_component_value> {
//     char presentation = 'f';
//     constexpr auto parse(format_parse_context& ctx) -> decltype(ctx.begin()) {
//         auto it = ctx.begin(), end = ctx.end();
//         if (it != end && (*it == 'f' || *it == 's' || *it == 'r')) {
//             presentation = *it++;
//         }
//         if (it != end && *it != '}') {
//             throw format_error("invalid format");
//         }
//         return it;
//     }

//     auto format(const css::parse::css_component_value& value, format_context& ctx) const -> decltype(ctx.out()) {
//         using namespace css;
//         if(presentation == 'f' || presentation == 's' || presentation == 'r') {
//             if(std::holds_alternative<css_token_ptr>(value)) {
//                 auto tokenp = std::get<css_token_ptr>(value);
//                 return format_to(ctx.out(), "{}", tokenp->to_string());
//             } else if(std::holds_alternative<parse::css_function_ptr>(value)) {
//                 auto fnp = std::get<parse::css_function_ptr>(value);
//                 return format_to(ctx.out(), "{}", fnp->to_string());
//             } else if(std::holds_alternative<parse::css_simple_block_ptr>(value)) {
//                 auto blkp = std::get<parse::css_simple_block_ptr>(value);
//                 return format_to(ctx.out(), "{}", blkp->to_string());
//             } else {
//                 return format_to(ctx.out(), "Unknown component value alternate.");
//             }
//         } else {
//             return format_to(ctx.out(), "invalid format");
//         }
//     }
// };
