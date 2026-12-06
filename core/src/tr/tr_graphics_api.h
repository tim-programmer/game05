#pragma once

#include <string>
#include <string_view>

#include "nlohmann/json.hpp"
#include "toml.hpp"

#include <glm/glm.hpp>

#include "tr_clip_scope.h"
#include "tr_color_target.h"
#include "tr_debug.h"
#include "tr_framebuffer.h"
#include "tr_shader.h"
#include "tr_texture.h"
#include "tr_vertex.h"
#include "tr_viewport.h"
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

    class graphics_api final
    {
    public:
        enum clear_mask{ clear_color = (1 << 0), clear_depth = (1 << 1), clear_stencil = (1 << 2), all = clear_color | clear_depth | clear_stencil };
        enum class api{ opengl, vulkan, dx12 };
        explicit graphics_api(std::string_view resource_file);
        ~graphics_api() = default;

        void load();
        void destroy();

        shader_ptr createShader(const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list);
        shader_ptr getShader(std::string_view name);

        framebuffer createFramebuffer(std::size_t width, std::size_t height);
        texture_object_ptr createTexture(std::string_view filename, bool inverted = true, bool use_rp = true);
        texture_object_ptr createTextureFromJson(const nlohmann::json& cfg);
        texture_object_ptr createTextureFromToml(const toml::value& cfg);
        texture_object_ptr createEmptyTexture(std::size_t width, std::size_t height, tr::data_format dfmt);
        texture_object_ptr createTextureFromMemory(const std::vector<uint8_t>& data, std::size_t width, std::size_t height, std::size_t depth, tr::data_format dfmt);
        vertex_object createVertexObject();
        window_object createWindow(std::string_view caption, bool fullscreen);
        color_target_ptr createColorTarget(const color_target_description& desc);
        
        std::unique_ptr<scoped_object<clip_scope>> createClipScope(float x1, float y1, float x2, float y2);
        std::unique_ptr<scoped_object<clip_scope>> createClipScope(const glm::vec4& rect);

        std::unique_ptr<scoped_object<viewport>> createViewPortScope(const glm::ivec4& rect);
        std::unique_ptr<scoped_object<viewport>> createViewPortScope(int x, int y, int width, int height);

        texture_object_ptr loadSvgFromFile(std::string_view filename, std::size_t width, std::size_t height, std::string_view stylesheet_file = std::string_view{ });
        texture_object_ptr loadSvgFromString(const std::string& data, std::size_t width, std::size_t height, const std::string& stylesheet = std::string{ });

        texture_atlas_ptr createTextureAtlas(std::string_view name);

        debug::wireframe createWireFrame(debug::wireframe::shape s, const glm::vec3& origin, const glm::vec3& end, const glm::vec4& color);

        void clear(const glm::vec4& color, unsigned mask = 0);
        void setViewport(const glm::ivec2& xy, const glm::ivec2& wh);
        void setViewport(int x, int y, int width, int height);
        void setViewport(const glm::vec4& rect);
        const glm::vec4& getViewport() const { return m_view_port; }

        const std::string& api_name() const { return m_api_string; }
        constexpr api getApi() const { return m_api; }

        void setWindowSize(int width, int height) { m_window_width = width; m_window_height = height; }

        void enableAlphaBlending(bool en = true);
        void enableDepthTesting(bool en = true);

        void setCulling(cull_face f = cull_face::back, winding w = winding::ccw) const;
        void enableCulling(bool en = true) const;

        void enableDebugging(bool en = true) const;

        // Helper functions to return all the graphics API extensions that are active
        std::vector<std::string> listExtensions() const;
    private:
        graphics_api() = delete;
        shader_map createShaders(const nlohmann::json& cfg);
        void setViewportInternal();
        std::string m_resource_file;
        std::string m_api_string;
        api m_api{ api::opengl };
        shader_map m_shaders;
        bool m_resource_shaders_loaded{ false };
        nlohmann::json m_resources;
        glm::vec4 m_view_port{ 0.0f };
        /// @brief Current window width
        int m_window_width{ 0 };
        /// @brief Current window height
        int m_window_height{ 0 };
    };
}
