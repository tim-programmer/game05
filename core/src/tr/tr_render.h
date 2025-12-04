#pragma once

#include <array>
#include <memory>
#include <utility>

#include <glm/glm.hpp>

#include "tr_graphics_api.h"

namespace tr {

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

    class sprite_batcher_2d
    {
    public:
        enum clear_mask : unsigned
        {
            vertex   = (1u << 0),
            color    = (1u << 1),
            all      = vertex | color,
        };
        explicit sprite_batcher_2d(tr::graphics_api& graphics_engine, tr::texture_object_ptr texptr);
        void begin(clear_mask mask = clear_mask::all);
        void reserve(size_t length);

        void render(const shader_ptr& shader);
        void push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color);
        void push(const glm::vec4& pos, const glm::vec4& tc, const glm::u8vec4& color);
        void push(const std::array<glm::vec4, 4>& color);
        void push(const glm::vec4& pos, const glm::vec4& tc);
        void push(const glm::vec4* color);
        void push(const glm::u8vec4& color);
    private:
        vertex_object m_vto;
        texture_object_ptr m_tex;
        size_t m_pt_offset{ 0 };
        size_t m_color_offset{ 0 };
    };

}
