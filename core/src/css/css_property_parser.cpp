#include <array>
#include <expected>
#include <ranges>

#include <magic_enum/magic_enum_all.hpp>
#include <gtest/gtest.h>

#include "css_tokenizer.h"
#include "css_parser.h"
#include "css_property_parser.h"

#include "css_property_gradient.h"
#include "css_property_color.h"

using namespace magic_enum::bitwise_operators;

namespace css {

    enum class parse_error_code {
        /// @brief Placeholder, should never be used as a real error code.
        none,
        /// @brief Zero values were provided, expected at least one value.
        zero_values,
        /// @brief Only one value was expected.
        one_value_expected,
        /// @brief Side value was expected to be left, top, right bottom.
        unexpected_side_value,
        /// @brief A length value was expected, but found a non-zero number instead. A zero number is okay.
        non_zero_number,
        /// @brief Too many values were found.
        too_many_values,
        /// @brief Expected length value.
        length_expected,
        /// @brief Expected length or percentage value.
        length_or_percentage_expected,
        /// @brief Unexpected identifier found.
        unexpected_identifier,
        /// @brief Unknown function was specified.
        unknown_function,
        /// @brief An unexpected delimiter was encountered.
        unexpected_delimiter,
        /// @brief Failed to parse the color expression given.
        unknown_color_value,
        /// @brief Property value is known or not-supported.
        unsupported_property,
        /// @brief Token value was not what was required.
        unexpected_token,
        /// @brief Corner value was expected to be top-left, top-right, bottom-right, or bottom-left.
        unexpected_corner_value,
        /// @brief Garden variety programming bug.
        internal_error,
        /// @brief The identifier value was not a recognized keyword.
        unrecognised_identifier,
    };

    static const char* const parse_error_diagnostic_error[] = {
        "no error code",
        "Zero values were provided, expected at least one value.",
        "Only one value was expected.",
        "Side value was expected to be left, top, right bottom.",
        "A length value was expected, but found a non-zero number instead. A zero number is okay.",
        "Too many values were found.",
        "Expected length value.",
        "Expected length or percentage value.",
        "Unexpected identifier found.",
        "Unknown function was specified.",
        "An unexpected delimiter was encountered.",
        "Failed to parse the color expression given.",
        "Property value is known or not-supported.",
        "Token value was not what was required.",
        "Corner value was expected to be top-left, top-right, bottom-right, or bottom-left.",
        "Garden variety programming bug.",
        "The identifier value was not a recognized keyword.",
    };

    struct prop_parse_error {
        explicit prop_parse_error(parse_error_code code) : m_code(code) {}
        explicit prop_parse_error(parse_error_code code, const std::string& msg, const css_token_ptr& p = {}) : m_code(code), m_msg(msg), m_token(p) {}
        explicit prop_parse_error(parse_error_code code, const css_token_ptr& p) : m_code(code), m_token(p) {}
        parse_error_code m_code{ parse_error_code::none };
        std::string m_msg;
        css_token_ptr m_token;
    };

    enum class css_side { none, top, right, bottom, left };

    enum class css_corner{ none, top_left, top_right, bottom_right, bottom_left };

    template<typename T> 
    std::expected<bool, prop_parse_error> remap4_fn(std::vector<T>& lhs, const std::vector<T>& rhs)
    {
        auto rhs_copy = rhs;
        if(rhs.size() == 0) {
            return std::unexpected(prop_parse_error{ parse_error_code::zero_values });
        }
        if(rhs.size() > 4) {
            return std::unexpected(prop_parse_error{ parse_error_code::too_many_values });
        }
        lhs.resize(4);
        if(rhs_copy.size() == 1) {
            lhs[0] = lhs[1] = lhs[2] = lhs[3] = rhs_copy[0];
        } else if(rhs_copy.size() == 2) {
            lhs[0] = lhs[2] = rhs_copy[0];
            lhs[1] = lhs[3] = rhs_copy[1];
        } else if(rhs_copy.size() == 3) {
            lhs[0] = rhs_copy[0];
            lhs[1] = lhs[3] = rhs_copy[1];
            lhs[2] = rhs_copy[2];
        } else {
            lhs = std::move(rhs_copy);
        }
        return true;
    }

    struct margin_property : public property 
    {
        explicit margin_property(property_index index, css_side side = css_side::none) : property(index), m_side(side) {}
        css_side m_side;
        // percentages refer to *width* of containing box.
        css_length m_width;
        bool m_auto{ false };
    };

    struct color_property : public property
    {
        explicit color_property(property_index index) : property(index) {}
        explicit color_property(property_index index, const css_color& color) : property(index), m_color(color) {}
        explicit color_property(property_index index, bool inherited) : property(index), m_inherit(inherited) {}
        css_color m_color;
        // This is whether the color value is explicitly inherited. 'color' is inherited by default
        // but other color related properities (e.g. 'border-top-color') are not. It is expected that
        // default inheritance is handled at a higher level, such as computed values or resolving 
        // computed values to used values.
        bool m_inherit{ false };
    };

    struct border_radius_property : public property
    {
        explicit border_radius_property(property_index index) : property(index) {}
        explicit border_radius_property(property_index index, const css_length& lh, const css_length& lv) 
            : property(index)
            , m_length_h(lh) 
            , m_length_v(lv) 
        {}
        css_length m_length_h;
        css_length m_length_v;
    };

    struct line_style_property : public property
    {
        explicit line_style_property(property_index index ) : property(index) {}
        explicit line_style_property(property_index index, bool inherit) : property(index), m_inherit(inherit) {}
        explicit line_style_property(property_index index, css_line_style style) : property(index), m_style(style) {}
        css_line_style m_style;
        bool m_inherit{ false };
    };

    struct width_property : public property
    {
        explicit width_property(property_index index) : property(index) {}
        explicit width_property(property_index index, bool inherit) : property(index), m_inherit(inherit) {}
        explicit width_property(property_index index, const css_length& width) : property(index), m_width(width) {}
        css_length m_width;
        bool m_inherit{ false };
    };

    namespace parse {

        /// @brief list of properties for a single declaration.
        // XXX change this to a map of std::map<property_index, property_ptr> so that when parsing properties
        // we can correctly replace a property value. 
        using property_list                 = std::vector<property_ptr>;

        using property_fn_return          = std::expected<bool, prop_parse_error>;
        using register_property_parse_fn    = std::function<property_fn_return(const std::string&, property_list&, const css_token_list&)>;
        using registered_property_parse_map = std::map<std::string, register_property_parse_fn>;

        struct property_registrar {
            explicit property_registrar(const std::vector<std::string>& property_names, register_property_parse_fn fn) {
                for(auto& pname : property_names) {
                    register_property(pname, fn);
                }
            }
            static property_fn_return execute(std::string_view name, property_list& pl, const css_token_list& values) {
                std::string property_name{ name };
                auto it = get_property_parse_list().find(property_name);
                if(it == get_property_parse_list().cend()) {
                    spdlog::warn("Named property '{}' not found in property list and will be ignored.", property_name);
                } else {
                    return it->second(property_name, pl, values);
                }
                return false;
            }
        private:
            static registered_property_parse_map& get_property_parse_list()
            {
                static registered_property_parse_map registered_property_handlers;
                return registered_property_handlers;
            }

            void register_property(std::string_view property_name, register_property_parse_fn fn) {
                auto it = get_property_parse_list().find(std::string{ property_name });
                if(it != get_property_parse_list().cend()) {
                    spdlog::warn("Property named '{}' already in the registered list.", property_name);
                }
                auto& pmap = get_property_parse_list();
                auto& prop = pmap[std::string{ property_name }];
                prop = fn;
            }
        };

