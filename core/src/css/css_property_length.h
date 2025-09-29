#pragma once

#include <limits>

#include <magic_enum/magic_enum_all.hpp>

#include "css_component_value.h"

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
        css_length& set_unit(unit u) noexcept { m_unit = u; return *this; }
        css_length& set_value(numeric_type n) noexcept { m_number = n; return *this; }
        css_length& set_percentage_value(numeric_type n) noexcept { m_number = n; m_is_percentage = true; return *this; }
        static unit convert_unit_string(std::string_view s) {
            auto u = magic_enum::enum_cast<unit>(s);
            if(u.has_value()) {
                return u.value();
            }
            return unit::none;
            // static std::map<std::string, unit> m_unit_string{
            //     { "em", unit::em },
            //     { "ex", unit::ex },
            //     { "cap", unit::cap },
            //     { "ch", unit::ch },
            //     { "ic", unit::ic },
            //     { "rem", unit::rem },
            //     { "lh", unit::lh },
            //     { "rlh", unit::rlh },
            //     { "vw", unit::vw },
            //     { "vh", unit::vh },
            //     { "vi", unit::vi },
            //     { "vb", unit::vb },
            //     { "vmin", unit::vmin },
            //     { "vmax", unit::vmax },
            //     { "cm", unit::cm },
            //     { "q", unit::Q },
            //     { "in", unit::in },
            //     { "pc", unit::pc },
            //     { "pt", unit::pt },
            //     { "px", unit::px },
            //     { "none", unit::none },
            // };
            // // XXX tolower the input if case-insensitive.
            // auto it = m_unit_string.find(std::string(s));
            // if(it != m_unit_string.cend()) {
            //     return it->second;
            // }
            // return unit::none;
        }
        uint32_t calculate_used(double x) const {
            // resolves to pixels.
            double value = m_number;
            if(m_is_percentage) {
                return static_cast<uint32_t>(value * x / 100.0);
            }
            switch(m_unit) {
                default:
                    spdlog::critical("Deal with relative units");
                    std::exit(1);
                    break;

                // Absolute units
                case unit::cm:  value *= 96.0 / 2.54; break;
                case unit::mm:  value *= 96.0 / 25.4; break;
                case unit::q:   value *= 96.0 / (2.54 * 40.0); break;
                case unit::in:  value *= 96.0; break;
                case unit::pc:  value *= 96.0 / 6.0; break;
                case unit::pt:  value *= 96.0 / 72.0; break;
                case unit::px:  
                case unit::none:
                    break; 
            }
            if(value > 0) {
                return std::clamp<uint32_t>(value, 1, std::numeric_limits<uint32_t>::max());
            }
            return 0;
        }
        std::string to_string() {
            if(m_is_percentage) {
                return fmt::format("{}%", m_number);
            }
            return fmt::format("{}{}", m_number, magic_enum::enum_name(m_unit));
        }
    private:
        numeric_type m_number;
        unit m_unit{ unit::none };
        bool m_is_percentage{ };
    };

}
