#pragma once

#include <string_view>
#include <vector>

std::vector<uint32_t> utf8_to_cp(std::string_view str);
std::string cp_to_utf8(const std::vector<uint32_t>& codepoints);