        static std::expected<css_side, prop_parse_error> find_side(std::string_view name);
        // static std::expected<css_corner, prop_parse_error> find_corner(std::string_view name);
        // static std::expected<css_length, prop_parse_error> convert_to_length(const css_token_ptr& p);
        static std::expected<css_length, prop_parse_error> convert_to_length_percentage(const css_token_ptr& p);
        static std::expected<css_color, prop_parse_error> parse_single_color(css_token_list::const_iterator& it, const css_token_list::const_iterator& end);

        static property_fn_return parse_color_property(property_list& pl, const css_token_list& values);
        static property_fn_return parse_margin(const std::string&, property_list& pl, const css_token_list& values);
        static property_fn_return parse_margin_c(const std::string&, property_list& pl, const css_token_list& values);
        static property_fn_return parse_border_radius(const std::string& name, property_list& pl, const css_token_list& values);
        static property_fn_return parse_border_property(property_list& pl, const css_token_list& values, css_side side);
        static property_fn_return parse_border_style(property_list& pl, const css_token_list& values, css_side side);
        static property_fn_return parse_border_width(property_list& pl, const css_token_list& values, css_side side);
        static property_fn_return parse_color_value(property_list& pl, const css_token_list& values, property_index index);
        static property_fn_return parse_border_style_all(const std::string& name, property_list& pl, const css_token_list& values);
        static property_fn_return parse_border_width_all(const std::string&, property_list& pl, const css_token_list& values);
        static property_fn_return parse_color_list(property_list& pl, const css_token_list& values, const std::vector<property_index>& index, decltype(remap4_fn<css_color>));

        property_registrar prop_margin{ { "margin" }, parse_margin };
        property_registrar prop_margin_c{ { "margin-top", "margin-right", "margin-bottom", "margin-left"  }, parse_margin_c };
        property_registrar prop_color{ { "color" }, 
            [](const std::string&, property_list& pl, const css_token_list& values) -> property_fn_return { 
                return parse_color_property(pl, values);
            }
        };
        property_registrar prop_border_radius{ 
            { "border-radius", "border-top-left-radius", "border-bottom-left-radius", "border-top-right-radius", "border-bottom-right-radius" }, 
            parse_border_radius 
        };
        property_registrar prop_border{ { "border", "border-top", "border-right", "border-bottom", "border-left" }, 
            [](const std::string& name, property_list& pl, const css_token_list& values) -> property_fn_return { 
                auto side = find_side(name);
                if(!side.has_value()) {
                    return std::unexpected(side.error());
                }
                return parse_border_property(pl, values, side.value());
        } };
        property_registrar prop_border_style{ { "border-top-style", "border-right-style", "border-bottom-style", "border-left-style" }, 
            [](const std::string& name, property_list& p, const css_token_list& values) -> property_fn_return {
                auto side = find_side(name);
                if(!side.has_value()) {
                    return std::unexpected(side.error());
                }
                return parse_border_style(p, values, side.value());
            }
        };
        property_registrar prop_border_width{ { "border-top-width", "border-right-width", "border-bottom-width", "border-left-width" }, 
            [](const std::string& name, property_list& p, const css_token_list& values) -> property_fn_return {
                auto side = find_side(name);
                if(!side.has_value()) {
                    return std::unexpected(side.error());
                }
                return parse_border_width(p, values, side.value());
            }
        };
        property_registrar prop_border_color{ { "border-top-color", "border-right-color", "border-bottom-color", "border-left-color" }, 
            [](const std::string& name, property_list& p, const css_token_list& values) -> property_fn_return {
                auto side = find_side(name);
                if(!side.has_value()) {
                    return std::unexpected(side.error());
                }
                property_index index{ property_index::border_top_color };
                if(side == css_side::right) {
                    index = property_index::border_right_color;
                } else if(side == css_side::bottom) {
                    index = property_index::border_bottom_color;
                } else if(side == css_side::left) {
                    index = property_index::border_left_color;
                }
                return parse_color_value(p, values, index);
            }
        };
        property_registrar prop_border_style_all{ { "border-style" }, parse_border_style_all };
        property_registrar prop_border_width_all{ { "border-width" }, parse_border_width_all };
        property_registrar prop_border_color_all{ { "border-color" }, 
            [](const std::string&, property_list& p, const css_token_list& values) -> property_fn_return {
                return parse_color_list(p, 
                    values, 
                    { property_index::border_top_color, property_index::border_right_color, property_index::border_bottom_color, property_index::border_left_color },
                    remap4_fn<css_color>
                );
            }
        };

//         static void parse_background(const std::string& name, property& p, const css_token_list& values);

//         property_registrar prop_background{ { 
//             "background", "background-css_color", "background-image", "background-position", 
//             "background-size", "background-repeat", "background-clip", "background-origin", 
//             "background-attachment" }, parse_background 
//         };

//                 }
//             }
//             return false;
//         }

        /**
         * @brief find a side in a given string value.
         * @param[in] name Thee property name to convert to a side value.
         * @return css_side if the string was converted to a side.
         * @return prop_parse_error if the string was invalid.
         */
        static std::expected<css_side, prop_parse_error> find_side(std::string_view name)
        {
            if(name.contains("top")) {
                return css_side::top;
            } else if(name.contains("right")) {
                return css_side::right;
            } else if(name.contains("bottom")) {
                return css_side::bottom;
            } else if(name.contains("left")) {
                return css_side::left;
            }
            return std::unexpected(prop_parse_error{ 
                parse_error_code::unexpected_side_value,
                fmt::format("Unable to determine side from property name: '{}'", name)
            });
        }

        /**
         * @brief Find a corner name in a given string value.
         * @param[in] name Thee property name to convert to a corner value.
         * @return css_corner if the string was converted to a corner.
         * @return prop_parse_error if the string was invalid.
         */
        // static std::expected<css_corner, prop_parse_error> find_corner(std::string_view name)
        // {
        //     if(name.contains("top-left")) {
        //         return css_corner::top_left;
        //     } else if(name.contains("top-right")) {
        //         return css_corner::top_left;
        //     } else if(name.contains("bottom-right")) {
        //         return css_corner::bottom_right;
        //     } else if(name.contains("bottom-left")) {
        //         return css_corner::bottom_left;
        //     }
        //     return std::unexpected(prop_parse_error{ 
        //         parse_error_code::unexpected_corner_value,
        //         fmt::format("Unable to determine corner from property name: '{}'", name)
        //     });
        // }

        static std::expected<bool, prop_parse_error> parse_line_width(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            std::optional<css_length>& width,
            bool forgiving = true)
        {
            (void) forgiving;
            while(it != end) {
                const auto& value = *it;

                // skip whitespace
                if(value->is(css_token::id::whitespace)) {
                    continue;
                }

                if(value->is_ident("thin")) {
                    width = css_length{ 1, css_length::unit::px };
                    return true;
                } else if(value->is_ident("medium")) {
                    width = css_length{ 3, css_length::unit::px };
                    return true;
                } else if(value->is_ident("thick")) {
                    width = css_length{ 5, css_length::unit::px };
                    return true;
                } else {
                    auto result = convert_to_length_percentage(value);
                    if(result.has_value()) {
                        width = result.value();
                        return true;
                    } else {
                        if(!forgiving) {
                            return std::unexpected(result.error());
                        }
                    }
                }
            }
            return false;
        }

