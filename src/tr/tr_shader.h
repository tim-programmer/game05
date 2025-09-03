#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "tr_color_target.h"
#include "tr_texture.h"

namespace tr {

struct shader_object_impl;

class shader_object;
using shader_map = std::map<std::string, shader_object>;

class pipeline_factory;

// Main shader program class that encapsulates several shaders.
class shader_object final
{
public:
    //static shader_object create(std::string_view api, const nlohmann::json& cfg);

    ~shader_object();
    void apply() const;
    void bind_texture(const std::vector<std::string>& bindname, const texture_object& texobj);
    void set_color_target(const color_target_description& desc);
    
    std::any get_uniform_id(std::string_view name);
    void set_uniform(std::any id, const std::any& uniform, size_t length);

    // moveable
    shader_object(shader_object&&) noexcept = default;
    shader_object& operator=(shader_object&&) noexcept = default;

    // copyable
    shader_object(const shader_object&) noexcept = default;
    shader_object& operator=(const shader_object&) noexcept = default;

    // we let the factory creating class access to directly creating objects of this type.
    friend class pipeline_factory;
private:
    static shader_map create(const pipeline_factory& engine, const nlohmann::json& cfg);
    explicit shader_object(std::shared_ptr<shader_object_impl> impl, color_target ct, std::string_view name, const nlohmann::json& cfg);
    //explicit shader_object(std::string_view name, const std::vector<shader_ptr>& shaders);
    std::shared_ptr<shader_object_impl> m_pimpl{ };
    std::string m_name{ };
    color_target m_color_target;
};

}
