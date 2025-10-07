#pragma once

#include <string>
#include <magic_enum/magic_enum_all.hpp>

namespace css {

    // https://drafts.csswg.org/css-backgrounds-3/#typedef-line-style
    enum class css_line_style {
        none, hidden, dotted, dashed, solid, lsdouble, groove, ridge, inset, outset,
    };

    static inline std::string to_string(css_line_style ls) {
        return std::string{ magic_enum::enum_name(ls) };
    }

}