        static std::expected<bool, prop_parse_error> parse_line_style(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            std::optional<css_line_style>& style, 
            bool forgiving = true)
        {
            // <line-style> = none | hidden | dotted | dashed | solid | double | groove | ridge | inset | outset
            while(it != end) {
                const auto& value = *it++;

                // skip whitespace
                if(value->is(css_token::id::whitespace)) {
                    continue;
                }

                if(value->is_ident()) {
                    auto& ls_str = value->get_string_utf8();
                    auto lsv = magic_enum::enum_cast<css_line_style>(ls_str);
                    if(lsv.has_value()) {
                        style = lsv.value();
                        return true;
                    } 
                    // special case for double since it is a keyword.
                    if(ls_str == "double") {
                        style = css_line_style::lsdouble;
                        return true;
                    }
                    if(!forgiving) {
                        return std::unexpected(prop_parse_error{ parse_error_code::unexpected_identifier, value });
                    }
                } else {
                    if(!forgiving) {
                        return std::unexpected(prop_parse_error{ parse_error_code::unexpected_token, value });
                    }
                }
            }
            return false;
        }


        static std::expected<bool, prop_parse_error> parse_color(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            std::optional<css_color>& color,
            bool forgiving = true) 
        {
            // <css_color> = <css_color-base> | currentColor | <system-css_color> | <contrast-css_color()> | <device-cmyk()>  | <light-dark()>
            // <css_color-base> = <hex-css_color> | <css_color-function> | <named-css_color> | <css_color-mix()> | transparent
            // <css_color-function> = <rgb()> | <rgba()> | <hsl()> | <hsla()> | <hwb()> | <lab()> | <lch()> | <oklab()> | <oklch()> | <alpha()> | <css_color()>

            while(it != end) {
                const auto& value = *it;

                if(value->is(css_token::id::whitespace)) {
                    ++it;
                    continue;
                }

                auto scolor = parse_single_color(it, end);
                if(scolor.has_value()) {
                      color = scolor.value();
                      return true;
                } else {
                    if(forgiving) {
                        return std::unexpected(scolor.error());
                    }
                }
            }

            return false;
        }

        constexpr static bool is_delimiter(const css_token_ptr& value, std::string_view delimiter)
        {
            if(value->is(css_token::id::delimiter) && value->get_string_utf8() == delimiter) {
                return true;
            }
            return false;
        }

//         static bool is_comma(const css_component_value& value) 
//         {
//             if(std::holds_alternative<css_token_ptr>(value)) {
//                 auto tokenp = std::get<css_token_ptr>(value);
//                 if(*tokenp == css_token::id::comma 
//                     || (*tokenp == css_token::id::delimiter 
//                         && tokenp->get_string_utf8() == ",")) {
//                     return true;
//                 }
//             }
//             return false;
//         }

//         static bool is_number(const css_component_value& value, css_number& n)
//         {
//             if(std::holds_alternative<css_token_ptr>(value)) {
//                 auto tokenp = std::get<css_token_ptr>(value);
//                 if(*tokenp == css_token::id::number) {
//                     n = css_number::from_float(tokenp->numeric_value());
//                     return true;
//                 }
//             }
//             return false;
//         }

        // static bool is_dimension(const css_token_ptr& value)
        // {
        //     return value->is(css_token::id::dimension) ? true : false;
        // }

//         static bool is_angle(const css_token_ptr& value, css_angle& angle)
//         {
//             if(value->is(css_token::id::dimension)) {
//                 angle.m_angle = dimp->numeric_value();
//                 if(dimp->get_string_utf8() == "deg") {
//                     angle.m_units = css_angle::units::degrees;
//                 } else if(dimp->get_string_utf8() == "rad") {
//                     angle.m_units = css_angle::units::radians;
//                 } else if(dimp->get_string_utf8() == "grad") {
//                     angle.m_units = css_angle::units::gradians;
//                 } else if(dimp->get_string_utf8() == "turn") {
//                     angle.m_units = css_angle::units::turns;
//                 } else {
//                     return false;
//                 }
//                 return true;
//             }
//             return false;
//         }

//         static bool is_url(const css_component_value& value) 
//         {
//             if(std::holds_alternative<css_token_ptr>(value)) {
//                 auto tokenp = std::get<css_token_ptr>(value);
//                 if(*tokenp == css_token::id::function && tokenp->get_string_utf8() == "src") {
//                     return true;
//                 } else if(*tokenp == css_token::id::url) {
//                     return true;
//                 }
//             }
//             return false;
//         }

        // static std::expected<css_length, prop_parse_error> convert_to_length(const css_token_ptr& p)
        // {
        //     if(*p == css_token::id::number) {
        //         if(core::not_equal(p->numeric_value(), static_cast<css_token::numeric_type>(0))) {
        //             return std::unexpected(prop_parse_error{ parse_error_code::non_zero_number } );
        //         }
        //         return css_length{ 0 };
        //     } else if(*p == css_token::id::dimension) {
        //         const css_length::unit u = css_length::convert_unit_string(p->get_string_utf8());
        //         return css_length{ p->numeric_value(), u };
        //     }
        //     return std::unexpected(prop_parse_error{ parse_error_code::length_expected });
        // }

        static std::expected<css_length, prop_parse_error> convert_to_length_percentage(const css_token_ptr& p)
        {
            if(*p == css_token::id::number) {
                if(core::not_equal(p->numeric_value(), static_cast<css_token::numeric_type>(0))) {
                    return std::unexpected(prop_parse_error{ parse_error_code::non_zero_number } );
                }
                return css_length{ 0 };
            } else if(*p == css_token::id::dimension) {
                const css_length::unit u = css_length::convert_unit_string(p->get_string_utf8());
                return css_length{ p->numeric_value(), u };
            } else if(*p == css_token::id::percentage) {
                return css_length{ p->numeric_value(), true };
            }
            return std::unexpected(prop_parse_error{ parse_error_code::length_or_percentage_expected });
        }

        static std::expected<css_side, prop_parse_error> convert_to_side(const std::string& side_str)
        {
            if(side_str.find("top") != std::string::npos) {
                return css_side::top;
            } else if(side_str.find("right") != std::string::npos) {
                return css_side::right;
            } else if(side_str.find("bottom") != std::string::npos) {
                return css_side::bottom;
            } else if(side_str.find("left") != std::string::npos) {
                return css_side::left;
            }
            return std::unexpected(prop_parse_error{ parse_error_code::unexpected_side_value, 
                fmt::format("Unexpected side value in string '{}'", side_str) });
        }

        /**
         * @brief Scan through given range of tokens, looking for a single instance of inherit keyword
         *  ignoring whitespace. 
         * @param[in] it Location in list to start scanning from.
         * @param[in] end End of the list of values.
         * @param[in] single If single is set to true then we allow only a single identifier or whitespace,
         *  any other value is an error. If single is false we return the first identifier token with 'inherit'.
         * @return The location in the list if the identifier 'inherit' is found. The value of end is
         *  returned if the keyword is not present.
         */
        std::expected<css_token_list::const_iterator, prop_parse_error> is_inherited(
            css_token_list::const_iterator it, 
            const css_token_list::const_iterator& end, 
            bool single = true)
        {
            css_token_list::const_iterator first_instance = end;
            // if single = true
            //   is_inherited ::= S* 'inherit' S* 
            // else:
            //  is_inherited ::= S* token* S* 'inherit' S* token* S*
            size_t count = 0;
            while(it != end) {
                const auto& v = *it;
                if(v->is_ident("inherit")) {
                    if(first_instance == end) {
                        first_instance = it;
                    }
                    if(single) {
                        ++count;
                    } else {
                        return it;
                    }
                } else if(v->is(css_token::id::whitespace)) {
                    // acceptable.
                } else if(single && count != 0) {
                    // error, we expect only a single identifier token or whitespace
                    return std::unexpected(prop_parse_error{ parse_error_code::one_value_expected, v });
                }
                ++it;
            }
            if(count == 0) {
                // not found
                return end;
            } else if(single && count != 1) {
                return std::unexpected(prop_parse_error{ parse_error_code::one_value_expected, *first_instance });
            }
            return first_instance;
        }

