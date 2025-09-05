#include "tr_render.h"

namespace tr {
    sprite_batcher_2d::sprite_batcher_2d(tr::pipeline_factory& graphics_engine, tr::texture_object_ptr texptr)
        : m_vto(graphics_engine.create_vertex_object())
        , m_tex(texptr)
    {
        tr::vertex_format_list_t sprite_vtx_fmt{
            // attribute 0 is the position
            tr::vertex_format{ "sb:sprite_pt:pos", 0, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, pos) },
            // attribute 1 is the texture co-ordinates.
            tr::vertex_format{ "sb:sprite_pt:tex", 1, 2, tr::data_format::FLOAT32, offsetof(sprite_pt, tex) },
        };
        tr::vertex_format_list_t sprite_col_fmt{
            tr::vertex_format{ "sb:u8vec4:color", 2, 4, tr::data_format::UINT8, tr::vertex_format_conversion::float_range, 0 },
        };
        m_vto.add<sprite_pt>(sprite_vtx_fmt);
        m_vto.add<glm::u8vec4>(sprite_col_fmt);
        // not indexed.
        m_vto.build(false);
    }

    void sprite_batcher_2d::begin()
    {
        m_data.clear();
    }

    void sprite_batcher_2d::render(tr::shader_object& shader)
    {
        if(m_vertex_updated) {
            m_vertex_updated = false;
            m_vto.update(0, m_data);
        }
        if(m_color_updated) {
            m_color_updated = false;
            m_vto.update(1, m_color_data);
        }
        shader.apply();
        m_vto.bind();
        m_tex->bind();
        m_vto.draw();
    }

    void sprite_batcher_2d::push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color)
    {
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w));
        m_data.emplace_back(glm::vec2(pos.x        , pos.y + dim.y), glm::vec2(tc.x, tc.y));
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y));

        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y));
        m_data.emplace_back(glm::vec2(pos.x + dim.x, pos.y        ), glm::vec2(tc.z, tc.w));
        m_data.emplace_back(glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w));

        for(size_t n = 0; n != 6; ++n) {
            m_color_data.emplace_back(color);
        }

        m_vertex_updated = true;
        m_color_updated = true;
    }

    void sprite_batcher_2d::push(const glm::vec4& pos, const glm::vec4& tc, const glm::u8vec4& color)
    {
        push(pos, tc);

        for(size_t n = 0; n != 6; ++n) {
            m_color_data.emplace_back(color);
        }
        m_color_updated = true;
    }

    void sprite_batcher_2d::push(const std::array<glm::vec4, 4>& color)
    {
        push(color.data());
    }

    void sprite_batcher_2d::push(const glm::vec4* color)
    {
        m_color_data.emplace_back(color[0]);
        m_color_data.emplace_back(color[1]);
        m_color_data.emplace_back(color[3]);

        m_color_data.emplace_back(color[3]);
        m_color_data.emplace_back(color[2]);
        m_color_data.emplace_back(color[0]);

        m_color_updated = true;
    }

    /**
     * @brief Pushes a sprite quad to the batcher, given the position
     * and texture coordinates as vec4's.
     *
     * The position vec4 is expected to be in the format
     * (x, y, z, w), where x and y are the coordinates of the
     * top left of the quad, and z and w are the coordinates
     * of the bottom right.
     *
     * The texture coordinates vec4 is expected to be in the
     * format (x, y, z, w), where x and y are the top left
     * coordinates of the texture, and z and w are the bottom
     * right.
     * @param[in] pos The position of the sprite in screen space, formmatted as (left, top, right, bottom).
     * @param[in] tc The texture co-ordinates to use, in normalised texture space.
     */
    void sprite_batcher_2d::push(const glm::vec4& pos, const glm::vec4& tc)
    {
        m_data.emplace_back(glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w));
        m_data.emplace_back(glm::vec2(pos.x, pos.w), glm::vec2(tc.x, tc.y));
        m_data.emplace_back(glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y));

        m_data.emplace_back(glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y));
        m_data.emplace_back(glm::vec2(pos.z, pos.y), glm::vec2(tc.z, tc.w));
        m_data.emplace_back(glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w));
        m_vertex_updated = true;
    }

}
