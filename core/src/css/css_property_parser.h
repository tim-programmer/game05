#pragma once

#include "css_property.h"

namespace css {
    namespace parse {

        bool parse_property(property_list& p, const std::string& name, const css_token_list& values, bool important);

    }
}
