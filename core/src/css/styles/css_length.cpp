#include <format>
#include <limits>
#include <utility>

#include <spdlog/spdlog.h>
#include <magic_enum/magic_enum_all.hpp>

#include "css_length.h"
#include "core_util.h"

namespace css {

    css_length::unit css_length::convert_unit_string(std::string_view s)
    {
        auto u = magic_enum::enum_cast<unit>(s);
        if(u.has_value()) {
            return u.value();
        }
        return unit::none;
    }
    
    /// @brief Convert a stored length value into an absoluate value.
    /// @param ctx Context used for the conversion.
    /// @param percent_mod Relative value, only used if the internal value is a percentage.
    /// @return The realized absolute value.
    css_length::numeric_type css_length::usedValue(const property_context& ctx, css_length::numeric_type percent_mod) const
    {
        // resolves to pixels.
        numeric_type value = m_number;
        if(m_is_percentage) {
            return value * percent_mod / 100.0;
        }
        switch(m_unit) {
            // Absolute units, px and none need no translation
            case unit::px:  
            case unit::none:    break; 
            case unit::cm:      value *= 96.0 / 2.54; break;
            case unit::mm:      value *= 96.0 / 25.4; break;
            case unit::q:       value *= 96.0 / (2.54 * 40.0); break;
            case unit::in:      value *= 96.0; break;
            case unit::pc:      value *= 96.0 / 6.0; break;
            case unit::pt:      value *= 96.0 / 72.0; break;
            // Relative units
            case unit::em:      value *= ctx.em; break;
            case unit::ex:      value *= ctx.ex; break;
            case unit::cap:     value *= ctx.cap; break;
            case unit::ch:      value *= ctx.ch; break;
            case unit::ic:      value *= ctx.ic; break;
            case unit::rem:     value *= ctx.rem; break;
            case unit::lh:      value *= ctx.lh; break;
            case unit::rlh:     value *= ctx.rlh; break;
            case unit::vw:      value = value * ctx.vw / 100.0; break;
            case unit::vh:      value = value * ctx.vh / 100.0; break;
            case unit::vi:      value = value * ctx.vi / 100.0; break;
            case unit::vb:      value = value * ctx.vb / 100.0; break;
            case unit::vmin:    value = value * ctx.vmin / 100.0; break;
            case unit::vmax:    value = value * ctx.vmax / 100.0; break;
                break;
            default: log_throw("Unhandled unit {}", static_cast<unsigned>(m_unit));
        }
        if(value > 0) {
            return std::clamp<float>(value, 1.0f, std::numeric_limits<float>::max());
        }
        return 0;
    }

    std::string css_length::to_string()
    {
        if(m_is_percentage) {
            return std::format("{}%", m_number);
        }
        return std::format("{}{}", m_number, magic_enum::enum_name(m_unit));
    }

}
