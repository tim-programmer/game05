#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace xhtml {

    struct attribute
    {
        ~attribute() = default;
        std::string m_name;
        std::string m_value;
    };

    using attribute_ptr = std::unique_ptr<attribute>;
    using attribute_map = std::map<std::string, attribute>;

}
