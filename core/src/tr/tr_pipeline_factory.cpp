#include <glad/gl.h>
#include <spdlog/spdlog.h>

#include "resource.h"
#include "tr_pipeline_factory.h"
#include "core_util.h"

namespace tr {

    std::string gl_error_to_string(GLenum err)
    {
        switch (err) {
        case GL_NO_ERROR:                       return "GL_NO_ERROR";
        case GL_INVALID_ENUM:                   return "GL_INVALID_ENUM";
        case GL_INVALID_INDEX:                  return "GL_INVALID_INDEX";
        case GL_INVALID_VALUE:                  return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:              return "GL_INVALID_OPERATION";
        case GL_STACK_OVERFLOW:                 return "GL_STACK_OVERFLOW";
        case GL_STACK_UNDERFLOW:                return "GL_STACK_UNDERFLOW";
        case GL_OUT_OF_MEMORY:                  return "GL_OUT_OF_MEMORY";
        case GL_INVALID_FRAMEBUFFER_OPERATION:  return "GL_INVALID_FRAMEBUFFER_OPERATION";
        case GL_TABLE_TOO_LARGE_EXT:            return "GL_TABLE_TOO_LARGE_EXT";
        case GL_TEXTURE_TOO_LARGE_EXT:          return "GL_TEXTURE_TOO_LARGE_EXT";
        case GL_CONTEXT_LOST:                   return "GL_CONTEXT_LOST";
        default:
            return fmt::format("Unrecognised opengl error 0x{:04x}", err);
        }
    }
    void GLAPIENTRY glDebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
    {
        (void)length; // Unused parameter
        (void)userParam; // Unused parameter

        std::string str_id{ gl_error_to_string(id) };

        if(type == GL_DEBUG_TYPE_ERROR) {
            spdlog::critical("** GL ERROR ** source = 0x{:x}, id = {}, severity = 0x{:x}, message = {}", source, str_id, severity, message);
            log_throw("Fatal Open GL Error");
        } else {
            // spdlog::debug("source = 0x{:x}, id = {}, severity = 0x{:x}, message = {}", source, str_id, severity, message);
        }
    }

    /// @note to future self, using braced initialisation of resources_ causes it to wrap the returned object as an json array
    // https://json.nlohmann.me/home/faq/#brace-initialization-yields-arrays
    pipeline_factory::pipeline_factory(std::string_view resource_file)
        : m_resource_file(resource_file) 
    {
    }

    void pipeline_factory::load()
    {
        m_resources = resource::load_json(m_resource_file);
        m_api_string = m_resources["api"].get<std::string>();
        if(m_api_string == "vulkan") {
            m_api = api::vulkan;
        } else if(m_api_string == "dx12") {
            m_api = api::dx12;
        } else {
            m_api = api::opengl;
        }
    }

    void pipeline_factory::destroy()
    {
        m_shaders.clear();
    }

    window_object pipeline_factory::createWindow(std::string_view caption, bool fullscreen)
    {
        return window_object(caption, fullscreen);
    }

    framebuffer pipeline_factory::create_framebuffer(size_t width, size_t height)
    {
        return framebuffer::create(*this, width, height);
    }

    vertex_object pipeline_factory::create_vertex_object()
    {
        return vertex_object::create(m_api_string);
    }

    texture_object_ptr pipeline_factory::create_texture(std::string_view filename, bool inverted)
    {
        return texture_object::create(m_api_string, filename, inverted);
    }

