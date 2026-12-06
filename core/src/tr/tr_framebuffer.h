#pragma once

#include <map>
#include <string_view>

#include "tr_shader.h"
#include "tr_vertex.h"
#include "tr_scope.h"

namespace tr {

    struct basic_vt
    {
        glm::vec3 pos;
        glm::vec2 tex;
    };

    // Represents a single instance of a frame buffer.
    class framebuffer : public scoped_object<framebuffer>
    {
    public:
        struct impl
        {
            impl() = default;
            explicit impl(size_t, size_t) {}
            virtual ~impl() = default;
            virtual void apply() const = 0;
            virtual void unapply() const = 0;
            virtual void bindTexture() = 0;
            virtual void resize(size_t, size_t) = 0;
            virtual unsigned getFboId() const noexcept = 0;
            virtual int getTexId() const noexcept = 0;
            virtual void setClearColor(float r, float g, float b, float a) = 0;
            virtual void bufferClear(buffer_bits) = 0;
            virtual void enableDepthTest(bool en) = 0;
        };

        ~framebuffer() override;
        void resize(size_t width, size_t height);
        void apply() const override;
        void unapply() const override;
        void render(shader_object& shader) const;
        void render(const shader_ptr& shader) const;
        void setClearColor(const glm::u8vec4& color) noexcept;
        void setClearColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) noexcept;
        void setClearColor(const glm::vec4& color) noexcept;
        void setClearColor(float r, float g, float b, float a = 1.0f) noexcept;
        void setBufferClear(buffer_bits) noexcept;
        void enableDepthTest(bool en = true) noexcept;
        template<typename T = size_t> T width() const { return static_cast<T>(m_width); }
        template<typename T = size_t> T height() const { return static_cast<T>(m_height); }
        constexpr unsigned getFboId() const noexcept { return m_pimpl->getFboId(); }
        constexpr unsigned getTextureId() const noexcept { return m_pimpl->getTexId(); }
        void setUniformForRender(const std::string& name, std::any value, size_t length);

        // moveable
        framebuffer(framebuffer&&) noexcept = default;
        framebuffer& operator=(framebuffer&&) noexcept = default;

        friend class graphics_api;
    private:
        using impl_ptr = std::unique_ptr<impl>;
        explicit framebuffer(impl_ptr pimpl, vertex_object&& vto, size_t width, size_t height);
        void updateVertexBuffer();
        impl_ptr m_pimpl{ nullptr };
        /// @brief Width of the frame buffer.
        size_t m_width{ 0 };
        /// @brief Height of the frame buffer.
        size_t m_height{ 0 };
        /// @brief  The vertex object used to render the frame buffer.
        vertex_object m_vto;
        /// @brief List of uniforms to set before rendering.
        struct uniform_info {
            std::any id;
            std::any value;
            std::size_t length;
        };
        mutable std::map<std::string, uniform_info> m_uniforms;
        mutable const shader_object* m_cached_shader{ nullptr };
    };

    using framebuffer_ptr = std::unique_ptr<framebuffer>;

} // namespace tr