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

class shader_object;
using shader_ptr = std::shared_ptr<shader_object>;
using shader_map = std::map<std::string, shader_ptr>;

class graphics_api;

// Main shader program class that encapsulates several shaders.
class shader_object final
{
public:
    struct shader_stage;
    using shader_stage_ptr = std::unique_ptr<shader_stage>;
    struct impl
    {
        impl() = default;
        explicit impl(const std::string&) {}
        virtual ~impl() = default;
        virtual std::vector<shader_stage_ptr> parse(std::string_view program_name, const nlohmann::json& cfg) = 0;
        virtual void compileAndLink(const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list) = 0;
        virtual void link(std::string_view name, const std::vector<shader_stage_ptr>& shader_list) = 0;
        virtual void apply() const = 0;
        virtual void bindTexture(const std::vector<std::string>& bindname, texture_object_ptr texobj) const = 0;
        virtual void setUniform(std::any id, const std::any& uniform, size_t length) const = 0;
        virtual void setUniform(std::any id, const texture_object_ptr& tex) const = 0;
        virtual int getAttributeLocation(std::string_view name) const = 0;
        virtual std::any getUniformId(std::string_view name) const = 0;
    };
    using impl_ptr = std::unique_ptr<shader_object::impl>;

    ~shader_object();
    void apply() const;
    void bindTexture(const std::vector<std::string>& bindnames, texture_object_ptr texobj);
    void setColorTarget(const color_target_ptr& ct);
    
    std::any getUniformId(std::string_view name);
    std::any getTextureUniform();
    void setTextureUniformName(std::string_view name);
    int getAttributeLocation(std::string_view name) const { return m_pimpl->getAttributeLocation(name); }
    void setUniform(std::any id, const std::any& uniform, size_t length);
    void setUniform(std::any id, const texture_object_ptr& tex);

    // we let the factory creating class access to directly creating objects of this type.
    friend class graphics_api;
private:
    static shader_map create(const graphics_api& engine, const nlohmann::json& cfg);
    static shader_ptr create(const graphics_api& engine, const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list);
    explicit shader_object(impl_ptr impl, const std::string& name, const nlohmann::json& cfg);
    explicit shader_object(impl_ptr impl, const std::string& name, const std::vector<std::map<std::string, std::string>>& shader_list);
    impl_ptr m_pimpl{ };
    std::string m_name{ };
    color_target_ptr m_color_target;
    std::any m_texture_uniform_id;  // Cached texture uniform ID
};

}
