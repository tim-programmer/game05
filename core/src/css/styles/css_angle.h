#pragma once

#include <spdlog/spdlog.h>

namespace css {

    struct css_angle {
        using value_type = double;
        enum class units{ degrees, radians, gradians, turns };
        css_angle() = default;
        explicit css_angle(value_type angle, units u = units::degrees) : m_angle(angle), m_units(u) {}
        value_type m_angle{ 0 };
        units m_units{ units::degrees };
    };

}

template <> struct fmt::formatter<css::css_angle> {
    char presentation = 'f';
    constexpr auto parse(format_parse_context& ctx) -> decltype(ctx.begin()) {
        auto it = ctx.begin(), end = ctx.end();
        if (it != end && (*it == 'f' || *it == 's' || *it == 'r')) {
            presentation = *it++;
        }
        if (it != end && *it != '}') {
            throw format_error("invalid format");
        }
        return it;
    }

    // Formatting implementation
    auto format(const css::css_angle& angle, format_context& ctx) const -> decltype(ctx.out()) {
        using namespace css;
        if(presentation == 'f' || presentation == 's' || presentation == 'r') {
            std::string units_str = "deg";
            if(angle.m_units == css_angle::units::radians) {
                units_str = "rad";
            } else if(angle.m_units == css_angle::units::gradians) {
                units_str = "grad";
            } else {
                units_str = "turn";
            }
            return format_to(ctx.out(), "{}{}", angle.m_angle, units_str);
        } else {
            return format_to(ctx.out(), "invalid format");
        }
    }
};
