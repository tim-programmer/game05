#pragma once

#include "tr_graphics_api.h"

namespace tr::debug {
    class wireframe {
    public:
        enum class shape {
            line,
            box,
            sphere,
            circle,
            cone,
            axis,
        };

        struct impl {
            impl() = default;
            impl(shape s, const glm::vec3& origin, const glm::vec3& end, const glm::vec4& color)
                : m_shape(s)
                , m_origin(origin)
                , m_end(end)
                , m_color(color)
            {
            }
            virtual ~impl() = default;
            virtual void draw(const glm::mat4& projection, const glm::mat4& view) const noexcept = 0;
            // virtual void drawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color) = 0;
            // virtual void drawBox(const glm::vec3& min, const glm::vec3& max, const glm::vec4& color) = 0;
            // virtual void drawSphere(const glm::vec3& center, float radius, const glm::vec4& color, int segments) = 0;
            // virtual void drawCircle(const glm::vec3& center, float radius, const glm::vec4& color, int segments) = 0;
            // virtual void drawCone(const glm::vec3& base_center, const glm::vec3& tip, float base_radius, const glm::vec4& color, int segments) = 0;
            void setShape(shape s) noexcept { m_shape = s; m_update = true; }
            void setOrigin(const glm::vec3& origin) noexcept { m_origin = origin; m_update = true; }
            void setEnd(const glm::vec3& end) noexcept { m_end = end; m_update = true; }
            void setColor(const glm::vec4& color) noexcept { m_color = color; m_update = true; }
        protected:
            bool m_update{ false };
            shape m_shape{ shape::line };
            glm::vec3 m_origin{ 0.0f };
            glm::vec3 m_end{ 1.0f };
            glm::vec4 m_color{ 1.0f };
            float m_radius{ 1.0f };
            int m_segments{ 12 };
        };

        ~wireframe() { }

        void setShape(shape s) noexcept { m_pimpl->setShape(s); }
        void setOrigin(const glm::vec3& origin) noexcept { m_pimpl->setOrigin(origin); }
        void setEnd(const glm::vec3& end) noexcept { m_pimpl->setEnd(end); }
        void setColor(const glm::vec4& color) noexcept { m_pimpl->setColor(color); }

        void draw(const glm::mat4& projection, const glm::mat4& view) const noexcept { m_pimpl->draw(projection, view); }

        // void drawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color);
        // void drawBox(const glm::vec3& min, const glm::vec3& max, const glm::vec4& color);
        // void drawSphere(const glm::vec3& center, float radius, const glm::vec4& color, int segments = 12);
        // void drawCircle(const glm::vec3& center, float radius, const glm::vec4& color, int segments = 12);
        // void drawCone(const glm::vec3& base_center, const glm::vec3& tip, float base_radius, const glm::vec4& color, int segments = 12);
    private:
        using impl_ptr_t = std::unique_ptr<impl>;
        impl_ptr_t m_pimpl;
        wireframe(impl_ptr_t&& pimpl) : m_pimpl(std::move(pimpl)) {};
        wireframe() = delete;
        friend class tr::graphics_api;
    };

    using wireframe_ptr_t = std::unique_ptr<wireframe>;
}
