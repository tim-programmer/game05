#include <array>

#include <magic_enum/magic_enum_all.hpp>
#include <gtest/gtest.h>

#include "css_component_value.h"
#include "css_parser.h"
#include "css_property_parser.h"

#include "css_property_gradient.h"
#include "css_property_color.h"

using namespace magic_enum::bitwise_operators;

namespace css {
    namespace parse {

        using register_property_parse_fn    = std::function<void(const std::string& name, property&, const css_component_value_list&)>;
        using registered_property_parse_map = std::map<std::string, register_property_parse_fn>;

        struct property_registrar {
            explicit property_registrar(const std::vector<std::string>& property_names, register_property_parse_fn fn) {
                for(auto& pname : property_names) {
                    property_registrar(pname, fn);
                }
            }
            static void execute(std::string_view name, property& p, const css_component_value_list& values) {
                std::string property_name{ name };
                auto it = get_property_parse_list().find(property_name);
                if(it == get_property_parse_list().cend()) {
                    spdlog::warn("Named property '{}' not found in property list and will be ignored.", property_name);
                } else {
                    it->second(property_name, p, values);
                }
            }
        private:
            static registered_property_parse_map& get_property_parse_list()
            {
                static registered_property_parse_map registered_property_handlers;
                return registered_property_handlers;
            }

            explicit property_registrar(std::string_view property_name, register_property_parse_fn fn) {
                auto it = get_property_parse_list().find(std::string{ property_name });
                if(it != get_property_parse_list().cend()) {
                    spdlog::warn("Property named '{}' already in the registered list.", property_name);
                }
                auto& pmap = get_property_parse_list();
                auto& prop = pmap[std::string{ property_name }];
                prop = fn;
            }
        };

        static void parse_border_style(property& p, side side, const css_component_value_list& values);
        static void parse_border_radius(const std::string& name, property& p, const css_component_value_list& values);
        static void parse_background(const std::string& name, property& p, const css_component_value_list& values);

        property_registrar prop_border{ { "border", "border-style", "border-width", "border-css_color" }, 
            [](const std::string&, property& p, const css_component_value_list& values) {
                parse_border_style(p, side::all, values);
            }
        };
        property_registrar prop_border_top{ { "border-top", "border-top-style", "border-top-width", "border-top-css_color" }, 
            [](const std::string&, property& p, const css_component_value_list& values) {
                parse_border_style(p, side::top, values);
            }
        };
        property_registrar prop_border_left{ { "border-left", "border-left-style", "border-left-width", "border-left-css_color" }, 
            [](const std::string&, property& p, const css_component_value_list& values) {
                parse_border_style(p, side::left, values);
            }
        };
        property_registrar prop_border_right{ { "border-right", "border-right-style", "border-right-width", "border-right-css_color" }, 
            [](const std::string&, property& p, const css_component_value_list& values) {
                parse_border_style(p, side::right, values);
            }
        };
        property_registrar prop_border_bottom{ { "border-bottom", "border-bottom-style", "border-bottom-width", "border-bottom-css_color" }, 
            [](const std::string&, property& p, const css_component_value_list& values) {
                parse_border_style(p, side::bottom, values);
            }
        };
        property_registrar prop_border_radius{ 
            { "border-radius", "border-top-left-radius", "border-bottom-left-radius", "border-top-right-radius", "border-bottom-right-radius" }, 
            parse_border_radius 
        };

        property_registrar prop_background{ { 
            "background", "background-css_color", "background-image", "background-position", 
            "background-size", "background-repeat", "background-clip", "background-origin", 
            "background-attachment" }, parse_background 
        };