        template<class C, typename T, T C::*M, std::size_t N = 4>
        void convert1(std::array<C, N>& x, const std::array<T, N>& y) {
            for(size_t n = 0; n != N; ++n) {
                x[n].*M = y[0];
            }
        }

        template<class C, typename T, T C::*M, std::size_t N = 4>
        void convert2(std::array<C, N>& x, const std::array<T, N>& y) {
            x[0].*M = y[0];
            x[1].*M = y[1];
            x[2].*M = y[0];
            x[3].*M = y[1];
        }

        template<class C, typename T, T C::*M, std::size_t N = 4>
        void convert3(std::array<C, N>& x, const std::array<T, N>& y) {
            x[0].*M = y[0];
            x[1].*M = y[1];
            x[2].*M = y[2];
            x[3].*M = y[1];
        }

        template<class C, typename T, T C::*M, std::size_t N = 4>
        void convert4(std::array<C, N>& x, const std::array<T, N>& y) {
            for(std::size_t n = 0; n != N; ++n) {
                x[n].*M = y[n];
            }
        }

        static std::expected<std::vector<double>, prop_parse_error> parse_token_list_to_numbers(css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            bool allow_solidus = false)
        {
            std::vector<double> result;
            while(it != end) {
                auto tokenp = *it++;
                const auto& tok_str = tokenp->get_string_utf8();
                if(tokenp->is(css_token::id::delimiter)) {
                    if(tok_str == "," || (allow_solidus && tok_str == "/")) {
                        // legitimate seperator
                    } else {
                        return std::unexpected(prop_parse_error{ parse_error_code::unexpected_delimiter, tokenp });
                    }
                } else if(tokenp->is(css_token::id::number)) {
                    result.emplace_back(tokenp->numeric_value());
                } else if(tokenp->is(css_token::id::percentage)) {
                    result.emplace_back(tokenp->numeric_value());
                }
            }

            return result;
        }

        static property_fn_return parse_margin_c(const std::string& name, property_list& pl, const css_token_list& values)
        {
            auto pindex = property::from_string(name);
            if(!pindex.has_value()) {
                return std::unexpected(prop_parse_error{ parse_error_code::unsupported_property, pindex.error() });
            }
            auto pp = std::make_unique<margin_property>(pindex.value());
            auto side = convert_to_side(name);
            if(side.has_value()) {
                pp->m_side = side.value();
            } else {
                return std::unexpected(side.error());
            }

            size_t count = 0;
            for(auto& v : values) {
                if(*v == css_token::id::whitespace) {
                    continue;
                }
                if(count > 1) {
                    return std::unexpected(prop_parse_error{ parse_error_code::one_value_expected, 
                        fmt::format("More than one value ({}) for '{}' was provided, 1 expected.", values.size(), name) });
                }
                if(*v == css_token::id::ident) {
                    if(v->get_string_utf8() == "auto") {
                        pp->m_auto = true;
                    } else {
                        return std::unexpected(prop_parse_error{ parse_error_code::unexpected_identifier, v });
                    }
                } else {
                    auto lp = convert_to_length_percentage(v);
                    if(lp.has_value()) {
                        pp->m_width = lp.value();
                    } else {
                        return std::unexpected(lp.error());
                    }
                }
                ++count;
            }

            if(count == 0) {
                return std::unexpected(prop_parse_error{ parse_error_code::zero_values });
            }

            pl.emplace_back(std::move(pp));
            return true;
        }

        static property_fn_return parse_margin(const std::string&, property_list& pl, const css_token_list& values)
        {
            std::array<bool, 4> is_auto{ false, false, false, false };
            std::array<css_length, 4> widths{ };

            // values could be up to 4 items.
            size_t count = 0;
            for(const auto& v : values) {
                // skip whitespace
                if(*v == css_token::id::whitespace) {
                    continue;
                }

                if(count >= 4) {
                    return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, v });
                }

                if(*v == css_token::id::ident && v->get_string_utf8() == "auto") {
                    is_auto[count] = true;
                } else {
                    auto l = convert_to_length_percentage(v);
                    if(l.has_value()) {
                        widths[count] = std::move(l.value());
                    } else {
                        return std::unexpected(l.error());
                    }
                }
                ++count;
            }
            
            if(count == 0) {
                return std::unexpected(prop_parse_error{ parse_error_code::zero_values });
            }

            std::array<margin_property, 4> props{
                margin_property(property_index::margin_top, css_side::top),
                margin_property(property_index::margin_right, css_side::right),
                margin_property(property_index::margin_bottom, css_side::bottom),
                margin_property(property_index::margin_left, css_side::left)
            };

            switch(count) {
                case 1: 
                    convert1<margin_property, bool, &margin_property::m_auto>(props, is_auto);
                    convert1<margin_property, css_length, &margin_property::m_width>(props, widths);
                    break;
                case 2:
                    convert2<margin_property, bool, &margin_property::m_auto>(props, is_auto);
                    convert2<margin_property, css_length, &margin_property::m_width>(props, widths);
                    break;
                case 3:
                    convert3<margin_property, bool, &margin_property::m_auto>(props, is_auto);
                    convert3<margin_property, css_length, &margin_property::m_width>(props, widths);
                    break;
                case 4:
                    convert4<margin_property, bool, &margin_property::m_auto>(props, is_auto);
                    convert4<margin_property, css_length, &margin_property::m_width>(props, widths);
                    break;
                default: break;
            }

            for(auto& p : props) {
                pl.emplace_back(std::make_unique<margin_property>(p));
            }

