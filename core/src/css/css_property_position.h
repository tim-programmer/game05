#pragma once

#include "css_property_length.h"

namespace css {

    struct css_position {
        enum class named{ left, right, x_start, x_end, y_start, y_end, block_start, block_end, inline_start, inline_end, start, end };
        css_length m_length;
    };
}
