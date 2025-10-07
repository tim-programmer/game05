#pragma once

#include <string>

#include "../css_property_context.h"

namespace css {

    class css_length {
    public:
        using numeric_type = double;

        // The unit value for both relative and absolute lengths.
        // https://drafts.csswg.org/css-values-4/#relative-lengths
        // https://drafts.csswg.org/css-values-4/#absolute-lengths
        enum class unit {
            // relative unit values.
            none, em, ex, cap, ch, ic, rem, lh, rlh, vw, vh, vi, vb, vmin, vmax,
            // absolute unit values.
            cm, mm, q, in, pc, pt, px, 
        };
        css_length() = default;
        explicit css_length(numeric_type n, unit unit = unit::none) : m_number(n), m_unit(unit) {}
        explicit css_length(numeric_type n, bool is_percentage) : m_number(n), m_is_percentage(is_percentage) {}
        explicit css_length(bool is_auto) : m_auto(is_auto) {}
        css_length& set_unit(unit u) noexcept { m_unit = u; return *this; }
        css_length& set_value(numeric_type n) noexcept { m_number = n; return *this; }
        css_length& set_percentage_value(numeric_type n) noexcept { m_number = n; m_is_percentage = true; return *this; }
        css_length& set_auto() noexcept{ m_auto = true; return *this; }
        constexpr bool is_auto() const noexcept { return m_auto; }
        static unit convert_unit_string(std::string_view s);
        numeric_type usedValue(const property_context& ctx, numeric_type x = numeric_type(1.0)) const;
        std::string to_string();
    private:
        numeric_type m_number{ 0 };
        unit m_unit{ unit::none };
        bool m_is_percentage{ false };
        bool m_auto{ false };
    };

}
