#pragma once

#include <string>
#include <string_view>

#include "nlohmann/json.hpp"

#include "tr_clip_scope.h"
#include "tr_color_target.h"
#include "tr_framebuffer.h"
#include "tr_shader.h"
#include "tr_texture.h"
#include "tr_vertex.h"
#include "tr_window.h"

namespace tr {

    /// @brief culling face
    enum class cull_face
    {
        back,               ///< Back face culling
        front,              ///< Front face culling
        front_and_back,     ///< Front and back face culling
    };

    /// @brief  Winding order
    enum class winding
    {
        ccw,    ///< Counter-clockwise winding.
        cw,     ///< Clockwise winding.
    };

    class pipeline_factory final
    {
    public:
        pipeline_factory(std::string_view resource_file);
        ~pipeline_factory() = default;

        void load();
        void destroy();

        shader_ptr get_shader(std::string_view name);

        framebuffer create_framebuffer(size_t width, size_t height);
        texture_object_ptr create_texture(std::string_view filename, bool inverted = true);
        texture_object_ptr create_empty_texture(size_t width, size_t height, tr::data_format dfmt);
        texture_object_ptr create_texture_from_memory(const std::vector<uint8_t>& data, size_t width, size_t height, size_t depth, tr::data_format dfmt);
        vertex_object create_vertex_object();
        window_object create_window(std::string_view caption, size_t screen_width, size_t screen_height, bool fullscreen);
        color_target_ptr create_color_target(const color_target_description& desc);
        scoped_object_ptr create_clip_scope(float x1, float y1, float x2, float y2);
        shader_ptr create_shader(const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list);

        const std::string& api_name() const { return m_api; }

        void set_culling(cull_face f = cull_face::back, winding w = winding::ccw);
        void enable_culling(bool en = true);

        void enable_debugging(bool en = true);

        // Helper functions to return all the graphics API extensions that are active
        std::vector<std::string> list_extensions();
    private:
        pipeline_factory() = delete;       
        shader_map create_shaders(const nlohmann::json& cfg);
        std::string m_resource_file;
        std::string m_api;
        shader_map m_shaders;
        nlohmann::json m_resources;
    };
}
