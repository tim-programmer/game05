#include <array>
#include <expected>
#include <ranges>

#include <magic_enum/magic_enum_all.hpp>
#include <gtest/gtest.h>

#include "css_tokenizer.h"
#include "css_parser.h"
#include "css_property_parser.h"

#include "css_styles.h"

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
        /// @brief Expected the next token to be a comma.
        comma_expected,
        /// @brief Expected at least one declaration, but the list was empty.
        empty_declaration,
        /// @brief A semantic error occurred, suggest prodviding a more useful error message.
        semantic_error,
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
        "Expected the next token to be a comma.",
        "Expected at least one declaration, but the list was empty.",
        "A semantic error occurred",
    };

    struct parse_error {
        explicit parse_error(parse_error_code code) : m_code(code) {}
        explicit parse_error(parse_error_code code, const std::string& msg, const css_token_ptr& p = {}) : m_code(code), m_msg(msg), m_token(p) {}
        explicit parse_error(parse_error_code code, const css_token_ptr& p) : m_code(code), m_token(p) {}
        parse_error_code m_code{ parse_error_code::none };
        std::string m_msg;
        css_token_ptr m_token;
    };

    enum class css_side { none, top, right, bottom, left };

    enum class css_corner{ none, top_left, top_right, bottom_right, bottom_left };

    template<typename T> 
    std::expected<bool, parse_error> remap4_fn(std::vector<T>& lhs, const std::vector<T>& rhs)
    {
        auto rhs_copy = rhs;
        if(rhs.size() == 0) {
            return std::unexpected(parse_error{ parse_error_code::zero_values });
        }
        if(rhs.size() > 4) {
            return std::unexpected(parse_error{ parse_error_code::too_many_values });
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
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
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
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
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
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context& ctx, element_configuration& used) noexcept override {
            size_t array_index{ 0 };
            switch(index()) {
                case property_index::border_top_left_radius:        array_index = 0; break;
                case property_index::border_top_right_radius:       array_index = 1; break;
                case property_index::border_bottom_right_radius:    array_index = 2; break;
                case property_index::border_bottom_left_radius:     array_index = 3; break;
                default: log_throw("Invalid property index in border radius: {}", static_cast<unsigned>(index()));
            }
            used.m_border_radius_h[array_index] = m_length_h.usedValue(ctx);
            used.m_border_radius_v[array_index] = m_length_v.usedValue(ctx);
        }
        css_length m_length_h;
        css_length m_length_v;
    };

    struct line_style_property : public property
    {
        explicit line_style_property(property_index index ) : property(index) {}
        explicit line_style_property(property_index index, bool inherit) : property(index), m_inherit(inherit) {}
        explicit line_style_property(property_index index, css_line_style style) : property(index), m_style(style) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        css_line_style m_style;
        bool m_inherit{ false };
    };

    struct width_property : public property
    {
        explicit width_property(property_index index) : property(index) {}
        explicit width_property(property_index index, bool inherit) : property(index), m_inherit(inherit) {}
        explicit width_property(property_index index, const css_length& width) : property(index), m_width(width) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context& ctx, element_configuration& used) noexcept override {
            size_t array_index{ 0 };
            switch(index()) {
                case property_index::border_top_width:      array_index = 0; break;
                case property_index::border_right_width:    array_index = 1; break;
                case property_index::border_bottom_width:   array_index = 2; break;
                case property_index::border_left_width:     array_index = 3; break;
                default: log_throw("Invalid property index in border radius: {}", static_cast<unsigned>(index()));
            }
            used.m_border[array_index] = static_cast<float>(m_width.usedValue(ctx));
        }
        css_length m_width;
        bool m_inherit{ false };
    };

    struct bkgnd_image_property : public property 
    {
        explicit bkgnd_image_property(property_index index) : property(index) {}
        bkgnd_image_property(bkgnd_image_property&& image) = default;
        bkgnd_image_property& operator=(bkgnd_image_property&& image) = default;
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_image> m_images;
    };

    struct css_bkgnd_position
    {
        enum class anchor{ left, center, right, top, bottom };
        anchor m_anchor;
        css_length m_offset;
    };

    struct bkgnd_position_property : public property
    {
        explicit bkgnd_position_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<std::pair<css_bkgnd_position, css_bkgnd_position>> m_pos;
    };

    struct bkgnd_color_property : public property
    {
        explicit bkgnd_color_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_color> m_color;
    };

    struct bkgnd_repeat_property : public property
    {
        enum class bkgnd_repeat { no_repeat, repeat, space, round };
        explicit bkgnd_repeat_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<std::pair<bkgnd_repeat, bkgnd_repeat>> m_repeat;
    };

    struct bkgnd_attachment_property : public property
    {
        enum class attach { scroll, fixed, local };
        explicit bkgnd_attachment_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<attach> m_attach;
    };

    struct bkgnd_origin_property : public property
    {
        explicit bkgnd_origin_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_box_edge> m_origin_box;
    };

    struct css_bkgnd_size 
    {
        std::array<css_length, 2> m_length;
        bool m_cover{ false };
        bool m_contain{ false };
    };

    struct bkgnd_size_property : public property
    {
        explicit bkgnd_size_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_bkgnd_size> m_size;
    };

    struct bkgnd_clip_property : public property
    {
        explicit bkgnd_clip_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_box_edge> m_clip_box;
    };

    struct css_shadow
    {
        // 0 = horizontal offset
        // 1 = vertical offset
        // 2 = blur radius
        // 3 = spread radius
        std::array<css_length, 4> m_params;
        // css_length m_hoffset;
        // css_length m_voffset;
        // css_length m_blur_radius;
        // css_length m_spread_radius;
        css_color m_color;
        bool m_inset{ false };
    };

    struct box_shadow_property : public property
    {
        explicit box_shadow_property(property_index index) : property(index) {}
        void computedValue(const property_context&) noexcept override {}
        void usedValue(const property_context&, element_configuration&) noexcept override {}
        std::vector<css_shadow> m_shadows;
    };

    namespace parse {

        using property_fn_return          = std::expected<bool, parse_error>;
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

        static std::expected<css_side, parse_error> find_side(std::string_view name);
        [[maybe_unused]] static std::expected<css_corner, parse_error> find_corner(std::string_view name);
        // [[maybe_unused]] static std::expected<css_length, parse_error> convert_to_length(const css_token_ptr& p);
        static std::expected<bool, parse_error> convert_to_length_percentage(const css_token_ptr& p, css_length&, bool error_on_failure = true);
        static std::expected<bool, parse_error> parse_single_color(css_token_list::const_iterator& it, const css_token_list::const_iterator& end, css_color& color, bool error_on_failure = true);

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
        static property_fn_return parse_background(const std::string& name, property_list& pl, const css_token_list& values);
        static property_fn_return parse_background_image(const std::string& name, property_list& pl, const css_token_list& values);
        static property_fn_return parse_box_shadow(const std::string& name, property_list& pl, const css_token_list& values);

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
                auto side{ css_side::none };
                if(name != "border") {
                    auto sv = find_side(name);
                    if(!sv.has_value()) {
                        return std::unexpected(sv.error());
                    } else {
                        side = sv.value();
                    }
                }
                return parse_border_property(pl, values, side);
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

        property_registrar prop_bkgnd{ { "background" }, parse_background };
        property_registrar prop_bkgnd_image{ { "background-image" }, parse_background_image };

        property_registrar prop_box_shadow( { "box-shadow" }, parse_box_shadow );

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
         * @return parse_error if the string was invalid.
         */
        static std::expected<css_side, parse_error> find_side(std::string_view name)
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
            return std::unexpected(parse_error{ 
                parse_error_code::unexpected_side_value,
                std::format("Unable to determine side from property name: '{}'", name)
            });
        }

        /**
         * @brief Find a corner name in a given string value.
         * @param[in] name Thee property name to convert to a corner value.
         * @return css_corner if the string was converted to a corner.
         * @return parse_error if the string was invalid.
         */
        static std::expected<css_corner, parse_error> find_corner(std::string_view name)
        {
            if(name.contains("top-left")) {
                return css_corner::top_left;
            } else if(name.contains("top-right")) {
                return css_corner::top_left;
            } else if(name.contains("bottom-right")) {
                return css_corner::bottom_right;
            } else if(name.contains("bottom-left")) {
                return css_corner::bottom_left;
            }
            return std::unexpected(parse_error{ 
                parse_error_code::unexpected_corner_value,
                std::format("Unable to determine corner from property name: '{}'", name)
            });
        }

        static std::expected<bool, parse_error> parse_line_width(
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
                    css_length w;
                    auto result = convert_to_length_percentage(value, w);
                    if(result.has_value()) {
                        width = w;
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

        static std::expected<bool, parse_error> parse_line_style(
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
                        return std::unexpected(parse_error{ parse_error_code::unexpected_identifier, value });
                    }
                } else {
                    if(!forgiving) {
                        return std::unexpected(parse_error{ parse_error_code::unexpected_token, value });
                    }
                }
            }
            return false;
        }


        static std::expected<bool, parse_error> parse_color(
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

                css_color parsed_color;
                auto scolor = parse_single_color(it, end, parsed_color);
                if(scolor.has_value() && scolor.value()) {
                      color = parsed_color;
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

        static bool is_comma(const css_token_ptr& value) 
        {
            return value->is(css_token::id::comma);
        }

        static bool is_angle(const css_token_ptr& value, css_angle& angle)
        {
            if(value->is(css_token::id::dimension)) {
                const auto& angle_str = value->get_string_utf8();
                angle.m_angle = value->numeric_value();
                if(angle_str == "deg") {
                    angle.m_units = css_angle::units::degrees;
                } else if(angle_str == "rad") {
                    angle.m_units = css_angle::units::radians;
                } else if(angle_str == "grad") {
                    angle.m_units = css_angle::units::gradians;
                } else if(angle_str == "turn") {
                    angle.m_units = css_angle::units::turns;
                } else {
                    return false;
                }
                return true;
            }
            return false;
        }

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

        static std::expected<bool, parse_error> convert_to_length_percentage(const css_token_ptr& p, css_length& length, bool error_on_failure)
        {
            if(*p == css_token::id::number) {
                if(core::not_equal(p->numeric_value(), static_cast<css_token::numeric_type>(0))) {
                    return std::unexpected(parse_error{ parse_error_code::non_zero_number } );
                }
                length.set_value(0).set_unit(css_length::unit::none);
                return true;
            } else if(*p == css_token::id::dimension) {
                const css_length::unit u = css_length::convert_unit_string(p->get_string_utf8());
                length.set_value(p->numeric_value()).set_unit(u);
                return true;
            } else if(*p == css_token::id::percentage) {
                length.set_percentage_value(p->numeric_value());
                return true;
            }
            if(error_on_failure) {
                return std::unexpected(parse_error{ parse_error_code::length_or_percentage_expected });
            }
            return false;
        }

        static std::expected<css_side, parse_error> convert_to_side(const std::string& side_str)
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
            return std::unexpected(parse_error{ parse_error_code::unexpected_side_value, 
                std::format("Unexpected side value in string '{}'", side_str) });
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
        std::expected<css_token_list::const_iterator, parse_error> is_inherited(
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
                    return std::unexpected(parse_error{ parse_error_code::one_value_expected, v });
                }
                ++it;
            }
            if(count == 0) {
                // not found
                return end;
            } else if(single && count != 1) {
                return std::unexpected(parse_error{ parse_error_code::one_value_expected, *first_instance });
            }
            return first_instance;
        }

        /// @brief Simple helper function to consume any whitespace tokens in the input stream.
        /// @param[in,out] it Current token stream iterator.
        /// @param end End of token stream iterator.
        void consume_whitespace(css_token_list::const_iterator& it, const css_token_list::const_iterator& end)
        {
            while(it != end && (*it)->is(css_token::id::whitespace)) {
                ++it;
            }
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

        static std::expected<std::vector<double>, parse_error> parse_token_list_to_numbers(css_token_list::const_iterator& it, 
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
                        return std::unexpected(parse_error{ parse_error_code::unexpected_delimiter, tokenp });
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
                return std::unexpected(parse_error{ parse_error_code::unsupported_property, pindex.error() });
            }
            auto pp = std::make_shared<margin_property>(pindex.value());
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
                    return std::unexpected(parse_error{ parse_error_code::one_value_expected, 
                        std::format("More than one value ({}) for '{}' was provided, 1 expected.", values.size(), name) });
                }
                if(*v == css_token::id::ident) {
                    if(v->get_string_utf8() == "auto") {
                        pp->m_auto = true;
                    } else {
                        return std::unexpected(parse_error{ parse_error_code::unexpected_identifier, v });
                    }
                } else {
                    auto lp = convert_to_length_percentage(v, pp->m_width);
                    if(!lp.has_value()) {
                        return std::unexpected(lp.error());
                    }
                }
                ++count;
            }

            if(count == 0) {
                return std::unexpected(parse_error{ parse_error_code::zero_values });
            }

            pl.m_properties.emplace(std::make_pair(pp->index(), std::move(pp)));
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
                    return std::unexpected(parse_error{ parse_error_code::too_many_values, v });
                }

                if(*v == css_token::id::ident && v->get_string_utf8() == "auto") {
                    is_auto[count] = true;
                } else {
                    auto l = convert_to_length_percentage(v, widths[count]);
                    if(!l.has_value()) {
                        return std::unexpected(l.error());
                    }
                }
                ++count;
            }
            
            if(count == 0) {
                return std::unexpected(parse_error{ parse_error_code::zero_values });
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
                pl.m_properties.emplace(std::make_pair(p.index(), std::make_shared<margin_property>(p)));
            }

            return true;
        }

        static std::expected<bool, parse_error> parse_single_color(css_token_list::const_iterator& it, const css_token_list::const_iterator& end, css_color& color, bool error_on_failure)
        {
            auto value = *it;
            if(*value == css_token::id::hash) {
                color.set_hash(value->get_string_utf8());
            } else if(value->is_ident()) {
                const auto& color_name = value->get_string_utf8();
                if(color_name == "transparent") {
                    color.set_rgba(0, 0, 0, 0);
                    ++it;
                    return true;
                } else if(color_name == "currentColor") {
                    color.set_use_current();
                    ++it;
                    return true;
                } else if(css_color::get_color_by_name(color_name, color)) {
                    // nothing needed
                    ++it;
                    return true;
                } else if(css_color::get_color_by_system_name(color_name, color)) {
                    // nothing needed
                    ++it;
                    return true;
                } else {
                    if(error_on_failure) {
                        return std::unexpected(parse_error{ parse_error_code::unrecognised_identifier, value });
                    } else {
                        return false;
                    }
                }
            } else if(*value == css_token::id::function) {
                const auto& fn_name = value->get_string_utf8();
                if(fn_name == "contrast-color" || fn_name == "device-cmyk" 
                    || fn_name == "light-dark" || fn_name == "color-mix") {
                    return std::unexpected(parse_error{ parse_error_code::unknown_function, 
                        std::format("not currently accepting {} color values.", fn_name) } );
                } else if(fn_name == "hsl" || fn_name == "hsla" || fn_name == "hwb" 
                    || fn_name == "lab" || fn_name == "lch" || fn_name == "oklab" 
                    || fn_name == "oklch" || fn_name == "alpha" || fn_name == "color") {
                    return std::unexpected(parse_error{ parse_error_code::unknown_function, 
                        std::format("not currently accepting {} color values.", fn_name) } );
                } else if(fn_name == "rgb" || fn_name == "rgba") {
                    // parse modern and legacy style rgb values.
                    auto numbers = parse_token_list_to_numbers(it, end, true);
                    if(numbers.has_value()) {
                        if(numbers.value().size() >= 3) {
                            const float alpha{ numbers.value().size() > 3 ? static_cast<float>(numbers.value()[3]) : 1.0f };
                            color.set_rgba(static_cast<float>(numbers.value()[0]), static_cast<float>(numbers.value()[1]), static_cast<float>(numbers.value()[2]), alpha);
                        }
                        // parse to rparens to close function
                        while(it != end && !(*it)->is(css_token::id::rparens)) {
                            // loop
                        }
                    } else {
                        return std::unexpected(numbers.error());
                    }
                } else {
                    if(error_on_failure) {
                        return std::unexpected(parse_error{ parse_error_code::unknown_function });
                    } else {
                        return false;
                    }
                }
            } else {
                if(error_on_failure) {
                    return std::unexpected(parse_error{ parse_error_code::unknown_color_value, value });
                } else {
                    return false;
                }
            }
            return true;
        }

        static property_fn_return parse_color_property(property_list& pl, const css_token_list& values)
        {
            auto it = values.cbegin();
            auto end = values.cend();

            auto inherited = is_inherited(it, end, true);
            if(inherited.has_value()) {
                auto inherit = inherited.value();
                if(inherit != end) {
                    pl.m_properties.emplace(std::make_pair(property_index::color, std::make_shared<color_property>(property_index::color, true)));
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
                pl.m_properties.emplace(std::make_pair(property_index::color, std::make_shared<color_property>(property_index::color, color.value())));
            } else {
                return std::unexpected(parse_error{ parse_error_code::unknown_color_value, *values.begin() });
            }
            return true;
        }

        static property_fn_return parse_border_radius(const std::string& name, property_list& pl, const css_token_list& values)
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
                        if(count_h >= 4) {
                            return std::unexpected(parse_error{ parse_error_code::too_many_values, value });
                        }
                        auto l = convert_to_length_percentage(value, lengths_h[count_h]);
                        if(l.has_value()) {
                            ++count_h;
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

                    if(count_v >= 4) {
                        return std::unexpected(parse_error{ parse_error_code::too_many_values, value });
                    }
                    auto l = convert_to_length_percentage(value, lengths_v[count_v]);
                    if(l.has_value()) {
                        ++count_v;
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
                        pl.m_properties.emplace(std::make_pair(r.index(), std::make_shared<border_radius_property>(r)));
                    }
                }
            } else {
                // <length-percentage [0,∞]>{1,2}
                std::vector<css_length> lengths;
                for(const auto& v : values) {
                    if(v->is(css_token::id::whitespace)) {
                        continue;
                    }

                    css_length len;
                    auto l = convert_to_length_percentage(v, len);
                    if(l.has_value()) {
                        lengths.emplace_back(len);
                    } else {
                        return std::unexpected(parse_error{ parse_error_code::length_or_percentage_expected, v });
                    }

                    if(lengths.size() > 2) {
                        break;
                    }
                }

                if(lengths.empty()) {
                    return std::unexpected(parse_error{ parse_error_code::zero_values, values[0] });
                } else if(lengths.size() == 1) {
                    lengths.emplace_back(lengths[0]);
                }

                if(name == "border-top-left-radius") {
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_left_radius, 
                        std::make_shared<border_radius_property>(property_index::border_top_left_radius, lengths[0], lengths[1])));
                } else if(name == "border-top-right-radius") {
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_right_radius, 
                        std::make_shared<border_radius_property>(property_index::border_top_right_radius, lengths[0], lengths[1])));
                } else if(name == "border-bottom-left-radius") {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_right_radius, 
                        std::make_shared<border_radius_property>(property_index::border_bottom_right_radius, lengths[0], lengths[1])));
                } else if(name == "border-bottom-right-radius") {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_left_radius, 
                        std::make_shared<border_radius_property>(property_index::border_bottom_left_radius, lengths[0], lengths[1])));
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
                        pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, true)));
                    } else if(side == css_side::right) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, true)));
                    } else if(side == css_side::bottom) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, true)));
                    } else if(side == css_side::left) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, true)));
                    } else {
                        return std::unexpected(parse_error{ 
                            parse_error_code::unexpected_side_value,
                            std::format("programming bug side passed in is invalid. {}", static_cast<unsigned>(side))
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
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, s)));
                } else if(side == css_side::right) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, s)));
                } else if(side == css_side::bottom) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, s)));
                } else if(side == css_side::left) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, s)));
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
                        pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, true)));
                    } else if(side == css_side::right) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, true)));
                    } else if(side == css_side::bottom) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, true)));
                    } else if(side == css_side::left) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, true)));
                    } else {
                        return std::unexpected(parse_error{ 
                            parse_error_code::unexpected_side_value,
                            std::format("programming bug side passed in is invalid. {}", static_cast<unsigned>(side))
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
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, w)));
                } else if(side == css_side::right) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, w)));
                } else if(side == css_side::bottom) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, w)));
                } else if(side == css_side::left) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, w)));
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
                    pl.m_properties.emplace(std::make_pair(index, std::make_shared<color_property>(index, true)));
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
                pl.m_properties.emplace(std::make_pair(index, std::make_shared<color_property>(index, c)));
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
                        pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, true)));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, true)));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, true)));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, true)));
                    }

                    if(side == css_side::none || side == css_side::top) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, true)));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, true)));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, true)));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, true)));
                    }

                    if(side == css_side::none || side == css_side::top) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_top_color, std::make_shared<color_property>(property_index::border_top_color, true)));
                    }
                    if(side == css_side::none || side == css_side::right) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_right_color, std::make_shared<color_property>(property_index::border_right_color, true)));
                    }
                    if(side == css_side::none || side == css_side::bottom) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_bottom_color, std::make_shared<color_property>(property_index::border_bottom_color, true)));
                    }
                    if(side == css_side::none || side == css_side::left) {
                        pl.m_properties.emplace(std::make_pair(property_index::border_left_color, std::make_shared<color_property>(property_index::border_left_color, true)));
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
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, w)));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, w)));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, w)));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, w)));
                }
            }

            if(style.has_value()) {
                const auto& s = style.value();
                if(side == css_side::none || side == css_side::top) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, s)));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, s)));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, s)));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, s)));
                }
            }

            if(color.has_value()) {
                const auto& c = color.value();
                if(side == css_side::none || side == css_side::top) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_color, std::make_shared<color_property>(property_index::border_top_color, c)));
                }
                if(side == css_side::none || side == css_side::right) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_color, std::make_shared<color_property>(property_index::border_right_color, c)));
                }
                if(side == css_side::none || side == css_side::bottom) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_color, std::make_shared<color_property>(property_index::border_bottom_color, c)));
                }
                if(side == css_side::none || side == css_side::left) {
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_color, std::make_shared<color_property>(property_index::border_left_color, c)));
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
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, true)));
                }
            }

            std::array<css_line_style, 4> line_styles;

            size_t count = 0;
            while(it != end) {
                std::optional<css_line_style> style;
                auto ls = parse_line_style(it, end, style, false);

                if(count >= 4) {
                    return std::unexpected(parse_error{ parse_error_code::too_many_values, *it });
                }

                if(ls.has_value()) {
                    line_styles[count++] = style.value();
                } else {

                }
            }

            if(count == 0) {
                return std::unexpected(parse_error{ parse_error_code::zero_values, values.front() });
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
            pl.m_properties.emplace(std::make_pair(property_index::border_top_style, std::make_shared<line_style_property>(property_index::border_top_style, line_styles[0])));
            pl.m_properties.emplace(std::make_pair(property_index::border_right_style, std::make_shared<line_style_property>(property_index::border_right_style, line_styles[1])));
            pl.m_properties.emplace(std::make_pair(property_index::border_bottom_style, std::make_shared<line_style_property>(property_index::border_bottom_style, line_styles[2])));
            pl.m_properties.emplace(std::make_pair(property_index::border_left_style, std::make_shared<line_style_property>(property_index::border_left_style, line_styles[3])));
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
                    pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, true)));
                    pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, true)));
                }
            }

            std::array<css_length, 4> line_widths;

            size_t count = 0;
            while(it != end) {
                std::optional<css_length> width;
                (void) parse_line_width(it, end, width, false);

                if(count >= 4) {
                    return std::unexpected(parse_error{ parse_error_code::too_many_values, *it });
                }

                if(width.has_value()) {
                    line_widths[count++] = width.value();
                }
            }

            if(count == 0) {
                return std::unexpected(parse_error{ parse_error_code::zero_values, values.front() });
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
            pl.m_properties.emplace(std::make_pair(property_index::border_top_width, std::make_shared<width_property>(property_index::border_top_width, line_widths[0])));
            pl.m_properties.emplace(std::make_pair(property_index::border_right_width, std::make_shared<width_property>(property_index::border_right_width, line_widths[1])));
            pl.m_properties.emplace(std::make_pair(property_index::border_bottom_width, std::make_shared<width_property>(property_index::border_bottom_width, line_widths[2])));
            pl.m_properties.emplace(std::make_pair(property_index::border_left_width, std::make_shared<width_property>(property_index::border_left_width, line_widths[3])));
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
                        pl.m_properties.emplace(std::make_pair(index, std::make_shared<color_property>(index, true)));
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
                    return std::unexpected(parse_error{ parse_error_code::unknown_color_value, *it });
                }

                if(colors.size() >= indicies.size()) {
                    return std::unexpected(parse_error{ parse_error_code::too_many_values, *it });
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
                return std::unexpected(parse_error{ parse_error_code::internal_error, 
                std::format("Inconsistent internal state, expected converted_colors.size({}) == indicies.size({})", 
                    converted_colors.size(), 
                    indicies.size()) });
            }
             
            for(size_t n = 0; n != indicies.size(); ++n) {
                pl.m_properties.emplace(std::make_pair(indicies[n], std::make_shared<color_property>(indicies[n], converted_colors[n])));
            }
            return true;
        }

        std::expected<bool, parse_error> parse_color_stops(
            gradient* gradient, 
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end)
        {
            // <css_color-stop-list> = <linear-css_color-stop> , [ <linear-css_color-hint>? , <linear-css_color-stop> ]#?
            // <linear-css_color-stop> = <css_color> <length-percentage>?
            // <linear-css_color-hint> = <length-percentage>

            std::vector<color_stop> color_stop_list;
            
            enum class cs_state { sColor, sLength, sComma, sHint, sEnd } state = cs_state::sColor;

            while(it != end && state != cs_state::sEnd) {
                
                if((*it)->is(css_token::id::whitespace)) {
                    ++it;
                    continue;
                }

                switch(state) {
                    case cs_state::sColor: {
                        css_color color;
                        auto result = parse_single_color(it, end, color);
                        if(result.has_value() && result.value()) {
                            state = cs_state::sLength;
                            color_stop_list.emplace_back(color);
                        } else {
                            state = cs_state::sEnd;
                        }
                        break;
                    }
                    case cs_state::sLength: {
                        auto length = convert_to_length_percentage(*it, color_stop_list.back().m_length);
                        if(length.has_value()) {
                            ++it;
                            state = cs_state::sHint;
                        } else {
                            state = cs_state::sComma;
                        }
                        break;
                    }
                    case cs_state::sComma:
                        if(is_comma(*it)) {
                            ++it;
                        }
                        state = cs_state::sColor;
                        break;
                    case cs_state::sHint: {
                        auto hint = convert_to_length_percentage(*it, color_stop_list.back().m_hint);
                        if(hint.has_value()) {
                            ++it;
                        } else {
                            state = cs_state::sComma;
                        }
                        break;
                    }
                    case cs_state::sEnd:
                        break;
                }
            }

            if(color_stop_list.empty()) {
                return std::unexpected(parse_error{ parse_error_code::unknown_color_value, *it });
            }

            for(auto& cs : color_stop_list) {
                gradient->m_stops.emplace_back(cs);
            }
            return true;
        }

        std::expected<bool, parse_error> parse_linear_gradient(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            bkgnd_image_property* image, 
            bool repeating = false)
        {
            // <linear-gradient-syntax> = [ <angle> | <zero> | to <side-or-corner> ]? , <css_color-stop-list>
            // <side-or-corner> = [left | right] || [top | bottom]
            bool expect_comma{ false };
            css_angle angle;

            auto gradient{ std::make_unique<linear_gradient>() };
            gradient->set_repeating(repeating);

            while((*it)->is(css_token::id::whitespace)) {
                ++it;
            }

            std::string ident;
            if(is_angle(*it, angle)) {
                expect_comma = true;
                ++it;
            } else if((*it)->is(css_token::id::number) && (*it)->numeric_value() == 0) {
                angle.m_angle = 0;
                gradient->set_angle(angle);
                expect_comma = true;
                ++it;
            } else if((*it)->is_ident("to")) {
                expect_comma = true;
                ++it;
                while((*it)->is(css_token::id::whitespace)) {
                    ++it;
                }

                unsigned direction{ 0 };
                while((*it)->is_ident()) {
                    const auto& ident = (*it)->get_string_utf8();
                    if(ident == "top") {
                        direction |= 1;
                    } else if(ident == "left") {
                        direction |= 2;
                    } else if(ident == "bottom") {
                        direction |= 4;
                    } else if(ident == "right") {
                        direction |= 8;
                    } else {
                        return std::unexpected(parse_error{ parse_error_code::unrecognised_identifier, *it });
                    }
                    ++it;
                }

                switch(direction) {
                    case 0:
                    // top
                    case 1:     angle.m_angle = 0;      break;
                    // right
                    case 2:     angle.m_angle = 90;     break;
                    // top-right
                    case 3:     angle.m_angle = 45;     break;
                    // bottom
                    case 4:     angle.m_angle = 180;    break;
                    // bottom-right
                    case 6:     angle.m_angle = 135;    break;
                    // left
                    case 8:     angle.m_angle = 270;    break;
                    // top-left
                    case 9:     angle.m_angle = 315;    break;
                    // bottom-left
                    case 12:    angle.m_angle = 225;    break;
                    default:    return std::unexpected(parse_error{ parse_error_code::unexpected_side_value, *it });
                }
            } else if(!is_comma(*it)) {
                return std::unexpected(parse_error{ parse_error_code::unexpected_token, *it });
            }

            while((*it)->is(css_token::id::whitespace)) {
                ++it;
            }

            // Comma is optional if the first part of the declaraction wasn't given.
            if(expect_comma) {
                if(is_comma(*it)) {
                    ++it;
                } else {
                    return std::unexpected(parse_error{ parse_error_code::unexpected_token, *it });
                }

                while((*it)->is(css_token::id::whitespace)) {
                    ++it;
                }
            }

            gradient->set_angle(angle);

            auto parsed = parse_color_stops(gradient.get(), it, end);
            if(!parsed.value()) {
                return std::unexpected(parsed.error());
            }
            image->m_images.emplace_back(css_image(std::move(gradient)));
            return true;
        }

        static std::expected<bool, parse_error> parse_image(css_token_list::const_iterator& it, const css_token_list::const_iterator& end, bkgnd_image_property* image)
        {
            consume_whitespace(it, end);
            auto value = *it;

            if(value->is_ident("none")) {
                ++it;
                image->m_images.emplace_back(css_image(true));
                return true;
            } else if(value->is(css_token::id::url)) {
                ++it;
                image->m_images.emplace_back(css_image(value->get_string_utf8()));
                return true;
            } else if(value->is(css_token::id::function)) {
                ++it;
                const auto& fn_name = value->get_string_utf8();
                if(fn_name == "linear-gradient") {
                    parse_linear_gradient(it, end, image);
                } else if(fn_name == "repeating-linear-gradient") {
                    parse_linear_gradient(it, end, image, true);
                } else if(fn_name == "radial-gradient") {
                    //parse_radial_gradient(layer, fnp->value);
                } else if(fn_name == "repeating-radial-gradient") {
                    //parse_repeat_radial_gradient(layer, fnp->value);
                } else {
                    return std::unexpected(parse_error{ parse_error_code::unknown_function, value });
                }

                // parse to rparens to close function
                while(it != end && !(*it)->is(css_token::id::rparens)) {
                    ++it;
                }
                return true;
            }
            return false;
        }

        static property_fn_return parse_background_image(const std::string&, property_list& pl, const css_token_list& values)
        {
            // background_image ::= <bg-image>#
            // <bg-image>       ::= <image> | none
            // <image>          ::= <url> | <gradient>
            auto it{ values.cbegin() };
            auto end{ values.cend() };

            // one image per-background layer
            auto image{ std::make_shared<bkgnd_image_property>(property_index::bkgnd_image) };
            bool require_comma{ false };
            while(it != end) {
                auto value = *it;
                
                if(value->is(css_token::id::whitespace)) {
                    ++it;
                    continue;
                } else if(is_comma(value)) {
                    if(require_comma) {
                        require_comma = false;
                        ++it;
                        continue;
                    } else {
                        return std::unexpected(parse_error{ parse_error_code::unexpected_token, *it });
                    }
                } else if(require_comma) {
                    return std::unexpected(parse_error{ parse_error_code::unexpected_token, *it });
                }

                auto result = parse_image(it, end, image.get());
                if(!result.has_value()) {
                    return std::unexpected(result.error());
                } else {
                    require_comma = true;
                }
            }
            
            if(image->m_images.empty()) {
                return std::unexpected(parse_error{ parse_error_code::zero_values, *values.cbegin() });
            }

            pl.m_properties.emplace(std::make_pair(property_index::bkgnd_image, std::move(image)));

            return true;
        }

        static std::expected<bool, parse_error> parse_box_edge(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            css_box_edge& edge)
        {
            if((it != end) && (*it)->is_ident()) {
                const auto& str = (*it)->get_string_utf8();
                if(str == "content-box") {
                    edge = css_box_edge::content_box;
                    ++it;
                    return true;
                } else if(str == "padding-box") {
                    edge = css_box_edge::padding_box;
                    ++it;
                    return true;
                } else if(str == "border-box") {
                    edge = css_box_edge::border_box;
                    ++it;
                    return true;
                } else if(str == "margin-box") {
                    edge = css_box_edge::margin_box;
                    ++it;
                    return true;
                } else if(str == "fill-box") {
                    edge = css_box_edge::fill_box;
                    ++it;
                    return true;
                } else if(str == "stroke-box") {
                    edge = css_box_edge::stroke_box;
                    ++it;
                    return true;
                } else if(str == "view-box") {
                    edge = css_box_edge::view_box;
                    ++it;
                    return true;
                }
            }
            return false;
        }

        static std::expected<bool, parse_error> parse_attachment(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            bkgnd_attachment_property* attach)
        {
            if((it != end) && (*it)->is_ident()) {
                const auto& str = (*it)->get_string_utf8();
                if(str == "local") {
                    attach->m_attach.emplace_back(bkgnd_attachment_property::attach::local);
                    ++it;
                    return true;
                } else if(str == "fixed") {
                    attach->m_attach.emplace_back(bkgnd_attachment_property::attach::fixed);
                    ++it;
                    return true;
                } else if(str == "scroll") {
                    attach->m_attach.emplace_back(bkgnd_attachment_property::attach::scroll);
                    ++it;
                    return true;
                }
            }
            return false;
        }

        static std::expected<bool, parse_error> parse_repeat(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end, 
            bkgnd_repeat_property* repeat)
        {
            std::optional<bkgnd_repeat_property::bkgnd_repeat> x;
            bkgnd_repeat_property::bkgnd_repeat y{ bkgnd_repeat_property::bkgnd_repeat::repeat };

            if((it != end) && (*it)->is_ident()) {
                const auto& str = (*it)->get_string_utf8();
                if(str == "repeat-x") {
                    ++it;
                    repeat->m_repeat.emplace_back(std::make_pair(bkgnd_repeat_property::bkgnd_repeat::repeat, bkgnd_repeat_property::bkgnd_repeat::no_repeat));
                    return true;
                } else if(str == "repeat-y") {
                    ++it;
                    repeat->m_repeat.emplace_back(std::make_pair(bkgnd_repeat_property::bkgnd_repeat::no_repeat, bkgnd_repeat_property::bkgnd_repeat::repeat));
                    return true;
                } else if(str == "repeat") {
                    x = bkgnd_repeat_property::bkgnd_repeat::repeat;
                    y = bkgnd_repeat_property::bkgnd_repeat::repeat;
                    ++it;
                } else if(str == "space") {
                    y = bkgnd_repeat_property::bkgnd_repeat::space;
                    y = bkgnd_repeat_property::bkgnd_repeat::space;
                    ++it;
                } else if(str == "round") {
                    y = bkgnd_repeat_property::bkgnd_repeat::round;
                    y = bkgnd_repeat_property::bkgnd_repeat::round;
                    ++it;
                }
            }

            consume_whitespace(it, end);

            if((it != end) && (*it)->is_ident()) {
                const auto& str = (*it)->get_string_utf8();
                if(str == "repeat") {
                    y = bkgnd_repeat_property::bkgnd_repeat::repeat;
                    ++it;
                } else if(str == "space") {
                    y = bkgnd_repeat_property::bkgnd_repeat::space;
                    ++it;
                } else if(str == "round") {
                    y = bkgnd_repeat_property::bkgnd_repeat::round;
                    ++it;
                }
            }

            if(x.has_value()) {
                repeat->m_repeat.emplace_back(std::make_pair(x.value(), y));
                return true;
            }

            return false;
        }

        static std::expected<bool, parse_error> parse_background_size(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end,
            bkgnd_size_property* size
        )
        {
            // <bg-size> = [ <length-percentage [0,∞]> | auto ]{1,2} | cover | contain
            css_bkgnd_size bksize;
            if(it == end) {
                return false;
            }
            if((*it)->is_ident("cover")) {
                bksize.m_cover = true;
                size->m_size.emplace_back(bksize);
                ++it;
                return true;
            } else if((*it)->is_ident("contain")) {
                bksize.m_contain = true;
                size->m_size.emplace_back(bksize);
                ++it;
                return true;
            } else {
                css_length lw;
                css_length lh;
                lw.set_auto();
                lh.set_auto();

                auto result = convert_to_length_percentage(*it, lw);
                if(result.has_value()) {
                    ++it;
                    consume_whitespace(it, end);
                    if(it != end) {
                        result = convert_to_length_percentage(*it, lh);
                        if(result.has_value() && result.value()) {
                            ++it;
                        }
                    }
                    bksize.m_length[0] = lw;
                    bksize.m_length[1] = lh;
                    size->m_size.emplace_back(bksize);
                    return true;
                } else {
                    return std::unexpected(result.error());
                }
            }
            return false;
        }

        static std::expected<bool, parse_error> parse_background_position(
            css_token_list::const_iterator& it, 
            const css_token_list::const_iterator& end,
            bkgnd_position_property* position
        )
        {
            // <bg-position> = [ 
            //                 [ left | center | right | top | bottom | <length-percentage> ]
            //               | [ left | center | right | <length-percentage> ] [ top | center | bottom | <length-percentage> ]
            //               | [ center | [ left | right ] <length-percentage>? ] && [ center | [ top | bottom ] <length-percentage>? ]
            //               ]
            std::array<css_bkgnd_position, 2> pos;
            pos[0].m_anchor = css_bkgnd_position::anchor::top;
            pos[0].m_offset.set_percentage_value(0);
            pos[1].m_anchor = css_bkgnd_position::anchor::left;
            pos[1].m_offset.set_percentage_value(0);

            bool has_one_value{ false };

            std::expected<bool, parse_error> result;

            if(it == end) {
                return false;
            }

            std::string ident;
            if((*it)->is_ident()) {
                const auto& ident = (*it)->get_string_utf8();
                auto xside = magic_enum::enum_cast<css_bkgnd_position::anchor>(ident);
                if(xside.has_value()) {
                    pos[0].m_anchor = xside.value();
                    has_one_value = true;

                    if(++it == end) {
                        goto end_bg_position;
                    }
                }
            }

            result = convert_to_length_percentage(*it, pos[0].m_offset, false);
            if(result.has_value()) {
                if(result.value()) {
                    has_one_value = true;
                    if(++it == end) {
                        goto end_bg_position;
                    }
                }
            } else {
                return std::unexpected(result.error());
            }

            if((*it)->is_ident()) {
                const auto& ident = (*it)->get_string_utf8();
                auto xside = magic_enum::enum_cast<css_bkgnd_position::anchor>(ident);
                if(xside.has_value()) {
                    has_one_value = true;
                    pos[1].m_anchor = xside.value();
                    if(++it == end) {
                        goto end_bg_position;
                    }
                }
            }

            result = convert_to_length_percentage(*it, pos[1].m_offset, false);
            if(result.has_value()) {
                if(result.value()) {
                    has_one_value = true;
                    if(++it == end) {
                        goto end_bg_position;
                    }
                }
            } else {
                return std::unexpected(result.error());
            }

            end_bg_position:
            if(has_one_value) {
                position->m_pos.emplace_back( std::make_pair(pos[0], pos[1]) );
            }
            return true;
        }

        static property_fn_return parse_background(const std::string&, property_list& pl, const css_token_list& values)
        {
            auto it{ values.cbegin() };
            auto end{ values.cend() };

            if(it == end) {
                return std::unexpected(parse_error{ parse_error_code::empty_declaration });
            }

            auto attach{ std::make_shared<bkgnd_attachment_property>(property_index::bckgnd_attachment) };
            auto origin{ std::make_shared<bkgnd_origin_property>(property_index::bkgnd_origin) };
            auto clip{ std::make_shared<bkgnd_clip_property>(property_index::bkgnd_clip) };
            auto repeat{ std::make_shared<bkgnd_repeat_property>(property_index::bkgnd_repeat) };
            auto image{ std::make_shared<bkgnd_image_property>(property_index::bkgnd_image) };
            std::shared_ptr<color_property> color;
            auto position{ std::make_shared<bkgnd_position_property>(property_index::bkgnd_position) };
            auto size{ std::make_shared<bkgnd_size_property>(property_index::bkgnd_size) };
            bool require_comma{ false };

            css_box_edge visual_box_clip{ css_box_edge::border_box };
            css_box_edge visual_box_origin{ css_box_edge::padding_box };

            while(it != end) {

                consume_whitespace(it, end);

                if(require_comma) {
                    require_comma = false;
                    if(!is_comma(*it)) {
                        return std::unexpected(parse_error{ parse_error_code::comma_expected, *it });
                    }
                    ++it;
                    consume_whitespace(it, end);
                }

                while(it != end && !is_comma(*it)) {
                    // <bg-image>
                    auto parse_result = parse_image(it, end, image.get());
                    if(parse_result.has_value()) {
                        if(parse_result.value()) {
                            require_comma = true;
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    consume_whitespace(it, end);

                    // <bg-position> [ / <bg-size> ]?
                    parse_result = parse_background_position(it, end, position.get());
                    if(parse_result.has_value()) {
                        consume_whitespace(it, end);
                        if((it != end) && is_delimiter(*it, "/")) {
                            ++it;
                            consume_whitespace(it, end);
                            parse_result = parse_background_size(it, end, size.get());
                            if(!parse_result.has_value()) {
                                return std::unexpected(parse_result.error());
                            }
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    consume_whitespace(it, end);

                    // <repeat-style>
                    parse_result = parse_repeat(it, end, repeat.get());
                    if(parse_result.has_value()) {
                        if(parse_result.value()) {
                            // add to property
                            require_comma = true;
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    consume_whitespace(it, end);

                    // <attachment>
                    parse_result = parse_attachment(it, end, attach.get());
                    if(parse_result.has_value()) {
                        if(parse_result.value()) {
                            // add to property
                            require_comma = true;
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    consume_whitespace(it, end);

                    bool add_visual_boxes{ false };
                    // origin
                    // n.b. If one <visual-box> value is present then it sets both 
                    // background-origin and background-clip to that value. If two 
                    // values are present, then the first sets background-origin 
                    // and the second background-clip
                    parse_result = parse_box_edge(it, end, visual_box_origin);
                    if(parse_result.has_value()) {
                        if(parse_result.value()) {
                            require_comma = true;
                            // add to property to clip ass well
                            // it can still be overwritten by a secondary parse.
                            visual_box_clip = visual_box_origin;
                            add_visual_boxes = true;
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    consume_whitespace(it, end);
                    
                    // clip
                    parse_result = parse_box_edge(it, end, visual_box_clip);
                    if(parse_result.has_value()) {
                        if(parse_result.value()) {
                            require_comma = true;
                        }
                    } else {
                        return std::unexpected(parse_result.error());
                    }

                    if(add_visual_boxes) {
                        origin->m_origin_box.emplace_back(visual_box_origin);
                        clip->m_clip_box.emplace_back(visual_box_clip);
                    }

                    consume_whitespace(it, end);

                    // color (only on final layer)
                    if(it != end) {
                        css_color cvalue;
                        auto color_result = parse_single_color(it, end, cvalue, false);
                        if(color_result.has_value()) {
                            if(color_result.value()) {
                                color = std::make_shared<color_property>(property_index::bkgnd_color);
                                color->m_color = cvalue;
                            }
                        } else {
                            return std::unexpected(parse_result.error());
                        }
                    }
                    consume_whitespace(it, end);
                }
            }

            if(!attach->m_attach.empty()) {
                pl.m_properties.emplace(std::make_pair(attach->index(), std::move(attach)));
            }
            if(!origin->m_origin_box.empty()) {
                pl.m_properties.emplace(std::make_pair(origin->index(), std::move(origin)));
            }
            if(!clip->m_clip_box.empty()) {
                pl.m_properties.emplace(std::make_pair(clip->index(), std::move(clip)));
            }
            if(!repeat->m_repeat.empty()) {
                pl.m_properties.emplace(std::make_pair(repeat->index(), std::move(repeat)));
            }
            if(!image->m_images.empty()) {
                pl.m_properties.emplace(std::make_pair(image->index(), std::move(image)));
            }
            if(color) {
                pl.m_properties.emplace(std::make_pair(color->index(), std::move(color)));
            }
            if(!position->m_pos.empty()) {
                pl.m_properties.emplace(std::make_pair(position->index(), std::move(position)));
            }
            if(!size->m_size.empty()) {
                pl.m_properties.emplace(std::make_pair(size->index(), std::move(size)));
            }
            return true;
        }

        static property_fn_return parse_box_shadow(const std::string&, property_list& pl, const css_token_list& values)
        {
            // <box-shadow> ::= none | <shadow> [ , <shadow> ]* 
            // <shadow>     ::= inset? && [ <length>{2,4} && <color>? ]
            auto it{ values.cbegin() };
            auto end{ values.cend() };

            if(it == end) {
                return std::unexpected(parse_error{ parse_error_code::empty_declaration });
            }

            // if it's none it's none. But not a parse error.
            if(it != end && (*it)->is_ident("none")) {
                return true;
            }

            auto box_shadows{ std::make_shared<box_shadow_property>(property_index::box_shadow) };

            bool require_comma{ false };

            while(it != end) {
                consume_whitespace(it, end);
                
                if(require_comma) {
                    require_comma = false;
                    if(!is_comma(*it)) {
                        return std::unexpected(parse_error{ parse_error_code::comma_expected, *it });
                    }
                    ++it;
                    consume_whitespace(it, end);
                }

                size_t count{ 0 };
                css_shadow shadow;
                while(it != end && !is_comma(*it)) {
                    if((*it)->is(css_token::id::whitespace)) {
                        ++it;
                        continue;
                    }

                    if((*it)->is_ident("inset")) {
                        shadow.m_inset = true;
                        ++it;
                        require_comma = true;
                        continue;
                    }

                    css_length length;
                    auto result = convert_to_length_percentage(*it, length, false);
                    if(result.has_value() && result.value()) {
                        if(count >= 4) {
                            return std::unexpected(parse_error{ parse_error_code::too_many_values, *it });
                        }
                        shadow.m_params[count++] = length;
                        ++it;
                        require_comma = true;
                        continue;
                    }

                    css_color cvalue;
                    auto color_result = parse_single_color(it, end, cvalue, false);
                    if(color_result.has_value()) {
                        if(color_result.value()) {
                            shadow.m_color = cvalue;
                            require_comma = true;
                            continue;
                        }
                    } else {
                        return std::unexpected(color_result.error());
                    }
                }

                if(require_comma) {
                    if(count < 2 || count > 4) {
                        return std::unexpected(parse_error{ 
                            parse_error_code::semantic_error,
                            std::format("box-shadow declaration expects between 2 and 4 lengths, but only counted {}", count)
                        });
                    }

                    box_shadows->m_shadows.emplace_back(shadow);
                }
            }

            if(!box_shadows->m_shadows.empty()) {
                pl.m_properties.emplace(std::make_pair(property_index::box_shadow, std::move(box_shadows)));
            }

            return true;
        }

        bool parse_property(property_list& p, const std::string& name, const css_token_list& values, bool important)
        {
            (void) important;

            auto ret_val = property_registrar::execute(name, p, values);
            if(!ret_val.has_value()) {
                auto err = ret_val.error();
                std::string tok_str;
                std::string tok_row_col;
                if(err.m_token) {
                    tok_row_col = std::format("line:{}; col:{}; ", err.m_token->row(), err.m_token->column());
                    tok_str = std::format(" ({})", err.m_token->to_string());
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
    css::property_list p;
    auto values = css::css_tokenizer(value);
    EXPECT_EQ(css::parse::parse_property(p, std::string{ prop }, values, false), result);
    EXPECT_EQ(p.m_properties.size(), count);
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
        css::property_list p;
        auto values = css::css_tokenizer(t.tokstr);
        EXPECT_EQ(css::parse::parse_property(p, t.pname, values, false), t.result);
        EXPECT_EQ(p.m_properties.size(), t.pcount);
    }

    css::property_list p;
    auto values = css::css_tokenizer("auto");
    EXPECT_EQ(css::parse::parse_property(p, "margin", values, false), true);
    EXPECT_EQ(p.m_properties.size(), 4);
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

TEST(css_property_parse_tests, background_image_tests)
{
    test_valid_value("background-image", "none");
    test_valid_value("background-image", "none none", false, 0);
    test_valid_value("background-image", "  none");
    test_valid_value("background-image", "none  ");
    test_valid_value("background-image", "none , none");
    test_valid_value("background-image", "  none,  none  ,none  ");
    test_valid_value("background-image", "  url(https://example.com)");
    test_valid_value("background-image", "linear-gradient(135deg, rgba(210, 180, 140, 0.1) 0%, transparent 70%)");
    test_valid_value("background-image", "linear-gradient(135deg, rgba(210, 180, 140, 0.1) 0%, transparent 70%) , repeating-linear-gradient(0deg, transparent 0px,rgba(210, 180, 140, 0.05) 1px,transparent 2px); ");
}

TEST(css_property_parse_tests, misc_tests)
{
    test_valid_value("border", "3px solid #d2b48c;", true, 12);
    test_valid_value("border-radius", "3px", true, 4);
    test_valid_value("background", "linear-gradient(135deg, rgba(210, 180, 140, 0.1) 0%, transparent 70%),\n"
        "repeating-linear-gradient(0deg, transparent 0px,rgba(210, 180, 140, 0.05) 1px,transparent 2px);\n");

    test_valid_value("background", "red");
    test_valid_value("background", "url(chess.png) 40% / 10em gray round fixed border-box ", true, 7);
  
    test_valid_value("background", "none, none blue", true, 2);
    test_valid_value("background", "none, none , none , none , none green", true, 2);

    test_valid_value("background", "", false, 0);
}

 TEST(css_property_parse_tests, box_shadow_tests)
 {
    test_valid_value("box-shadow", "inset 0 0 20px rgba(210, 180, 140, 0.2),\n0 2px 10px rgba(0, 0, 0, 0.3)");
    test_valid_value("box-shadow", " inset , inset , inset , inset, inset ", false, 0);
    test_valid_value("box-shadow", " inset 1px 1px, inset  1px 1px, inset  1px 1px, inset  1px 1px, inset  1px 1px 1px 1px ");
    test_valid_value("box-shadow", "", false, 0);
    test_valid_value("box-shadow", "0", false, 0); 
    test_valid_value("box-shadow", "1px 2px 3px 4px 5px", false, 0);
 }