        static bool parse_single_length(css_length& length, const css_component_value& value)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::number) {
                    css_length::unit u = css_length::convert_unit_string(tokenp->get_string_utf8());
                    length = css_length{ css_number::from_float(tokenp->numeric_value()), u };
                    return true;
                } else if(*tokenp == css_token::id::dimension) {
                    css_length::unit u = css_length::convert_unit_string(tokenp->get_string_utf8());
                    length = css_length{ css_number::from_float(tokenp->numeric_value()), u };
                    return true;
                } else if(*tokenp == css_token::id::percentage) {
                    length = css_length{ css_number::from_percent(tokenp->numeric_value()), css_length::unit::none };
                    return true;
                }
            }
            return false;
        }

        static size_t parse_line_width(const css_component_value_list& values, std::array<css_length, 4>& lw)
        {
            size_t count = 0;
            for(auto& v : values) {
                if(std::holds_alternative<css_token_ptr>(v)) {
                    auto tokenp = std::get<css_token_ptr>(v);
                    if(*tokenp == css_token::id::ident || *tokenp == css_token::id::string) {
                        auto& lw_str = tokenp->get_string_utf8();
                        if(lw_str == "thin") {
                            lw[++count] = css_length{ 1, css_length::unit::px };
                        } else if(lw_str == "medium") {
                            lw[++count] = css_length{ 3, css_length::unit::px };
                        } else if(lw_str == "thick") {
                            lw[++count] = css_length{ 5, css_length::unit::px };
                        }
                    } else {
                        if(parse_single_length(lw[count], v)) {
                            ++count;
                        }
                    }
                }
                if(count > 4) {
                    throw parse_error("Too many line width values to unpack.");
                }
            }
            return count;
        }

        static size_t parse_line_style(const css_component_value_list& values, std::array<css_line_style, 4>& ls)
        {
            // <line-style> = none | hidden | dotted | dashed | solid | double | groove | ridge | inset | outset
            size_t count = 0;
            for(auto& v : values) {
                if(std::holds_alternative<css_token_ptr>(v)) {
                    auto tokenp = std::get<css_token_ptr>(v);
                    if(*tokenp == css_token::id::ident || *tokenp == css_token::id::string) {
                        auto& ls_str = tokenp->get_string_utf8();
                        auto lsv = magic_enum::enum_cast<css_line_style>(ls_str);
                        if(lsv.has_value()) {
                            ls[count++] = lsv.value();
                        }
                        // special case for double since it is a keyword.
                        if(ls_str == "double") {
                            ls[count++] = css_line_style::lsdouble;
                        }
                    }
                }
                if(count > 4) {
                    throw parse_error("Too many line style values to unpack.");
                }
            }
            return count;
        }

        bool parse_single_color(css_color& cc, const css_component_value& value)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::hash) {
                    cc.set_hash(tokenp->get_string_utf8());
                    return true;
                } else if((*tokenp == css_token::id::ident || *tokenp == css_token::id::string) && tokenp->get_string_utf8() == "transparent") {
                    const auto& color_name = tokenp->get_string_utf8();
                    if(color_name == "transparent") {
                        cc.set_rgba(0, 0, 0, 0);
                        return true;
                    } else if(color_name == "currentColor") {
                        cc.set_use_current();
                    } else if(css_color::get_color_by_name(color_name, cc)) {
                        return true;
                    } else if(css_color::get_color_by_system_name(color_name, cc)) {
                        return true;
                    }
                }
            } else if(std::holds_alternative<css_function_ptr>(value)) {
                const auto& fn = std::get<css_function_ptr>(value);
                if(fn->name == "contrast-css_color" || fn->name == "device-cmyk" || fn->name == "light-dark" || fn->name == "css_color-mix") {
                    throw parse_error("not currently accepting {} css_color values.", fn->name);
                } else if(fn->name == "rgb" || fn->name == "rgba") {
                    // parse modern and legacy style rgb values.
                    auto values = parse_cv_list_to_numbers(fn->value, true);
                    if(values.size() >= 3) {
                        const float alpha{ values.size() > 3 ? values[3].as<float>() : 1.0f };
                        cc.set_rgba(values[0].as<float>(), values[1].as<float>(), values[2].as<float>(), alpha);
                        return true;
                    }
                } else if(fn->name == "hsl" || fn->name == "hsla" || fn->name == "hwb" || fn->name == "lab" || fn->name == "lch" || fn->name == "oklab" || fn->name == "oklch" || fn->name == "alpha" || fn->name == "css_color") {
                    throw parse_error("not currently accepting {} css_color values.", fn->name);
                } else {
                    throw parse_error("css_color function name {} not known.", fn->name);
                }
            }
            return false;
        }

        static size_t parse_color(const css_component_value_list& values, std::array<css_color, 4>& c) 
        {
            // <css_color> = <css_color-base> | currentColor | <system-css_color> | <contrast-css_color()> | <device-cmyk()>  | <light-dark()>
            // <css_color-base> = <hex-css_color> | <css_color-function> | <named-css_color> | <css_color-mix()> | transparent
            // <css_color-function> = <rgb()> | <rgba()> | <hsl()> | <hsla()> | <hwb()> | <lab()> | <lch()> | <oklab()> | <oklch()> | <alpha()> | <css_color()>

            size_t count = 0;
            for(auto& v : values) {
                if(parse_single_color(c[count], v)) {
                    ++count;
                }
                if(count > 4) {
                    throw parse_error("Too many line css_color values to unpack.");
                }
            }

            return false;
        }

        static void parse_border_style(property& p, side side, const css_component_value_list& values)
        {
            size_t count{ 0 };
            size_t expected{ 0 };

            if((side & side::top) == side::top) {
                ++expected;
            }
            if((side & side::right) == side::right) {
                ++expected;
            }
            if((side & side::bottom) == side::bottom) {
                ++expected;
            }
            if((side & side::left) == side::left) {
                ++expected;
            }

            // default to 'medium'
            std::array<css_length, 4> lw;
            for(auto& w : lw) {
                w.set_number(css_number::from_float(3)).set_unit(css_length::unit::px);
            }
            count = parse_line_width(values, lw);
            if(count > expected) {
                spdlog::warn("Unexpected number of border line width values. Counted {}; Expected {}", count, expected);
                count = expected;
            }
            switch(count) {
                case 1: p.set_border_width(side, lw[0]); break;
                case 2: 
                    p.set_border_width(side::top_bottom, lw[0])
                        .set_border_width(side::right_left, lw[1]); 
                    break;
                case 3:
                    p.set_border_width(side::top, lw[0])
                        .set_border_width(side::right_left, lw[1])
                        .set_border_width(side::bottom, lw[2]); 
                    break;
                case 4:
                    p.set_border_width(side::top, lw[0])
                        .set_border_width(side::right, lw[1])
                        .set_border_width(side::bottom, lw[2])
                        .set_border_width(side::left, lw[3]);
                    break;
            }

            // default to 'none'
            std::array<css_line_style, 4> ls{ css_line_style::none, css_line_style::none, css_line_style::none, css_line_style::none };
            count = parse_line_style(values, ls);
            if(count > expected) {
                spdlog::warn("Unexpected number of border line style values. Counted {}; Expected {}", count, expected);
                count = expected;
            }
            switch(count) {
                case 1: p.set_border_style(side, ls[0]); break;
                case 2: 
                    p.set_border_style(side::top_bottom, ls[0])
                        .set_border_style(side::right_left, ls[1]); 
                    break;
                case 3:
                    p.set_border_style(side::top, ls[0])
                        .set_border_style(side::right_left, ls[1])
                        .set_border_style(side::bottom, ls[2]); 
                    break;
                case 4:
                    p.set_border_style(side::top, ls[0])
                        .set_border_style(side::right, ls[1])
                        .set_border_style(side::bottom, ls[2])
                        .set_border_style(side::left, ls[3]);
                    break;
            }

            std::array<css_color, 4> cc;
            count = parse_color(values, cc);
            if(count > expected) {
                spdlog::warn("Unexpected number of border css_color values. Counted {}; Expected {}", count, expected);
                count = expected;
            }
            switch(count) {
                case 1: p.set_border_color(side, cc[0]); break;
                case 2: 
                    p.set_border_color(side::top_bottom, cc[0])
                        .set_border_color(side::right_left, cc[1]); 
                    break;
                case 3:
                    p.set_border_color(side::top, cc[0])
                        .set_border_color(side::right_left, cc[1])
                        .set_border_color(side::bottom, cc[2]); 
                    break;
                case 4:
                    p.set_border_color(side::top, cc[0])
                        .set_border_color(side::right, cc[1])
                        .set_border_color(side::bottom, cc[2])
                        .set_border_color(side::left, cc[3]);
                    break;
            }

            spdlog::debug("border: {} {} {}", lw[0].to_string(), to_string(ls[0]), cc[0].to_string());
        }

        static bool is_delimiter(const css_component_value& value, std::string_view delimiter)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::delimiter && tokenp->get_string_utf8() == delimiter) {
                    return true;
                }
            }
            return false;
        }

        static bool is_comma(const css_component_value& value) 
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::comma 
                    || (*tokenp == css_token::id::delimiter 
                        && tokenp->get_string_utf8() == ",")) {
                    return true;
                }
            }
            return false;
        }

        static bool is_number(const css_component_value& value, css_number& n)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::number) {
                    n = css_number::from_float(tokenp->numeric_value());
                    return true;
                }
            }
            return false;
        }

        static bool is_dimension(const css_component_value& value)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::dimension) {
                    return true;
                }
            }
            return false;
        }

        static bool is_angle(const css_component_value& value, css_angle& angle)
        {
            if(is_dimension(value)) {
                auto dimp = std::get<css_token_ptr>(value);
                angle.m_angle = dimp->numeric_value();
                if(dimp->get_string_utf8() == "deg") {
                    angle.m_units = css_angle::units::degrees;
                } else if(dimp->get_string_utf8() == "rad") {
                    angle.m_units = css_angle::units::radians;
                } else if(dimp->get_string_utf8() == "grad") {
                    angle.m_units = css_angle::units::gradians;
                } else if(dimp->get_string_utf8() == "turn") {
                    angle.m_units = css_angle::units::turns;
                } else {
                    return false;
                }
                return true;
            }
            return false;
        }

        static bool is_ident(const css_component_value& value, std::string& ident)
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::ident) {
                    ident = tokenp->get_string_utf8();
                    return true;
                }
            }
            return false;
        }

        static bool is_url(const css_component_value& value) 
        {
            if(std::holds_alternative<css_token_ptr>(value)) {
                auto tokenp = std::get<css_token_ptr>(value);
                if(*tokenp == css_token::id::function && tokenp->get_string_utf8() == "src") {
                    return true;
                } else if(*tokenp == css_token::id::url) {
                    return true;
                }
            }
            return false;
        }

        static void parse_border_radius(const std::string& name, property& p, const css_component_value_list& values)
        {
            std::array<css_length, 4> lengths_h;
            std::array<css_length, 4> lengths_v;

            if(name == "border-radius") {
                size_t count_h = 0;
                // <length-percentage [0,∞]>{1,4} [ / <length-percentage [0,∞]>{1,4} ]?
                auto it = values.cbegin();
                bool processing{ true };
                while(it != values.cend() && processing) {
                    if(parse_single_length(lengths_h[count_h], *it)) {
                        ++count_h;
                    } else {
                        spdlog::warn("token value {:r} couldn't be converted to a length value while processing {}", *it, name);
                    }
                    if(count_h > 4) {
                        throw parse_error("Too many values in declaration {} to unpack.", name);
                    }

                    if(is_delimiter(*it, "/")) {
                        processing = false;
                    }
                    ++it;
                }

                size_t count_v = 0;
                while(it != values.cend()) {
                    if(parse_single_length(lengths_v[count_v], *it)) {
                        ++count_v;
                    } else {
                        spdlog::warn("token value {:r} couldn't be converted to a length value while processing {}", *it, name);
                    }
                    if(count_v > 4) {
                        throw parse_error("Too many values in declaration {} to unpack.", name);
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
                    p.set_border_radius(property::corner::top_left, lengths_h[0], lengths_v[0])
                        .set_border_radius(property::corner::top_right, lengths_h[1], lengths_v[1])
                        .set_border_radius(property::corner::bottom_right, lengths_h[2], lengths_v[2])
                        .set_border_radius(property::corner::bottom_left, lengths_h[3], lengths_v[3])
                    ;
                }
            } else {
                // <length-percentage [0,∞]>{1,2}
                if(values.size() > 0) {
                    if(!parse_single_length(lengths_h[0], values[0])) {
                        spdlog::warn("token value {:r} couldn't be converted to a length value while processing {}", values[0], name);
                    }
                }
                if(values.size() > 1) {
                    if(!parse_single_length(lengths_v[0], values[1])) {
                        spdlog::warn("token value {:r} couldn't be converted to a length value while processing {}", values[1], name);
                    }
                }

                if(name == "border-top-left-radius") {
                    p.set_border_radius(property::corner::top_left, lengths_h[0], lengths_v[0]);
                } else if(name == "border-top-right-radius") {
                    p.set_border_radius(property::corner::top_right, lengths_h[0], lengths_v[0]);
                } else if(name == "border-bottom-left-radius") {
                    p.set_border_radius(property::corner::bottom_left, lengths_h[0], lengths_v[0]);
                } else if(name == "border-bottom-right-radius") {
                    p.set_border_radius(property::corner::bottom_right, lengths_h[0], lengths_v[0]);
                }
            }
            spdlog::debug("border-radius: {} {}", lengths_h[0].to_string(), lengths_v[0].to_string());
        }


        static void parse_bg_position(bg_layer& layer, css_component_value_list::const_iterator& it, const css_component_value_list::const_iterator& end)
        {
            // <bg-position> = [
            //   [ left | center | right | top | bottom | <length-percentage> ]
            // |
            //   [ left | center | right | <length-percentage> ]
            //   [ top | center | bottom | <length-percentage> ]
            // |
            //   [ center | [ left | right ] <length-percentage>? ] &&
            //   [ center | [ top | bottom ] <length-percentage>? ]
            // ]
            std::array<side, 2> anchor{ side::top, side::left };
            std::array<css_length, 2> offset;
            offset[0].set_number(css_number::from_percent(0));
            offset[1].set_number(css_number::from_percent(0));

            bool has_one_value{ false };

            std::string ident;
            if(is_ident(*it, ident)) {
                auto xside = magic_enum::enum_cast<side>(ident);
                if(xside.has_value()) {
                    anchor[0] = xside.value();
                    has_one_value = true;
                }
                if(++it == end) {
                    goto end_bg_position;
                }
            }
            if(parse_single_length(offset[0], *it)) {
                has_one_value = true;
                if(++it == end) {
                    goto end_bg_position;
                }
            }
            if(is_ident(*it, ident)) {
                auto xside = magic_enum::enum_cast<side>(ident);
                if(xside.has_value()) {
                    has_one_value = true;
                    anchor[1] = xside.value();
                }
                if(++it == end) {
                    goto end_bg_position;
                }
            }
            if(parse_single_length(offset[1], *it)) {
                has_one_value = true;
                if(++it == end) {
                    goto end_bg_position;
                }
            }

            end_bg_position:
            if(has_one_value) {
                layer.m_position_anchor = anchor;
                layer.m_position_offset = offset;
            }
        }

        void parse_color_stops(linear_gradient_ptr gradient, css_component_value_list::const_iterator& it, const css_component_value_list::const_iterator& end)
        {
            // <css_color-stop-list> = <linear-css_color-stop> , [ <linear-css_color-hint>? , <linear-css_color-stop> ]#?
            // <linear-css_color-stop> = <css_color> <length-percentage>?
            // <linear-css_color-hint> = <length-percentage>

            std::vector<color_stop> color_stop_list;
            
            enum class cs_state { sColor, sLength, sComma1, sHint, sEnd } state = cs_state::sColor;

            while(it != end && state != cs_state::sEnd) {
                switch(state) {
                    case cs_state::sColor: {
                        css_color cc;
                        if(parse_single_color(cc, *it)) {
                            ++it;
                            state = cs_state::sLength;
                            color_stop_list.emplace_back(color_stop{ cc });
                        } else {
                            state = cs_state::sEnd;
                        }
                        break;
                    }
                    case cs_state::sLength: {
                        css_length ll;
                        if(parse_single_length(ll, *it)) {
                            ++it;
                            color_stop_list.back().m_length = ll;
                            state = cs_state::sHint;
                        } else {
                            state = cs_state::sComma1;
                        }
                        break;
                    }
                    case cs_state::sComma1:
                        if(is_comma(*it)) {
                            ++it;
                        }
                        state = cs_state::sColor;
                        break;
                    case cs_state::sHint: {
                        css_length hint;
                        if(parse_single_length(hint, *it)) {
                            ++it;
                            color_stop_list.back().m_hint = hint;
                        } else {
                            state = cs_state::sComma1;
                        }
                        break;
                    }
                    case cs_state::sEnd:
                        break;
                }
            }

            if(color_stop_list.empty()) {
                throw parse_error("Expected at least one color stop in linear-gradient");
            }
            for(auto& cs : color_stop_list) {
                gradient->add_colorstop(cs);
            }
        }

        bool parse_linear_gradient(bg_layer& layer, const css_component_value_list& values, bool repeating = false)
        {
            // <linear-gradient-syntax> = [ <angle> | <zero> | to <side-or-corner> ]? , <css_color-stop-list>
            // <side-or-corner> = [left | right] || [top | bottom]
            bool expect_comma{ false };
            auto it{ values.cbegin() };
            css_angle angle;

            auto gradient = std::make_shared<linear_gradient>();
            gradient->set_repeating(repeating);

            css_number n;
            std::string ident;
            if(is_angle(*it, angle)) {
                gradient->set_angle(angle);
                expect_comma = true;
                ++it;
            } else if(is_number(*it, n) && n == 0) {
                angle.m_angle = 0;
                gradient->set_angle(angle);
                expect_comma = true;
                ++it;
            } else if(is_ident(*it, ident) && ident == "to") {
                expect_comma = true;
                ++it;

                side direction{ side::top };
                while(is_ident(*it, ident)) {
                    if(ident == "top") {
                        direction |= side::top;
                    } else if(ident == "left") {
                        direction |= side::left;
                    } else if(ident == "bottom") {
                        direction |= side::bottom;
                    } else if(ident == "right") {
                        direction |= side::right;
                    } else {
                        break;
                    }
                    ++it;
                }

                switch(magic_enum::enum_integer(direction)) {
                    case 1: // top
                        angle.m_angle = 0;
                        break;
                    case 2: // right
                        angle.m_angle = 90;
                        break;
                    case 3: // top-right
                        angle.m_angle = 45;
                        break;
                    case 4: // bottom
                        angle.m_angle = 180;
                        break;
                    case 6: // bottom-right
                        angle.m_angle = 135;
                        break;
                    case 8: // left
                        angle.m_angle = 270;
                        break;
                    case 9: // top-left
                        angle.m_angle = 315;
                        break;
                    case 12: // bottom-left
                        angle.m_angle = 225;
                        break;
                    default:
                        spdlog::warn("Invalid direction given while parsing linear gradient.");
                        break;
                }
            }

            // Comma is optional if the first part of the declaraction wasn't given.
            if(expect_comma) {
                if(is_comma(*it)) {
                    ++it;
                } else {
                    spdlog::warn("expected a comma while parsing linear gradient definition. Found {}", *it);
                }
            }

            gradient->set_angle(angle);

            parse_color_stops(gradient, it, values.cend());
            layer.m_image.m_linear_gradient = gradient;
            return true;
        }

        static void parse_bg_image(bg_layer& layer, css_component_value_list::const_iterator& it, const css_component_value_list::const_iterator&)
        {
            // <bg-image> = <image> | none
            std::string ident;
            if(is_ident(*it, ident) && ident == "none") {
                ++it;
            } else if(is_url(*it)) {
                ++it;
            } else if(std::holds_alternative<css_function_ptr>(*it)) {
                // <linear-gradient()> | <repeating-linear-gradient()> | <radial-gradient()> | <repeating-radial-gradient()>
                auto fnp = std::get<css_function_ptr>(*it);
                if(fnp->name == "linear-gradient") {
                    ++it;
                    parse_linear_gradient(layer, fnp->value);
                } else if(fnp->name == "repeating-linear-gradient") {
                    ++it;
                    parse_linear_gradient(layer, fnp->value, true);
                } else if(fnp->name == "radial-gradient") {
                    ++it;
                    //parse_radial_gradient(layer, fnp->value);
                } else if(fnp->name == "repeating-radial-gradient") {
                    ++it;
                    //parse_repeat_radial_gradient(layer, fnp->value);
                } else {
                    spdlog::warn("Unknown function name, expected gradient type while parsing background image.");
                }
            }
        }

        static void parse_bg_layer(property& p, css_component_value_list::const_iterator& it, const css_component_value_list::const_iterator& end)
        {
            // <bg-layer> = <bg-image> || <bg-position> [ / <bg-size> ]? || <repeat-style> || <attachment> || <visual-box>
            // <final-bg-layer> =  <bg-image> || <bg-position> [ / <bg-size> ]? || <repeat-style> || <attachment> || <visual-box> || <'background-css_color'>
            bg_layer layer;
            parse_bg_image(layer, it, end);
            if(it != end) {
                parse_bg_position(layer, it, end);
                // XXX more background layer parsing here.
            }

            p.add_bg_layer(layer);
        }

        static void parse_background(const std::string& name, property& p, const css_component_value_list& values)
        {
            // <bg-layer>#? , <final-bg-layer>
            (void) name;
            (void) values;

            auto it = values.cbegin();
            parse_bg_layer(p, it, values.cend());
            if(is_comma(*it)) {
                ++it;
                parse_bg_layer(p, it, values.cend());
            }
        }

        void parse_property(property& p, const std::string& name, const css_component_value_list& values, bool important)
        {
            (void) important;

            property_registrar::execute(name, p, values);
        }
    }
}

