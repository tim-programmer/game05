#include <spdlog/spdlog.h>
#include <glm/glm.hpp>
#include <glad/gl.h>

#include "tr_pipeline_factory.h"
#include "tr_framebuffer.h"

namespace tr {

    struct basic_vt
    {
        glm::vec3 pos;
        glm::vec2 tex;
    };

    struct framebuffer_impl
    {
        framebuffer_impl() = default;
        explicit framebuffer_impl(size_t, size_t) {}
        virtual ~framebuffer_impl() = default;
        virtual void apply() = 0;
        virtual void unapply() = 0;
        virtual void bind_texture() = 0;
        virtual void unbind() = 0;
        virtual void resize(size_t, size_t) = 0;
        virtual unsigned fbo_id() const noexcept = 0;
        virtual int tex_id() const noexcept = 0;
        virtual void set_clear_color(float r, float g, float b, float a) = 0;
        virtual void buffer_clear(buffer_bits) = 0;
        virtual void enable_depth_test(bool en) = 0;
    };


    struct gl_framebuffer_impl final : public framebuffer_impl
    {
        explicit gl_framebuffer_impl(size_t width, size_t height)
            : framebuffer_impl(width, height)
        {
            glGenFramebuffers(1, &m_fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

            glGenTextures(1, &m_tex);
            glBindTexture(GL_TEXTURE_2D, m_tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_tex, 0);

            glGenRenderbuffers(1, &m_rbo);
            glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_rbo);

            // GLenum draw_buffer = GL_COLOR_ATTACHMENT0;
            // glDrawBuffers(1, &draw_buffer);

            if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                spdlog::critical("Framebuffer was not complete.");
                throw std::runtime_error("");
            }
        }

        ~gl_framebuffer_impl() override = default;
        
        void apply() override 
        {
            if(m_fbo == 0) {
                spdlog::critical("Trying to bind an invalid framebuffer object.");
                throw std::runtime_error("");
            }
            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

            glClearColor(m_clear_color.r, m_clear_color.g, m_clear_color.b, m_clear_color.a);
            if(m_clear_bits != GL_NONE) {
                glClear(m_clear_bits);
            }

            if(m_depth_test_enabled) {
                glEnable(GL_DEPTH_TEST);
            } else {
                // XXX should we read the current depth test state and
                // disable it here??
                // Or track depth testing in a different module
            }
        }
        
