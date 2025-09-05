#pragma once

#include <array>
#include <memory>
#include <utility>

#include <glm/glm.hpp>

#include "tr_pipeline_factory.h"

namespace tr {

    class batch_renderer
    {
    public:
        batch_renderer() = default;
        virtual ~batch_renderer() = default;

        virtual void begin() = 0;
        virtual void render(shader_object& shader) = 0;
    private:
    };

    struct sprite_ptc
    {
        glm::vec2 pos;
        glm::vec2 tex;
        glm::u8vec4 col;
    };
    
    struct sprite_pt
    {
        glm::vec2 pos;
        glm::vec2 tex;
    };

    class sprite_batcher_2d : public batch_renderer
    {
    public:
        explicit sprite_batcher_2d(tr::pipeline_factory& graphics_engine, tr::texture_object_ptr texptr);
        void begin() override;

        void render(tr::shader_object& shader) override;
        void push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color);
        void push(const glm::vec4& pos, const glm::vec4& tc, const glm::u8vec4& color);
        void push(const std::array<glm::vec4, 4>& color);
        void push(const glm::vec4& pos, const glm::vec4& tc);
        void push(const glm::vec4* color);
    private:
        tr::vertex_object m_vto;
        tr::texture_object_ptr m_tex;
        std::vector<sprite_pt> m_data;
        std::vector<glm::u8vec4> m_color_data;
        bool m_vertex_updated{ false };
        bool m_color_updated{ false };
    };

}
