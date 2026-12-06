#include <spdlog/spdlog.h>

#include "resource.h"
#include "tr_graphics_api.h"
#include "core_util.h"

#include "glapi/glapi.h"
#include "glapi/framebuffer.h"
#include "glapi/texture.h"
#include "glapi/vertex.h"
#include "glapi/wireframe.h"

namespace tr {
    namespace gl {
        GLenum data_format_to_gl(data_format t)
        {
            switch(t)
            {
                case data_format::INT8:                  return GL_BYTE;
                case data_format::UINT8:                 return GL_UNSIGNED_BYTE;
                case data_format::INT16:                 return GL_SHORT;
                case data_format::UINT16:                return GL_UNSIGNED_SHORT;
                case data_format::INT32:                 return GL_INT;
                case data_format::UINT32:                return GL_UNSIGNED_INT;
                case data_format::FLOAT16:               return GL_HALF_FLOAT;
                case data_format::FLOAT32:               return GL_FLOAT;
                case data_format::FIXED16:               return GL_FIXED;
                case data_format::INT_2_10_10_10_REV:    return GL_INT_2_10_10_10_REV;
                case data_format::UINT_2_10_10_10_REV:   return GL_UNSIGNED_INT_2_10_10_10_REV;
                case data_format::UINT_11F_10F_10F_REV:  return GL_UNSIGNED_INT_10F_11F_11F_REV;
                case data_format::BGRA:                  return GL_BGRA;
                case data_format::MAT4:                  return GL_FLOAT;
                case data_format::RGBA:                  return GL_RGBA;
                case data_format::ARGB:                  return GL_RGBA;
            }
            log_throw("Unable to convert from the given vertex format {}", static_cast<unsigned>(t));
            return GL_FALSE;
        }

        GLenum primitive_to_gl(primitive p)
        {
            switch(p)
            {
                case primitive::points:             return GL_POINTS;
                case primitive::lines:              return GL_LINES;
                case primitive::line_strips:        return GL_LINE_STRIP;
                case primitive::line_loops:         return GL_LINE_LOOP;
                case primitive::triangles:          return GL_TRIANGLES;
                case primitive::triangle_strips:    return GL_TRIANGLE_STRIP;
                case primitive::patches:            return GL_PATCHES;
            }
            log_throw("Unable to convert from the given primitive type {}", static_cast<unsigned>(p));
            return GL_FALSE;
        }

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
            (void)length;
            (void)userParam;

            if (type == GL_DEBUG_TYPE_ERROR)
                spdlog::error("** GL ERROR ** source = 0x{:x}, id = 0x{:x}, severity = 0x{:x}, message = {}", source, id, severity, message);
        }

        GLenum convert_blend_factor(blend_factor bf)
        {
            switch (bf) {
                case blend_factor::zero:                        return GL_ZERO;
                case blend_factor::one:                         return GL_ONE;
                case blend_factor::src_color:                   return GL_SRC_COLOR;
                case blend_factor::one_minus_src_color:         return GL_ONE_MINUS_SRC_COLOR;
                case blend_factor::dst_color:                   return GL_DST_COLOR;
                case blend_factor::one_minus_dst_color:         return GL_ONE_MINUS_DST_COLOR;
                case blend_factor::src_alpha:                   return GL_SRC_ALPHA;
                case blend_factor::one_minus_src_alpha:         return GL_ONE_MINUS_SRC_ALPHA;
                case blend_factor::dst_alpha:                   return GL_DST_ALPHA;
                case blend_factor::one_minus_dst_alpha:         return GL_ONE_MINUS_DST_ALPHA;
                case blend_factor::const_color:                 return GL_CONSTANT_COLOR;
                case blend_factor::one_minus_const_color:       return GL_ONE_MINUS_CONSTANT_COLOR;
                case blend_factor::src_alpha_saturate:          return GL_SRC_ALPHA_SATURATE;
            }
            log_throw("Unknown blend factor. {}", static_cast<int>(bf));
        }

        GLenum convert_blend_op(blend_op op)
        {
            switch(op) {
                case blend_op::add:                 return GL_FUNC_ADD;
                case blend_op::subtract:            return GL_FUNC_SUBTRACT;
                case blend_op::reverse_subtract:    return GL_FUNC_REVERSE_SUBTRACT;
                case blend_op::min:                 return GL_MIN;
                case blend_op::max:                 return GL_MAX;
            }
            log_throw("Unknown blend operation. {}", static_cast<int>(op));
        }

