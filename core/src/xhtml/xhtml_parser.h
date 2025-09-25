#pragma once

#include <string_view>

#include "xhtml_document.h"
#include "xhtml_element.h"

namespace xhtml {
    document_ptr parse(std::string_view str);
}
