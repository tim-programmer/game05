#include <spdlog/spdlog.h>
#include <glm/glm.hpp>
#include <glad/gl.h>

#include "tr_graphics_api.h"
#include "tr_framebuffer.h"
#include "core_util.h"

namespace tr {
    framebuffer::framebuffer(impl_ptr pimpl, vertex_object&& vto, size_t width, size_t height)
        : scoped_object{}
        , m_pimpl{ std::move(pimpl) }
        , m_width{ width }
        , m_height{ height }
        , m_vto{ std::move(vto) }
    {   
        unbind();

        tr::vertex_format_list_t vertex_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "framebuffer:basic_vt:pos", 0, 3, tr::data_format::FLOAT32, offsetof(basic_vt, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "framebuffer:basic_vt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(basic_vt, tex) },
        };

        m_vto.add<basic_vt>(vertex_fmt);
        m_vto.build(false);

        updateVertexBuffer();
    }

    void framebuffer::updateVertexBuffer()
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

    void framebuffer::apply() const 
    {
        m_pimpl->apply();
    }

    void framebuffer::unapply() const
    {
        m_pimpl->unapply();
    }

    void framebuffer::resize(size_t width, size_t height)
    {
        m_width = width;
        m_height = height;
        m_pimpl->resize(m_width, m_height);
        updateVertexBuffer();
    }

    framebuffer::~framebuffer()
    {
    }

    void framebuffer::setClearColor(const glm::u8vec4& color) noexcept
    {
        m_pimpl->setClearColor(
            static_cast<float>(color.r) / 255.0f, 
            static_cast<float>(color.g) / 255.0f, 
            static_cast<float>(color.b) / 255.0f, 
            static_cast<float>(color.a) / 255.0f
        );
    }

    void framebuffer::setClearColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a) noexcept
    {
        m_pimpl->setClearColor(
            static_cast<float>(r) / 255.0f, 
            static_cast<float>(g) / 255.0f, 
            static_cast<float>(b) / 255.0f, 
            static_cast<float>(a) / 255.0f
        );
    }

    void framebuffer::setClearColor(const glm::vec4& color) noexcept
    {
        m_pimpl->setClearColor(color.r, color.g, color.b, color.a);
    }

    void framebuffer::setClearColor(float r, float g, float b, float a) noexcept
    {
        m_pimpl->setClearColor(r, g, b, a);
    }

    void framebuffer::setBufferClear(buffer_bits bits) noexcept
    {
        m_pimpl->bufferClear(bits);
    }

    void framebuffer::enableDepthTest(bool en) noexcept
    {
        m_pimpl->enableDepthTest(en);
    }

    void framebuffer::render(shader_object& shader) const
    {
        shader.apply();
        /// XXX remove the lookup here. i.e. cache the uniform id or make the shader more intelligent about
        // handling texture bind points.
        shader.setUniform("texture1", 0, sizeof(int));

        m_vto.bind();
        m_pimpl->bindTexture();
        m_vto.draw();
    }

    void framebuffer::render(const shader_ptr& shader) const
    {
        return render(*shader);
    }
} // namespace tr