        struct color_target_impl final : public color_target::impl
        {
            bool m_blend_enabled{ true };
            GLenum m_src_color_blend_factor{ GL_SRC_ALPHA };
            GLenum m_dst_color_blend_factor{ GL_ONE_MINUS_SRC_ALPHA };
            GLenum m_src_alpha_blend_factor{ GL_SRC_ALPHA };
            GLenum m_dst_alpha_blend_factor{ GL_ONE_MINUS_SRC_ALPHA };
            GLenum m_color_blend_op{ GL_FUNC_ADD };
            GLenum m_alpha_blend_op{ GL_FUNC_ADD };

            color_target_impl() = default;

            void apply() const override
            {
                if(m_blend_enabled) {
                    glEnable(GL_BLEND);
                    glBlendFuncSeparate(m_src_color_blend_factor, m_dst_color_blend_factor, m_src_alpha_blend_factor, m_dst_alpha_blend_factor);
                    glBlendEquationSeparate(m_color_blend_op, m_alpha_blend_op);
                } else {
                    glDisable(GL_BLEND);
                }
            }

            void update(const color_target_description& desc) override
            {
                m_blend_enabled = desc.m_blend_enabled;
                m_src_color_blend_factor = convert_blend_factor(desc.m_src_color_blend_factor);
                m_dst_color_blend_factor = convert_blend_factor(desc.m_dst_color_blend_factor);
                m_src_alpha_blend_factor = convert_blend_factor(desc.m_src_alpha_blend_factor);
                m_dst_alpha_blend_factor = convert_blend_factor(desc.m_dst_alpha_blend_factor);
                m_color_blend_op = convert_blend_op(desc.m_color_blend_op);
                m_alpha_blend_op = convert_blend_op(desc.m_alpha_blend_op);
            }

            ~color_target_impl() { }
        };

        struct clip_scope_impl : public clip_scope::impl
        {
            clip_scope_impl(graphics_api* api) : impl(api) {}
            void apply(const clip_scope& scope) const override 
            {
                // Note: OpenGL's Y axis for glScissor is inverted relative to our coordinate system.
                // So we have to do a bit of math here to convert.
                // Also note that glScissor takes the lower-left corner and width/height, whereas
                // we store the upper-left and lower-right corners.
                const auto& rect = scope.clip();
                const auto& viewp = m_api->getViewport();
                glScissor(rect.x, viewp.w - rect.w, rect.z, viewp.w - rect.y);
                glEnable(GL_SCISSOR_TEST);
            }
            void unapply(const clip_scope&) const override
            {
                glDisable(GL_SCISSOR_TEST);
            }
        };

        // N.B. this is not at all efficient, but it's only for debugging purposes.
        struct viewport_impl : public viewport::impl
        {
            mutable GLint m_previous[4];
            
            explicit viewport_impl(int x, int y, int width, int height)
                : m_x(x)
                , m_y(y)
                , m_width(width)
                , m_height(height)
            { 
            }

            void apply() const override
            {
                glGetIntegerv(GL_VIEWPORT, m_previous);
                glViewport(m_x, m_y, m_width, m_height);
            }

            void unapply() const override
            {
                // No unapply action needed for viewport
                glViewport(m_previous[0], m_previous[1], m_previous[2], m_previous[3]);
            }