        void unapply() override 
        {
            if(m_depth_test_enabled) {
                glDisable(GL_DEPTH_TEST);
            }

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        void bind_texture() override
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_tex);            
        }

        void unbind() override
        {
            // These unbind the current frame buffer, render buffer and texture.
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }

        void resize(size_t width, size_t height) override
        {
            glBindTexture(GL_TEXTURE_2D, m_tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            glBindTexture(GL_TEXTURE_2D, 0);

            glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }

        void set_clear_color(float r, float g, float b, float a) override
        {
            m_clear_color.r = r;
            m_clear_color.g = g;
            m_clear_color.b = b;
            m_clear_color.a = a;
        }

        void buffer_clear(buffer_bits bits) override
        {
            m_clear_bits = GL_NONE;
            if(bits & buffer_bits::color) {
                m_clear_bits |= GL_COLOR_BUFFER_BIT;
            }
            if(bits & buffer_bits::depth) {
                m_clear_bits |= GL_DEPTH_BUFFER_BIT;
            }
            if(bits & buffer_bits::stencil) {
                m_clear_bits |= GL_STENCIL_BUFFER_BIT;
            }
        }

        void enable_depth_test(bool en) override
        {
            m_depth_test_enabled = en;
        }

        unsigned fbo_id() const noexcept override { return m_fbo; }
        int tex_id() const noexcept override { return m_tex; }

        /// @brief  Frame buffer object.
        unsigned m_fbo{ 0 };
        /// @brief  Render buffer object.
        unsigned m_rbo{ 0 };
        /// @brief ID for the texture bound to the framebuffer.
        unsigned m_tex{ 0 };

        glm::vec4 m_clear_color{ 0.0f, 0.0f, 0.0f, 1.0f };
        GLenum m_clear_bits{ GL_COLOR_BUFFER_BIT };
        bool m_depth_test_enabled{ true };
    };

    framebuffer framebuffer::create(pipeline_factory& engine, size_t width, size_t height)
    {
        return framebuffer(engine, width, height);
    }

    framebuffer::framebuffer(pipeline_factory& engine, size_t width, size_t height)
        : scoped_object{}
        , m_width{ width }
        , m_height{ height }
        , m_vto{ engine.create_vertex_object() }
    {
        if(engine.api_name() == "opengl") {
            m_pimpl = std::unique_ptr<gl_framebuffer_impl>(new gl_framebuffer_impl(width, height));
        } else {
            spdlog::critical("Unrecognised graphics pipeline given {}.", engine.api_name());
            throw std::runtime_error("");
        }

        unbind();

        tr::vertex_format_list_t vertex_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "framebuffer:basic_vt:pos", 0, 3, tr::data_format::FLOAT32, offsetof(basic_vt, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "framebuffer:basic_vt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(basic_vt, tex) },
        };

        m_vto.add<basic_vt>(vertex_fmt);
        m_vto.build(false);

        update_vertex_buffer();
    }

    void framebuffer::update_vertex_buffer()
    {
        const basic_vt vertex_data[6] = {
            { { -1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f } },
            { { -1.0f,  1.0f, 0.0f }, { 0.0f, 1.0f } },
            { {  1.0f,  1.0f, 0.0f }, { 1.0f, 1.0f } },
            { {  1.0f,  1.0f, 0.0f }, { 1.0f, 1.0f } },
            { {  1.0f, -1.0f, 0.0f }, { 1.0f, 0.0f } },
            { { -1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f } },
        };

        m_vto.update(vertex_object::update_type::vertex, 0, vertex_data, 6, sizeof(basic_vt));
    }

    void framebuffer::unbind()
    {
        m_pimpl->unbind();
    }

    void framebuffer::apply()
    {
        m_pimpl->apply();
    }

    void framebuffer::unapply()
    {
        m_pimpl->unapply();
    }

    unsigned framebuffer::fbo_id() const noexcept
    {
        return m_pimpl->fbo_id();
    }

    void framebuffer::resize(size_t width, size_t height)
    {
        m_width = width;
        m_height = height;
        m_pimpl->resize(m_width, m_height);
        update_vertex_buffer();
    }

    framebuffer::~framebuffer()
    {
    }

    void framebuffer::set_clear_color(const glm::u8vec4& color) noexcept
    {
        m_pimpl->set_clear_color(
            static_cast<float>(color.r) / 255.0f, 
            static_cast<float>(color.g) / 255.0f, 
            static_cast<float>(color.b) / 255.0f, 
            static_cast<float>(color.a) / 255.0f
        );
    }

    void framebuffer::set_clear_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a) noexcept
    {
        m_pimpl->set_clear_color(
            static_cast<float>(r) / 255.0f, 
            static_cast<float>(g) / 255.0f, 
            static_cast<float>(b) / 255.0f, 
            static_cast<float>(a) / 255.0f
        );
    }

    void framebuffer::set_clear_color(const glm::vec4& color) noexcept
    {
        m_pimpl->set_clear_color(color.r, color.g, color.b, color.a);
    }

    void framebuffer::set_clear_color(float r, float g, float b, float a) noexcept
    {
        m_pimpl->set_clear_color(r, g, b, a);
    }

    void framebuffer::set_buffer_clear(buffer_bits bits) noexcept
    {
        m_pimpl->buffer_clear(bits);
    }

    void framebuffer::enable_depth_test(bool en) noexcept
    {
        m_pimpl->enable_depth_test(en);
    }

    void framebuffer::render(shader_object& shader) const
    {
        shader.apply();
        /// XXX remove the lookup here. i.e. cache the uniform id or make the shader more intelligent about
        // handling texture bind points.
        shader.set_uniform("texture1", 0, sizeof(int));

        m_vto.bind();
        m_pimpl->bind_texture();
        m_vto.draw();
    }

}
