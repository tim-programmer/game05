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
        if (width == 0 || height == 0)
            return;
        m_width = width;
        m_height = height;
        m_pimpl->resize(m_width, m_height);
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

    void framebuffer::setUniformForRender(const std::string& name, std::any value, size_t length)
    {
        auto& uniform = m_uniforms[name];
        uniform.value = value;
        uniform.length = length;
    }

    void framebuffer::render(shader_object& shader) const
    {
        shader.apply();
        shader.setUniform(shader.getTextureUniform(), 0, sizeof(int));

        if (m_cached_shader != &shader) {
            m_cached_shader = &shader;
            for (auto& [_, u_value] : m_uniforms)
                u_value.id.reset();
        }

        for (auto& [u_name, u_value] : m_uniforms) {
            if (!u_value.id.has_value())
                u_value.id = shader.getUniformId(u_name);
            shader.setUniform(u_value.id, u_value.value, u_value.length);
        }

        m_vto.bind();
        m_pimpl->bindTexture();
        m_vto.draw(0, 6);
    }

    void framebuffer::render(const shader_ptr& shader) const
    {
        return render(*shader);
    }
} // namespace tr