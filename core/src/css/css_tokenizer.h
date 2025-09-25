#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <spdlog/spdlog.h>

#include "css_token.h"
#include "utf8_decode.h"

namespace css {

    css_token_list css_tokenizer(std::string_view utf8);

}
