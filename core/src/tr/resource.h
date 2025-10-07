#pragma once

#include <string>
#include <string_view>
#include <json.hpp>

namespace tr {
    namespace resource {
        void set_resource_path(std::string_view base_path);
        const std::string& get_resource_path();
        std::string load(std::string_view filename);
        std::vector<uint8_t> load_binary(std::string_view filename);
        nlohmann::json load_json(std::string_view filename);
        std::string get_stem(std::string_view filename);
        std::string get_relative_path(std::string_view filename);
        std::string parent_path_and_stem(std::string_view filename);

        bool write_json(std::string_view filename, const nlohmann::json& json, bool override);
        bool write_binary(std::string_view filename, const std::vector<uint8_t>& data);
    }
}