            int m_x{ 0 };
            int m_y{ 0 };
            int m_width{ 0 };
            int m_height{ 0 };
        };

    } // namespace gl

    /// @note to future self, using braced initialisation of resources_ causes it to wrap the returned object as an json array
    // https://json.nlohmann.me/home/faq/#brace-initialization-yields-arrays
    graphics_api::graphics_api(std::string_view resource_file)
        : m_resource_file(resource_file) 
    {
    }

    void graphics_api::load()
    {
        m_shaders.clear();
        m_resource_shaders_loaded = false;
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

    void graphics_api::destroy()
    {
        m_shaders.clear();
        m_resource_shaders_loaded = false;
    }

    window_object graphics_api::createWindow(std::string_view caption, bool fullscreen)
    {
        return window_object(caption, fullscreen);
    }

    framebuffer graphics_api::createFramebuffer(size_t width, size_t height)
    {
        if(m_api == api::opengl) {
            return framebuffer{ 
                std::unique_ptr<gl::framebuffer_impl>(new gl::framebuffer_impl(width, height)), 
                vertex_object{ std::make_unique<gl::vertex_object_impl>() }, 
                width, 
                height 
            };
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    vertex_object graphics_api::createVertexObject()
    {
        if(m_api == api::opengl) {
            return vertex_object{ std::make_unique<gl::vertex_object_impl>() };
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::createTexture(std::string_view filename, bool inverted, bool use_rp)
    {
        if(m_api == api::opengl) {
            return tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), filename, inverted, use_rp));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::createTextureFromJson(const nlohmann::json& cfg)
    {
        if(m_api == api::opengl) {
            return tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), cfg));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::createTextureFromToml(const toml::value& cfg)
    {
        if(m_api == api::opengl) {
            return tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), cfg));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::createTextureFromMemory(const std::vector<uint8_t>& data, size_t width, size_t height, size_t channels, tr::data_format dfmt)
    {
        if(m_api == api::opengl) {
            return tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), data, width, height, channels, dfmt));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::createEmptyTexture(size_t width, size_t height, tr::data_format dfmt)
    {
        // XXX fixme the 4 below
        if(m_api == api::opengl) {
            return tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), width, height, 4, dfmt));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::loadSvgFromFile(std::string_view filename, size_t width, size_t height, std::string_view stylesheet_file)
    {
        if(m_api == api::opengl) {
            // XXX fixme the 4 below
            // XXX fixme data format -- is it correct.
            auto texp = tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), width, height, 4, data_format::UINT8));
            texp->loadSvgFromFile(filename, stylesheet_file);
            return texp;
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_object_ptr graphics_api::loadSvgFromString(const std::string& data, size_t width, size_t height, const std::string& stylesheet)
    {
        if(m_api == api::opengl) {
            // XXX fixme the 4 below
            // XXX fixme data format -- is it correct.
            auto texp = tr::texture_object_ptr(new texture_object(std::make_unique<gl::texture_impl>(), width, height, 4, data_format::UINT8));
            texp->loadSvgFromMemory(data, stylesheet);
            return texp;
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    shader_map graphics_api::createShaders(const nlohmann::json& cfg)
    {
        return shader_object::create(*this, cfg);
    }

    shader_ptr graphics_api::createShader(const std::string& name, const std::vector<std::map<std::string, std::string>>& shader_list)
    {
        auto it = m_shaders.find(name);
        if (it != m_shaders.end())
            return it->second;
        auto shader = shader_object::create(*this, name, shader_list);
        m_shaders.emplace(name, shader);
        return shader;
    }

    shader_ptr graphics_api::getShader(std::string_view name)
    {
        if (!m_resource_shaders_loaded) {
            if (m_resources.is_object() && m_resources.contains("shaders")) {
                for (auto& [shader_name, shader] : createShaders(m_resources["shaders"]))
                    m_shaders.try_emplace(shader_name, std::move(shader));
            }
            m_resource_shaders_loaded = true;
        }

        auto it = m_shaders.find(std::string(name));
        if (it != m_shaders.end())
            return it->second;
        log_throw("Shader with name '{}' was not found.", name);
    }

    color_target_ptr graphics_api::createColorTarget(const color_target_description& desc)
    {
        if(m_api == api::opengl) {
            return std::shared_ptr<color_target>(new color_target(std::make_unique<gl::color_target_impl>(), desc));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    /// @brief Enables alpha blending if the supplied parameter is true. Blending is
    /// completely disabled if thge parameter is false.
    /// This is a pretty common operation so we provide a helper function for it.
    /// @param[in] en True to enable alpha blending. False to completely disable blenbding.
    void graphics_api::enableAlphaBlending(bool en)
    {
        // XXX figure out interoperability with color target api to cache so we don't
        // have to set glBlendFunc every time.
        if(m_api == api::opengl) {
            if(en) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glBlendEquation(GL_FUNC_ADD);
            } else {
                glDisable(GL_BLEND);
            }
        }
    }

    void graphics_api::enableDepthTesting(bool en)
    {
        if(m_api == api::opengl) {
            if(en) {
                glDepthMask(GL_TRUE);
                glEnable(GL_DEPTH_TEST);
            } else {
                glDepthMask(GL_FALSE);
                glDisable(GL_DEPTH_TEST);
            }
        }
    }

    std::unique_ptr<scoped_object<clip_scope>> graphics_api::createClipScope(const glm::vec4& rect)
    {
        return createClipScope(rect.x, rect.y, rect.z, rect.w);
    }

    std::unique_ptr<scoped_object<clip_scope>> graphics_api::createClipScope(float x1, float y1, float x2, float y2)
    {
        if(m_api == api::opengl) {
            return std::unique_ptr<scoped_object<clip_scope>>{ 
                new clip_scope(std::unique_ptr<clip_scope::impl>(new gl::clip_scope_impl(this)), x1, y1, x2, y2)
            };
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    std::vector<std::string> graphics_api::listExtensions() const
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

    void graphics_api::enableDebugging(bool en) const
    {
        if (m_api == api::opengl && GLAD_GL_KHR_debug) {
            if (en) {
                glEnable(GL_DEBUG_OUTPUT);
                glDebugMessageCallback(gl::glDebugCallback, nullptr);
            } else {
                glDisable(GL_DEBUG_OUTPUT);
                glDebugMessageCallback(nullptr, nullptr);
            }
        }
    }

    void graphics_api::setCulling(cull_face f, winding w) const
    {
        if(m_api == api::opengl) {
            glCullFace(f == cull_face::front_and_back ? GL_FRONT_AND_BACK : f == cull_face::back ? GL_BACK : GL_FRONT);
            glFrontFace(w == winding::ccw ? GL_CCW : GL_CW);
        }
    }

    void graphics_api::enableCulling(bool en) const
    {
        if(m_api == api::opengl) {
            if(en) {
                glEnable(GL_CULL_FACE);
            } else {
                glDisable(GL_CULL_FACE);
            }
        }
    }

    void graphics_api::setViewportInternal()
    {
        if(m_api == api::opengl) {
            glViewport(
                static_cast<GLint>(m_view_port.x), 
                static_cast<GLint>(m_window_height - m_view_port.y - m_view_port.w),
                static_cast<GLsizei>(m_view_port.z), 
                static_cast<GLsizei>(m_view_port.w)
            );
        } else if(m_api == api::vulkan) {
            // vkCmdSetViewport
        } else if(m_api == api::dx12) {
            // ??
        }
    }

    void graphics_api::setViewport(int x, int y, int width, int height)
    {
        // cache the viewport for reference
        m_view_port = glm::vec4(
            static_cast<float>(x), 
            static_cast<float>(y), 
            static_cast<float>(width), 
            static_cast<float>(height)
        );
        setViewportInternal();
    }

    void graphics_api::setViewport(const glm::vec4& rect)
    {
        m_view_port = rect;
        setViewportInternal();
    }


    void graphics_api::setViewport(const glm::ivec2& xy, const glm::ivec2& wh)
    {
        // cache the viewport for reference
        m_view_port = glm::vec4(
            static_cast<float>(xy.x), 
            static_cast<float>(xy.y), 
            static_cast<float>(wh.x), 
            static_cast<float>(wh.y)
        );
        setViewportInternal();
    }

    void graphics_api::clear(const glm::vec4& color, unsigned mask)
    {
        if(m_api == api::opengl) {
            glClearColor(color.r, color.g, color.b, color.a);
            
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

    debug::wireframe graphics_api::createWireFrame(debug::wireframe::shape s, const glm::vec3& origin, const glm::vec3& end, const glm::vec4& color)
    {
        if(m_api == api::opengl) {
            return debug::wireframe{ std::make_unique<debug::gl::wireframe_impl>(s, origin, end, color) };
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    texture_atlas_ptr graphics_api::createTextureAtlas(std::string_view name)
    {
        if(m_api == api::opengl) {
            return texture_atlas_ptr(new texture_atlas(name));
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    std::unique_ptr<scoped_object<viewport>> graphics_api::createViewPortScope(int x, int y, int width, int height)
    {
        if(m_api == api::opengl) {
            return std::unique_ptr<scoped_object<viewport>>{ 
                new viewport(std::unique_ptr<viewport::impl>(new gl::viewport_impl(x, y, width, height)))
            };
        } else {
            log_throw("API not supported: {}", api_name());
        }
    }

    std::unique_ptr<scoped_object<viewport>> graphics_api::createViewPortScope(const glm::ivec4& rect)
    {
        return createViewPortScope(rect.x, rect.y, rect.z, rect.w);
    }
}