            return true;
        }

        static std::expected<css_color, prop_parse_error> parse_single_color(css_token_list::const_iterator& it, const css_token_list::const_iterator& end)
        {
            css_color cc;
            auto value = *it;
            if(*value == css_token::id::hash) {
                cc.set_hash(value->get_string_utf8());
            } else if(value->is_ident()) {
                const auto& color_name = value->get_string_utf8();
                if(color_name == "transparent") {
                    cc.set_rgba(0, 0, 0, 0);
                } else if(color_name == "currentColor") {
                    cc.set_use_current();
                } else if(css_color::get_color_by_name(color_name, cc)) {
                    // nothing needed
                } else if(css_color::get_color_by_system_name(color_name, cc)) {
                    // nothing needed
                } else {
                    return std::unexpected(prop_parse_error{ parse_error_code::unrecognised_identifier, value });
                }
            } else if(*value == css_token::id::function) {
                const auto& fn_name = value->get_string_utf8();
                if(fn_name == "contrast-color" || fn_name == "device-cmyk" 
                    || fn_name == "light-dark" || fn_name == "color-mix") {
                    return std::unexpected(prop_parse_error{ parse_error_code::unknown_function, 
                        fmt::format("not currently accepting {} color values.", fn_name) } );
                } else if(fn_name == "hsl" || fn_name == "hsla" || fn_name == "hwb" 
                    || fn_name == "lab" || fn_name == "lch" || fn_name == "oklab" 
                    || fn_name == "oklch" || fn_name == "alpha" || fn_name == "color") {
                    return std::unexpected(prop_parse_error{ parse_error_code::unknown_function, 
                        fmt::format("not currently accepting {} color values.", fn_name) } );
                } else if(fn_name == "rgb" || fn_name == "rgba") {
                    // parse modern and legacy style rgb values.
                    auto numbers = parse_token_list_to_numbers(it, end, true);
                    if(numbers.has_value()) {
                        if(numbers.value().size() >= 3) {
                            const float alpha{ numbers.value().size() > 3 ? static_cast<float>(numbers.value()[3]) : 1.0f };
                            cc.set_rgba(static_cast<float>(numbers.value()[0]), static_cast<float>(numbers.value()[1]), static_cast<float>(numbers.value()[2]), alpha);
                        }
                        // parse to rparens to close function
                        while(it != end && !(*it)->is(css_token::id::rparens)) {
                            // loop
                        }
                    } else {
                        return std::unexpected(numbers.error());
                    }
                } else {
                    return std::unexpected(prop_parse_error{ parse_error_code::unknown_function });
                }
            } else {
                return std::unexpected(prop_parse_error{ parse_error_code::unknown_color_value, value });
            }
            return cc;
        }

        static property_fn_return parse_color_property(property_list& pl, const css_token_list& values)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    pl.emplace_back(std::make_unique<color_property>(property_index::color, true));
                    return true;
                }
            } else {
                return std::unexpected(inherited.error());
            }

            std::optional<css_color> color;
            auto lc = parse_color(it, end, color, false);
            if(!lc.has_value()) {
                return std::unexpected(lc.error());
            }

            if(color.has_value()) {
                pl.emplace_back(std::make_unique<color_property>(property_index::color, color.value()));
            } else {
                return std::unexpected(prop_parse_error{ parse_error_code::unknown_color_value, *values.begin() });
            }
            return true;
        }

        static property_fn_return parse_border_radius(const std::string& name, property_list& props, const css_token_list& values)
        {
            std::array<css_length, 4> lengths_h;
            std::array<css_length, 4> lengths_v;

            if(name == "border-radius") {
                size_t count_h = 0;
                // <length-percentage [0,∞]>{1,4} [ / <length-percentage [0,∞]>{1,4} ]?
                auto it = values.cbegin();
                bool processing{ true };
                while(it != values.cend() && processing) {
                    auto value = *it++;

                    if(value->is(css_token::id::whitespace)) {
                        continue;
                    }

                    if(is_delimiter(value, "/")) {
                        processing = false;
                    } else {
                        auto l = convert_to_length_percentage(value);
                        if(l.has_value()) {
                            if(count_h >= 4) {
                                return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, value });
                            }
                            lengths_h[count_h++] = l.value();
                        } else {
                            return std::unexpected(l.error());
                        }
                    }
                }

                size_t count_v = 0;
                while(it != values.cend()) {
                    auto value = *it++;

                    if(value->is(css_token::id::whitespace)) {
                        continue;
                    }

                    auto l = convert_to_length_percentage(value);
                    if(l.has_value()) {
                        if(count_v >= 4) {
                            return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, value });
                        }
                        lengths_v[count_v++] = l.value();
                    } else {
                        return std::unexpected(l.error());
                    }
                }

                switch(count_v) {
                    case 0:
                        for(size_t n = 0; n != 4; ++n) {
                            lengths_v[n] = lengths_h[n];
                        }
                        break;
                    case 1: 
                        for(size_t n = 1; n != 4; ++n) {
                            lengths_v[n] = lengths_v[0];
                        }
                        break;
                    case 2: 
                        lengths_v[2] = lengths_v[0];
                        lengths_v[3] = lengths_v[1];
                        break;
                    case 3: 
                        lengths_v[3] = lengths_v[1];
                        break;
                }
                
                switch(count_h) {
                    case 0: 
                        spdlog::warn("no horizontal border-radius values supplied. Value will not be set.");
                        break;
                    case 1: 
                        for(size_t n = 1; n != 4; ++n) {
                            lengths_h[n] = lengths_h[0];
                        }
                        break;
                    case 2: 
                        lengths_h[2] = lengths_h[0];
                        lengths_h[3] = lengths_h[1];
                        break;
                    case 3: 
                        lengths_h[3] = lengths_h[1];
                        break;
                }

                if(count_h > 0) {
                    std::array<border_radius_property, 4> radii{
                        border_radius_property{ property_index::border_top_left_radius },
                        border_radius_property{ property_index::border_top_right_radius },
                        border_radius_property{ property_index::border_bottom_right_radius },
                        border_radius_property{ property_index::border_bottom_left_radius },
                    };
                    
                    convert4<border_radius_property, css_length, &border_radius_property::m_length_h>(radii, lengths_h);
                    convert4<border_radius_property, css_length, &border_radius_property::m_length_v>(radii, lengths_v);

                    for(const auto& r : radii) {
                        props.emplace_back(std::make_unique<border_radius_property>(r));
                    }
                }
            } else {
                // <length-percentage [0,∞]>{1,2}
                std::vector<css_length> lengths;
                for(const auto& v : values) {
                    if(v->is(css_token::id::whitespace)) {
                        continue;
                    }

                    auto l = convert_to_length_percentage(v);
                    if(l.has_value()) {
                        lengths.emplace_back(l.value());
                    } else {
                        return std::unexpected(prop_parse_error{ parse_error_code::length_or_percentage_expected, v });
                    }

                    if(lengths.size() > 2) {
                        break;
                    }
                }

                if(lengths.empty()) {
                    return std::unexpected(prop_parse_error{ parse_error_code::zero_values, values[0] });
                } else if(lengths.size() == 1) {
                    lengths.emplace_back(lengths[0]);
                }

                if(name == "border-top-left-radius") {
                    props.emplace_back(std::make_unique<border_radius_property>(property_index::border_top_left_radius, lengths[0], lengths[1]));
                } else if(name == "border-top-right-radius") {
                    props.emplace_back(std::make_unique<border_radius_property>(property_index::border_top_right_radius, lengths[0], lengths[1]));
                } else if(name == "border-bottom-left-radius") {
                    props.emplace_back(std::make_unique<border_radius_property>(property_index::border_bottom_right_radius, lengths[0], lengths[1]));
                } else if(name == "border-bottom-right-radius") {
                    props.emplace_back(std::make_unique<border_radius_property>(property_index::border_bottom_left_radius, lengths[0], lengths[1]));
                }
            }
            return true;
        }

        static property_fn_return parse_border_style(property_list& pl, const css_token_list& values, css_side side)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    if(side == css_side::top) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, true));
                    } else if(side == css_side::right) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, true));
                    } else if(side == css_side::bottom) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, true));
                    } else if(side == css_side::left) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, true));
                    } else {
                        return std::unexpected(prop_parse_error{ 
                            parse_error_code::unexpected_side_value,
                            fmt::format("programming bug side passed in is invalid. {}", static_cast<unsigned>(side))
                        });
                    }
                    return true;
                }
            } else {
                return std::unexpected(inherited.error());
            }

            std::optional<css_line_style> style;
            auto ls = parse_line_style(it, end, style);
            if(!ls.has_value()) {
                return std::unexpected(ls.error());
            }

            if(style.has_value()) {
                const auto& s = style.value();
                if(side == css_side::top) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, s));
                } else if(side == css_side::right) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, s));
                } else if(side == css_side::bottom) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, s));
                } else if(side == css_side::left) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, s));
                } else {
                    return false;
                }
            }

            return true;
        }

        static property_fn_return parse_border_width(property_list& pl, const css_token_list& values, css_side side)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    if(side == css_side::top) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, true));
                    } else if(side == css_side::right) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, true));
                    } else if(side == css_side::bottom) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, true));
                    } else if(side == css_side::left) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, true));
                    } else {
                        return std::unexpected(prop_parse_error{ 
                            parse_error_code::unexpected_side_value,
                            fmt::format("programming bug side passed in is invalid. {}", static_cast<unsigned>(side))
                        });
                    }
                    return true;
                }
            } else {
                return std::unexpected(inherited.error());
            }

            std::optional<css_length> width;
            auto ls = parse_line_width(it, end, width);
            if(!ls.has_value()) {
                return std::unexpected(ls.error());
            }

            if(width.has_value()) {
                const auto& w = width.value();
                if(side == css_side::top) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, w));
                } else if(side == css_side::right) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, w));
                } else if(side == css_side::bottom) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, w));
                } else if(side == css_side::left) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, w));
                } else {
                    return false;
                }
            }

            return true;
        }

        static property_fn_return parse_color_value(property_list& pl, const css_token_list& values, property_index index)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    pl.emplace_back(std::make_unique<color_property>(index, true));
                    return true;
                }
            } else {
                return std::unexpected(inherited.error());
            }

            std::optional<css_color> color;
            auto lc = parse_color(it, end, color);
            if(!lc.has_value()) {
                return std::unexpected(lc.error());
            }

            if(color.has_value()) {
                const auto& c = color.value();
                pl.emplace_back(std::make_unique<color_property>(index, c));
                return true;
            }
            return false;
        }

        static property_fn_return parse_border_property(property_list& pl, const css_token_list& values, css_side side)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    // inherit keyword detected.
                    if(side == css_side::none || side == css_side::top) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, true));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, true));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, true));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, true));
                    }

                    if(side == css_side::none || side == css_side::top) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, true));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, true));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, true));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, true));
                    }

                    if(side == css_side::none || side == css_side::top) {
                        pl.emplace_back(std::make_unique<color_property>(property_index::border_top_color, true));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.emplace_back(std::make_unique<color_property>(property_index::border_right_color, true));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.emplace_back(std::make_unique<color_property>(property_index::border_bottom_color, true));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.emplace_back(std::make_unique<color_property>(property_index::border_left_color, true));
                    }
                    return true;
                }
            } else {
                return std::unexpected(inherited.error());
            }

            std::optional<css_length> width;
            std::optional<css_line_style> style;
            std::optional<css_color> color;

            auto lw  = parse_line_width(it, end, width);
            if(!lw.has_value()) {
                return std::unexpected(lw.error());
            }

            auto ls = parse_line_style(it, end, style);
            if(!ls.has_value()) {
                return std::unexpected(ls.error());
            }

            auto lc = parse_color(it, end, color);
            if(!lc.has_value()) {
                return std::unexpected(lc.error());
            }

            if(width.has_value()) {
                const auto& w = width.value();
                if(side == css_side::none || side == css_side::top) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, w));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, w));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, w));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, w));
                }
            }

            if(style.has_value()) {
                const auto& s = style.value();
                if(side == css_side::none || side == css_side::top) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, s));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, s));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, s));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, s));
                }
            }

            if(color.has_value()) {
                const auto& c = color.value();
                if(side == css_side::none || side == css_side::top) {
                    pl.emplace_back(std::make_unique<color_property>(property_index::border_top_color, c));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.emplace_back(std::make_unique<color_property>(property_index::border_right_color, c));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.emplace_back(std::make_unique<color_property>(property_index::border_bottom_color, c));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.emplace_back(std::make_unique<color_property>(property_index::border_left_color, c));
                }
            }

            return true;
        }

        static property_fn_return parse_border_style_all(const std::string&, property_list& pl, const css_token_list& values)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, true));
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, true));
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, true));
                    pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, true));
                }
            }

            std::array<css_line_style, 4> line_styles;

            size_t count = 0;
            while(it != end) {
                std::optional<css_line_style> style;
                auto ls = parse_line_style(it, end, style, false);

                if(count >= 4) {
                    return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, *it });
                }

                if(ls.has_value()) {
                    line_styles[count++] = style.value();
                } else {

                }
            }

            if(count == 0) {
                return std::unexpected(prop_parse_error{ parse_error_code::zero_values, values.front() });
            } else if(count == 1) {
                // 0 -> sets top=0, right=0, bottom=0, left=0
                line_styles[1] = line_styles[2] = line_styles[3] = line_styles[0];
            } else if(count == 2) {
                // 0 1 -> sets top=0, right=1, bottom=0, left=1
                line_styles[2] = line_styles[0];
                line_styles[3] = line_styles[1];
            } else if(count == 3) {
                // 0 1 2 -> sets top=0, right=1, bottom=2, left=1
                line_styles[3] = line_styles[1];
            }
            // 0 1 2 3 as is
            pl.emplace_back(std::make_unique<line_style_property>(property_index::border_top_style, line_styles[0]));
            pl.emplace_back(std::make_unique<line_style_property>(property_index::border_right_style, line_styles[1]));
            pl.emplace_back(std::make_unique<line_style_property>(property_index::border_bottom_style, line_styles[2]));
            pl.emplace_back(std::make_unique<line_style_property>(property_index::border_left_style, line_styles[3]));
            return true;
        }

        static property_fn_return parse_border_width_all(const std::string&, property_list& pl, const css_token_list& values)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, true));
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, true));
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, true));
                    pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, true));
                }
            }

            std::array<css_length, 4> line_widths;

            size_t count = 0;
            while(it != end) {
                std::optional<css_length> width;
                (void) parse_line_width(it, end, width, false);

                if(count >= 4) {
                    return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, *it });
                }

                if(width.has_value()) {
                    line_widths[count++] = width.value();
                }
            }

            if(count == 0) {
                return std::unexpected(prop_parse_error{ parse_error_code::zero_values, values.front() });
            } else if(count == 1) {
                // 0 -> sets top=0, right=0, bottom=0, left=0
                line_widths[1] = line_widths[2] = line_widths[3] = line_widths[0];
            } else if(count == 2) {
                // 0 1 -> sets top=0, right=1, bottom=0, left=1
                line_widths[2] = line_widths[0];
                line_widths[3] = line_widths[1];
            } else if(count == 3) {
                // 0 1 2 -> sets top=0, right=1, bottom=2, left=1
                line_widths[3] = line_widths[1];
            }
            // 0 1 2 3 as is
            pl.emplace_back(std::make_unique<width_property>(property_index::border_top_width, line_widths[0]));
            pl.emplace_back(std::make_unique<width_property>(property_index::border_right_width, line_widths[1]));
            pl.emplace_back(std::make_unique<width_property>(property_index::border_bottom_width, line_widths[2]));
            pl.emplace_back(std::make_unique<width_property>(property_index::border_left_width, line_widths[3]));
            return true;
        }

        static property_fn_return parse_color_list(property_list& pl, 
            const css_token_list& values, 
            const std::vector<property_index>& indicies, 
            decltype(remap4_fn<css_color>) remap_fn)
        {
            auto it{ values.cbegin() };
            auto end{ values.cend() };

            auto inherited{ is_inherited(it, end, true) };
            if(inherited.has_value()) {
                auto inherit{ inherited.value() };
                if(inherit != end) {
                    for(auto& index : indicies) {
                        pl.emplace_back(std::make_unique<color_property>(index, true));
                    }
                }
            }

            std::vector<css_color> colors;
            bool finished{ false };
            while(it != end && !finished) {
                std::optional<css_color> bc;
                auto pc = parse_color(it, end, bc, false);
                if(pc.has_value()) {

                } else {
                    return std::unexpected(prop_parse_error{ parse_error_code::unknown_color_value, *it });
                }

                if(colors.size() >= indicies.size()) {
                    return std::unexpected(prop_parse_error{ parse_error_code::too_many_values, *it });
                }

                if(bc.has_value()) {
                    colors.emplace_back(bc.value());
                } else {

                }
            }

            std::vector<css_color> converted_colors;
            auto err = remap_fn(converted_colors, colors);
            if(!err.has_value()) {
                return std::unexpected(err.error());
            }

            if(converted_colors.size() != indicies.size()) {
                return std::unexpected(prop_parse_error{ parse_error_code::internal_error, 
                fmt::format("Inconsistent internal state, expected converted_colors.size({}) == indicies.size({})", 
                    converted_colors.size(), 
                    indicies.size()) });
            }
             
            for(size_t n = 0; n != indicies.size(); ++n) {
                pl.emplace_back(std::make_unique<color_property>(indicies[n], converted_colors[n]));
            }
            return true;
        }