    texture_object_ptr pipeline_factory::create_texture_from_memory(const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
    {
        return texture_object::create_from_memory(m_api_string, data, width, height, channels, dfmt);
    }

    texture_object_ptr pipeline_factory::create_empty_texture(size_t width, size_t height, tr::data_format dfmt)
    {
        // XXX fixme the 4 below
        return texture_object::create_empty_texture(m_api_string, width, height, 4, dfmt);
    }

    shader_map pipeline_factory::create_shaders(const nlohmann::json& cfg)
    {
        return shader_object::create(*this, cfg);
    }

    shader_ptr pipeline_factory::create_shader(const std::string& program_name, const std::vector<std::map<std::string, std::string>>& shader_list)
    {
        return shader_object::create(*this, program_name, shader_list);
    }

    shader_ptr pipeline_factory::get_shader(std::string_view name)
    {
        if(m_shaders.empty()) {
            m_shaders = create_shaders(m_resources["shaders"]);
        }
        
        auto it = m_shaders.find(std::string(name));
        if(it != m_shaders.end()) {
            return it->second;
        } else {
            spdlog::critical("Shader with name '{}' was not found.", name);
            throw std::runtime_error("");
        }
    }

    color_target_ptr pipeline_factory::create_color_target(const color_target_description& desc)
    {
        return color_target::create(m_api_string, desc);
    }

    scoped_object_ptr pipeline_factory::create_clip_scope(float x1, float y1, float x2, float y2)
    {
        return clip_scope::create(*this, x1, y1, x2, y2);
    }

    std::vector<std::string> pipeline_factory::list_extensions()
    {
        std::vector<std::string> extensions;
        if(m_api == api::opengl) {
            GLint extension_cnt = 0; 
            glGetIntegerv(GL_NUM_EXTENSIONS, &extension_cnt);
            extensions.reserve(extension_cnt);

            // Dump all OpenGL extensions
            for(auto n = 0; n != extension_cnt; ++n) {
                const GLubyte* ext = glGetStringi(GL_EXTENSIONS, n);
                if(!ext) {
                    spdlog::warn("Failed to get OpenGL extension {}: {}", n, glGetError() );
                } else {
                    extensions.emplace_back(reinterpret_cast<const char*>(ext));
                }
            }
        }
        return extensions;
    }

    void pipeline_factory::enableDebugging(bool en)
    {
        if(m_api == api::opengl && GLAD_GL_KHR_debug) {
            if(en) {
                glEnable(GL_DEBUG_OUTPUT);
                glDebugMessageCallback(glDebugCallback, 0);
            } else {
                glDisable(GL_DEBUG_OUTPUT);
                glDebugMessageCallback(glDebugCallback, 0);
            }
        }
    }

    void pipeline_factory::setCulling(cull_face f, winding w)
    {
        if(m_api == api::opengl) {
            glCullFace(f == cull_face::front_and_back ? GL_FRONT_AND_BACK : f == cull_face::back ? GL_BACK : GL_FRONT);
            glFrontFace(w == winding::ccw ? GL_CCW : GL_CW);
        }
    }

    void pipeline_factory::enableCulling(bool en)
    {
        if(m_api == api::opengl) {
            if(en) {
                glEnable(GL_CULL_FACE);
            } else {
                glDisable(GL_CULL_FACE);
            }
        }
    }

    void pipeline_factory::setViewport(const glm::ivec2& xy, const glm::ivec2& wh)
    {
        if(m_api == api::opengl) {
            glViewport(xy.x, xy.y, wh.x, wh.y);
        } else if(m_api == api::vulkan) {
            // vkCmdSetViewport
        } else if(m_api == api::dx12) {
            // ??
        }
    }

    void pipeline_factory::clear(const glm::vec4& color, unsigned mask)
    {
        glClearColor(color.r, color.g, color.b, color.a);
        if(m_api == api::opengl) {
            GLbitfield bitmask = 0;
            if(mask & clear_color) {
                 bitmask |= GL_COLOR_BUFFER_BIT;
            }
            if(mask & clear_depth) {
                 bitmask |= GL_DEPTH_BUFFER_BIT;
            }
            if(mask & clear_stencil) {
                 bitmask |= GL_STENCIL_BUFFER_BIT;
            }
            glClear(bitmask);
        }
    }
}
