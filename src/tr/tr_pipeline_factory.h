#pragma once

#include <string>
#include <string_view>

#include "nlohmann/json.hpp"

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

        void load(std::string_view filename);

        shader_object& get_shader(std::string_view name);

        framebuffer create_framebuffer(size_t width, size_t height);
        texture_object_ptr create_texture(std::string_view filename, bool inverted = true);
        texture_object_ptr create_texture_from_memory(const std::vector<uint8_t>& data, size_t width, size_t height, size_t depth, tr::data_format dfmt);
        vertex_object create_vertex_object();
        window_object create_window(std::string_view caption, size_t screen_width, size_t screen_height, bool fullscreen);

        const std::string& api_name() const { return m_api; }

        void set_culling(cull_face f = cull_face::back, winding w = winding::ccw);
        void enable_culling(bool en = true);

        void enable_debugging(bool en = true);

        // Helper functions to return all the graphics API extensions that are active
        std::vector<std::string> list_extensions();
    private:
        pipeline_factory() = delete;
        shader_map create_shaders(const nlohmann::json& cfg);
        std::string m_api{ };
        shader_map m_shaders{ };
        nlohmann::json m_resources;
    };
}
