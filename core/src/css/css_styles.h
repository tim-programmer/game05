#pragma once

#include "styles/css_angle.h"
#include "styles/css_color.h"
#include "styles/css_gradient.h"
#include "styles/css_image.h"
#include "styles/css_line_style.h"
#include "styles/css_length.h"
#include "styles/css_position.h"

namespace css {

    enum class css_box_edge {
        content_box,
        padding_box,
        border_box,
        margin_box,
        fill_box,
        stroke_box,
        view_box,
    };

}