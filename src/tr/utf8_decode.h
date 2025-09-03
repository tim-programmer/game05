#pragma once

#include <string_view>
#include <vector>

std::vector<uint32_t> utf8_to_cp(std::string_view str);
