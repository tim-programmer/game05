#include "tr_render.h"

namespace tr {
    sprite_batcher_2d::sprite_batcher_2d(tr::pipeline_factory& graphics_engine, tr::texture_object_ptr texptr)
        : m_vto(graphics_engine.create_vertex_object())
        , m_tex(texptr)
    {
        tr::vertex_format_list_t sprite_vtx_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "sb:sprite_ptc:pos", 0, 2, tr::data_format::FLOAT32, offsetof(sprite_ptc, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "sb:sprite_ptc:tex", 1, 2, tr::data_format::FLOAT32, offsetof(sprite_ptc, tex) },
            tr::vertex_format{ "sb:sprite_ptc:col", 2, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, offsetof(sprite_ptc, col) },
        };
        m_vto.add<sprite_ptc>(sprite_vtx_fmt);
        // not indexed.
        m_vto.build(false);
    }

    void sprite_batcher_2d::begin()
    {
        m_data.clear();
    }

    void sprite_batcher_2d::render(tr::shader_object& shader)
    {
        m_vto.update(0, m_data);
        shader.apply();
        m_vto.bind();
        m_tex->bind();
        m_vto.draw();
    }

    void sprite_batcher_2d::push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color)
    {
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w), color);
        m_data.emplace_back(glm::vec2(pos.x        , pos.y + dim.y), glm::vec2(tc.x, tc.y), color);
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y), color);

        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y), color);
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y        ), glm::vec2(tc.z, tc.w), color);
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w), color);
    }

    void sprite_batcher_2d::push(const glm::vec4& pos, const glm::vec4& tc, const glm::u8vec4& color)
    {
        m_data.emplace_back(glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w), color);
        m_data.emplace_back(glm::vec2(pos.x, pos.w), glm::vec2(tc.x, tc.y), color);
        m_data.emplace_back(glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y), color);

        m_data.emplace_back(glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y), color);
        m_data.emplace_back(glm::vec2(pos.z, pos.y), glm::vec2(tc.z, tc.w), color);
        m_data.emplace_back(glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w), color);
    }

    void sprite_batcher_2d::push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const std::array<glm::u8vec4, 4>& color)
    {
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x       , tc.y + tc.w), color[0]);
        m_data.emplace_back(glm::vec2(pos.x        , pos.y + dim.y), glm::vec2(tc.x       , tc.y       ), color[1]);
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.x + tc.z, tc.y       ), color[3]);

        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.x + tc.z, tc.y       ), color[3]);
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y        ), glm::vec2(tc.x + tc.z, tc.y + tc.w), color[2]);
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x       , tc.y + tc.w), color[0]);
    }

}