//         static void parse_bg_position(bg_layer& layer, css_token_list::const_iterator& it, const css_token_list::const_iterator& end)
//         {
//             // <bg-position> = [
//             //   [ left | center | right | top | bottom | <length-percentage> ]
//             // |
//             //   [ left | center | right | <length-percentage> ]
//             //   [ top | center | bottom | <length-percentage> ]
//             // |
//             //   [ center | [ left | right ] <length-percentage>? ] &&
//             //   [ center | [ top | bottom ] <length-percentage>? ]
//             // ]
//             std::array<side, 2> anchor{ side::top, side::left };
//             std::array<css_length, 2> offset;
//             offset[0].set_number(css_number::from_percent(0));
//             offset[1].set_number(css_number::from_percent(0));

//             bool has_one_value{ false };

//             std::string ident;
//             if(is_ident(*it, ident)) {
//                 auto xside = magic_enum::enum_cast<side>(ident);
//                 if(xside.has_value()) {
//                     anchor[0] = xside.value();
//                     has_one_value = true;
//                 }
//                 if(++it == end) {
//                     goto end_bg_position;
//                 }
//             }
//             if(parse_single_length(offset[0], *it)) {
//                 has_one_value = true;
//                 if(++it == end) {
//                     goto end_bg_position;
//                 }
//             }
//             if(is_ident(*it, ident)) {
//                 auto xside = magic_enum::enum_cast<side>(ident);
//                 if(xside.has_value()) {
//                     has_one_value = true;
//                     anchor[1] = xside.value();
//                 }
//                 if(++it == end) {
//                     goto end_bg_position;
//                 }
//             }
//             if(parse_single_length(offset[1], *it)) {
//                 has_one_value = true;
//                 if(++it == end) {
//                     goto end_bg_position;
//                 }
//             }

