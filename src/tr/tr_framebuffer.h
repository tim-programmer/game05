#pragma once

#include <string_view>

#include "tr_shader.h"
#include "tr_vertex.h"
#include "tr_scope.h"

namespace tr {

struct framebuffer_impl;

// Represents a single instance of a frame buffer.
class framebuffer : public scoped_object
{
public:
    ~framebuffer() override;
    void resize(size_t width, size_t height);
    void apply() override;
    void unapply() override;
    void render(shader_object& shader) const;
    void set_clear_color(const glm::u8vec4& color) noexcept;
    void set_clear_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) noexcept;
    void set_clear_color(const glm::vec4& color) noexcept;
    void set_clear_color(float r, float g, float b, float a = 1.0f) noexcept;
    void set_buffer_clear(buffer_bits) noexcept;
    void enable_depth_test(bool en = true) noexcept;
    template<typename T = size_t> T width() const { return static_cast<T>(m_width); }
    template<typename T = size_t> T height() const { return static_cast<T>(m_height); }
    unsigned fbo_id() const noexcept;

    // moveable
    framebuffer(framebuffer&&) noexcept = default;
    framebuffer& operator=(framebuffer&&) noexcept = default;

    friend class pipeline_factory;
private:
    static framebuffer create(pipeline_factory& factory, size_t width, size_t height);
    explicit framebuffer(pipeline_factory& engine, size_t width, size_t height);
    void update_vertex_buffer();
    /// @brief Helper function to unbind the currently bound buffers.
    void unbind();
    std::unique_ptr<framebuffer_impl> m_pimpl{ nullptr };
    /// @brief Width of the frame buffer.
    size_t m_width{ 0 };
    /// @brief Height of the frame buffer.
    size_t m_height{ 0 };
    /// @brief  The vertex object used to render the frame buffer.
    vertex_object m_vto;
};

}
