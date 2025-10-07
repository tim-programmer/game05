#pragma once

#include "css.h"

namespace css {

    std::optional<stylesheet> parse_stylesheet(std::string_view title, std::string_view utf8);

}