//             end_bg_position:
//             if(has_one_value) {
//                 layer.m_position_anchor = anchor;
//                 layer.m_position_offset = offset;
//             }
//         }

//         void parse_color_stops(linear_gradient_ptr gradient, css_token_list::const_iterator& it, const css_token_list::const_iterator& end)
//         {
//             // <css_color-stop-list> = <linear-css_color-stop> , [ <linear-css_color-hint>? , <linear-css_color-stop> ]#?
//             // <linear-css_color-stop> = <css_color> <length-percentage>?
//             // <linear-css_color-hint> = <length-percentage>

//             std::vector<color_stop> color_stop_list;
            
//             enum class cs_state { sColor, sLength, sComma1, sHint, sEnd } state = cs_state::sColor;

//             while(it != end && state != cs_state::sEnd) {
//                 switch(state) {
//                     case cs_state::sColor: {
//                         css_color cc;
//                         if(parse_single_color(cc, *it)) {
//                             ++it;
//                             state = cs_state::sLength;
//                             color_stop_list.emplace_back(color_stop{ cc });
//                         } else {
//                             state = cs_state::sEnd;
//                         }
//                         break;
//                     }
//                     case cs_state::sLength: {
//                         css_length ll;
//                         if(parse_single_length(ll, *it)) {
//                             ++it;
//                             color_stop_list.back().m_length = ll;
//                             state = cs_state::sHint;
//                         } else {
//                             state = cs_state::sComma1;
//                         }
//                         break;
//                     }
//                     case cs_state::sComma1:
//                         if(is_comma(*it)) {
//                             ++it;
//                         }
//                         state = cs_state::sColor;
//                         break;
//                     case cs_state::sHint: {
//                         css_length hint;
//                         if(parse_single_length(hint, *it)) {
//                             ++it;
//                             color_stop_list.back().m_hint = hint;
//                         } else {
//                             state = cs_state::sComma1;
//                         }
//                         break;
//                     }
//                     case cs_state::sEnd:
//                         break;
//                 }
//             }

//             if(color_stop_list.empty()) {
//                 throw prop_parse_error("Expected at least one color stop in linear-gradient");
//             }
//             for(auto& cs : color_stop_list) {
//                 gradient->add_colorstop(cs);
//             }
//         }

//         bool parse_linear_gradient(bg_layer& layer, const css_token_list& values, bool repeating = false)
//         {
//             // <linear-gradient-syntax> = [ <angle> | <zero> | to <side-or-corner> ]? , <css_color-stop-list>
//             // <side-or-corner> = [left | right] || [top | bottom]
//             bool expect_comma{ false };
//             auto it{ values.cbegin() };
//             css_angle angle;

//             auto gradient = std::make_shared<linear_gradient>();
//             gradient->set_repeating(repeating);

//             css_number n;
//             std::string ident;
//             if(is_angle(*it, angle)) {
//                 gradient->set_angle(angle);
//                 expect_comma = true;
//                 ++it;
//             } else if(is_number(*it, n) && n == 0) {
//                 angle.m_angle = 0;
//                 gradient->set_angle(angle);
//                 expect_comma = true;
//                 ++it;
//             } else if(is_ident(*it, ident) && ident == "to") {
//                 expect_comma = true;
//                 ++it;

//                 side direction{ side::top };
//                 while(is_ident(*it, ident)) {
//                     if(ident == "top") {
//                         direction |= side::top;
//                     } else if(ident == "left") {
//                         direction |= side::left;
//                     } else if(ident == "bottom") {
//                         direction |= side::bottom;
//                     } else if(ident == "right") {
//                         direction |= side::right;
//                     } else {
//                         break;
//                     }
//                     ++it;
//                 }

//                 switch(magic_enum::enum_integer(direction)) {
//                     case 1: // top
//                         angle.m_angle = 0;
//                         break;
//                     case 2: // right
//                         angle.m_angle = 90;
//                         break;
//                     case 3: // top-right
//                         angle.m_angle = 45;
//                         break;
//                     case 4: // bottom
//                         angle.m_angle = 180;
//                         break;
//                     case 6: // bottom-right
//                         angle.m_angle = 135;
//                         break;
//                     case 8: // left
//                         angle.m_angle = 270;
//                         break;
//                     case 9: // top-left
//                         angle.m_angle = 315;
//                         break;
//                     case 12: // bottom-left
//                         angle.m_angle = 225;
//                         break;
//                     default:
//                         spdlog::warn("Invalid direction given while parsing linear gradient.");
//                         break;
//                 }
//             }

//             // Comma is optional if the first part of the declaraction wasn't given.
//             if(expect_comma) {
//                 if(is_comma(*it)) {
//                     ++it;
//                 } else {
//                     spdlog::warn("expected a comma while parsing linear gradient definition. Found {}", *it);
//                 }
//             }

//             gradient->set_angle(angle);

//             parse_color_stops(gradient, it, values.cend());
//             layer.m_image.m_linear_gradient = gradient;
//             return true;
//         }

//         static void parse_bg_image(bg_layer& layer, css_token_list::const_iterator& it, const css_token_list::const_iterator&)
//         {
//             // <bg-image> = <image> | none
//             std::string ident;
//             if(is_ident(*it, ident) && ident == "none") {
//                 ++it;
//             } else if(is_url(*it)) {
//                 ++it;
//             } else if(std::holds_alternative<css_function_ptr>(*it)) {
//                 // <linear-gradient()> | <repeating-linear-gradient()> | <radial-gradient()> | <repeating-radial-gradient()>
//                 auto fnp = std::get<css_function_ptr>(*it);
//                 if(fnp->name == "linear-gradient") {
//                     ++it;
//                     parse_linear_gradient(layer, fnp->value);
//                 } else if(fnp->name == "repeating-linear-gradient") {
//                     ++it;
//                     parse_linear_gradient(layer, fnp->value, true);
//                 } else if(fnp->name == "radial-gradient") {
//                     ++it;
//                     //parse_radial_gradient(layer, fnp->value);
//                 } else if(fnp->name == "repeating-radial-gradient") {
//                     ++it;
//                     //parse_repeat_radial_gradient(layer, fnp->value);
//                 } else {
//                     spdlog::warn("Unknown function name, expected gradient type while parsing background image.");
//                 }
//             }
//         }