TEST(css_tests, color_tests)
{
    // test_valid_value("css_color", "currentcolor");
    // test_valid_value("css_color", "transparent");
    // test_valid_value("css_color", "red");
    // test_valid_value("css_color", "magenta");
    // test_valid_value("css_color", "#234", "rgb(34, 51, 68)");
    // test_valid_value("css_color", "#FEDCBA", "rgb(254, 220, 186)");
    // test_valid_value("css_color", "rgb(2, 3, 4)");
    // test_valid_value("css_color", "rgb(100%, 0%, 0%)", "rgb(255, 0, 0)");
    // test_valid_value("css_color", "rgba(2, 3, 4, 0.5)");
    // test_valid_value("css_color", "rgba(2, 3, 4, 50%)", "rgba(2, 3, 4, 0.5)");
    // test_valid_value("css_color", "hsl(120, 100%, 50%)", "rgb(0, 255, 0)");
    // test_valid_value("css_color", "hsla(120, 100%, 50%, 0.25)", "rgba(0, 255, 0, 0.25)");
    // test_valid_value("css_color", "rgb(-2, 3, 4)", "rgb(0, 3, 4)");
    // test_valid_value("css_color", "rgb(100, 200, 300)", "rgb(100, 200, 255)");
    // test_valid_value("css_color", "rgb(20, 10, 0, -10)", "rgba(20, 10, 0, 0)");
    // test_valid_value("css_color", "rgb(100%, 200%, 300%)", "rgb(255, 255, 255)");
    // test_valid_value("css_color", "light-dark(black, white)");
}