//         static void parse_bg_layer(property& p, css_token_list::const_iterator& it, const css_token_list::const_iterator& end)
//         {
//             // <bg-layer> = <bg-image> || <bg-position> [ / <bg-size> ]? || <repeat-style> || <attachment> || <visual-box>
//             // <final-bg-layer> =  <bg-image> || <bg-position> [ / <bg-size> ]? || <repeat-style> || <attachment> || <visual-box> || <'background-css_color'>
//             bg_layer layer;
//             parse_bg_image(layer, it, end);
//             if(it != end) {
//                 parse_bg_position(layer, it, end);
//                 // XXX more background layer parsing here.
//             }

//             p.add_bg_layer(layer);
//         }

//         static void parse_background(const std::string& name, property& p, const css_token_list& values)
//         {
//             // <bg-layer>#? , <final-bg-layer>
//             (void) name;
//             (void) values;

//             auto it = values.cbegin();
//             parse_bg_layer(p, it, values.cend());
//             if(is_comma(*it)) {
//                 ++it;
//                 parse_bg_layer(p, it, values.cend());
//             }
//         }

        bool parse_property(property_list& p, const std::string& name, const css_token_list& values, bool important)
        {
            (void) important;

            auto ret_val = property_registrar::execute(name, p, values);
            if(!ret_val.has_value()) {
                auto err = ret_val.error();
                std::string tok_str;
                std::string tok_row_col;
                if(err.m_token) {
                    tok_row_col = fmt::format("line:{}; col:{}; ", err.m_token->row(), err.m_token->column());
                    tok_str = fmt::format(" ({})", err.m_token->to_string());
                }

                if(!err.m_msg.empty()) {
                    spdlog::error("{}{}{}", tok_row_col, err.m_msg, tok_str);
                } else {
                    spdlog::error("{}{}{}", tok_row_col, parse_error_diagnostic_error[static_cast<int>(err.m_code)], tok_str);
                }
                return false;
            }
            return true;
        }
    }
}

void test_valid_value(std::string_view prop, std::string_view value, bool result = true, std::size_t count = 1)
{
    css::parse::property_list p;
    auto values = css::css_tokenizer(value);
    EXPECT_EQ(css::parse::parse_property(p, std::string{ prop }, values, false), result);
    EXPECT_EQ(p.size(), count);
}

TEST(css_property_parse_tests, color_tests)
{
    test_valid_value("color", "currentColor");
    test_valid_value("color", "  currentColor");
    test_valid_value("color", "  currentColor  ");
    test_valid_value("color", "transparent");
    test_valid_value("color", "red");
    test_valid_value("color", "magenta");
    test_valid_value("color", "#234");
    test_valid_value("color", "#FEDCBA");
    test_valid_value("color", "rgb(2, 3, 4)");
    test_valid_value("color", "rgb(100%, 0%, 0%)");
    test_valid_value("color", "rgba(2, 3, 4, 0.5)");
    test_valid_value("color", "rgba(2, 3, 4, 50%)");
    // test_valid_value("color", "hsl(120, 100%, 50%)");
    // test_valid_value("color", "hsla(120, 100%, 50%, 0.25)");
    test_valid_value("color", "rgb(-2, 3, 4)");
    test_valid_value("color", "rgb(100, 200, 300)");
    test_valid_value("color", "rgb(20, 10, 0, -10)");
    test_valid_value("color", "rgb(100%, 200%, 300%)");
    // test_valid_value("color", "light-dark(black, white)");
    test_valid_value("color", "inherit");
    test_valid_value("color", "inherit inherit", false, 0);
}

TEST(css_property_parse_tests, margin_tests)
{
    struct test_set{ std::string tokstr; std::string pname; bool result; size_t pcount; };

    std::vector<test_set> tests{
        { "3px", "margin-top", true, 1 },
        { "1%", "margin-left", true, 1 },
        { "0", "margin-bottom", true, 1 },
        { "auto", "margin-right", true, 1 },
        { "0 100 200 5", "margin", false, 0 },
        { "0 100px 200px 5px", "margin", true, 4 },
        { "20% ", "margin", true, 4 },
        { "20% 10%", "margin", true, 4 },
        { "20% 10% 10%", "margin", true, 4 },
        { "20% 10% 10% 10%", "margin", true, 4 },
        { " ", "margin", false, 0 },
        { " ", "margin-top", false, 0 },
        { "1pt", "margin-xyzzy", true, 0 },
        { "", "margin", false, 0 },
        { "", "margin-top", false, 0 },
        { "1px 2px 3px 4px temp", "margin", false, 0 },
        { "1px 2px 3px auto 6px", "margin", false, 0 },
        { "1px 2px 3px auto    ", "margin", true, 4},
        { "1px 2px 3px auto auto    ", "margin", false, 0},
        { "auto    ", "margin-top", true, 1 },
        { "   auto    ", "margin-bottom", true, 1 },
    };

    for(const auto& t : tests) {
        css::parse::property_list p;
        auto values = css::css_tokenizer(t.tokstr);
        EXPECT_EQ(css::parse::parse_property(p, t.pname, values, false), t.result);
        EXPECT_EQ(p.size(), t.pcount);
    }

    css::parse::property_list p;
    auto values = css::css_tokenizer("auto");
    EXPECT_EQ(css::parse::parse_property(p, "margin", values, false), true);
    EXPECT_EQ(p.size(), 4);
    auto mp = static_cast<css::margin_property*>(p.back().get());
    EXPECT_EQ(mp->m_auto, true);
}

TEST(css_property_parse_tests, border_radius_tests)
{
    test_valid_value("border-top-left-radius", "2px");
    test_valid_value("border-top-left-radius", "  2px");
    test_valid_value("border-top-left-radius", "2px  ");
    test_valid_value("border-top-left-radius", "  2px  ");
    test_valid_value("border-top-left-radius", "  2px 1px  ");
    test_valid_value("border-top-right-radius", "  2px 1px  ");
    test_valid_value("border-bottom-right-radius", "  2px 1px  ");
    test_valid_value("border-bottom-left-radius", "  2px 1px  ");
    
    test_valid_value("border-radius", "0", true, 4);
    test_valid_value("border-radius", "1", false, 0);
    test_valid_value("border-radius", "10px", true, 4);
    test_valid_value("border-radius", "  10px", true, 4);
    test_valid_value("border-radius", "  10px  ", true, 4);
    test_valid_value("border-radius", "1% 2%", true, 4);
    test_valid_value("border-radius", "1% 2% 3%", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4%", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4% 1pt", false, 0);
    test_valid_value("border-radius", "1% 2% 3% 4% / ", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4% / 1px  ", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4% / 1px 2px ", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4% / 1px 2px 3px ", true, 4);
    test_valid_value("border-radius", "1% 2% 3% 4% / 1px 2px 3px 4px ", true, 4);
    test_valid_value("border-radius", "10px / 1px 2px 3px 4px 5px", false, 0);
    test_valid_value("border-radius", "1px/1px", true, 4);
    test_valid_value("border-radius", "1px/1px 2px", true, 4);
}
