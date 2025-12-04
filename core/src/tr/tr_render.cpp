#include "tr_render.h"
#include "core_util.h"

namespace tr {

    // XXX triangle strip would reduce this down to 4.
    constexpr size_t vertices_per = 6;

    sprite_batcher_2d::sprite_batcher_2d(tr::graphics_api& graphics_engine, tr::texture_object_ptr texptr)
        : m_vto(graphics_engine.createVertexObject())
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

    void sprite_batcher_2d::reserve(size_t length)
    {
        m_vto.reserve(0, length * vertices_per);
        m_vto.reserve(1, length * vertices_per);
    }

    void sprite_batcher_2d::begin(clear_mask mask)
    {
        if((mask & clear_mask::vertex) == clear_mask::vertex) {
            m_pt_offset = 0;
        }
        if((mask & clear_mask::color) == clear_mask::color) {
            m_color_offset = 0;
        }
    }

    void sprite_batcher_2d::render(const shader_ptr& shader)
    {
        if(m_pt_offset != m_color_offset) {
            log_throw("sprite_batcher_2d::render: vertex and color counts do not match");
        }
        if(m_pt_offset == 0) {
            log_throw("sprite_batcher_2d::render: zero vertices to render");
        }

        shader->apply();
        m_vto.bind();
        m_tex->bind();
        m_vto.draw(0, m_pt_offset);
    }

    void sprite_batcher_2d::push(const glm::vec2& pos, const glm::vec2& dim, const glm::vec4& tc, const glm::u8vec4& color)
    {
        auto dspn = m_vto.writeable<sprite_pt, vertices_per>(0, m_pt_offset);
        dspn[0] = sprite_pt{ glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w) };
        dspn[1] = sprite_pt{ glm::vec2(pos.x        , pos.y + dim.y), glm::vec2(tc.x, tc.y) };
        dspn[2] = sprite_pt{ glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y) };
        dspn[3] = sprite_pt{ glm::vec2(pos.x + dim.x, pos.y + dim.y), glm::vec2(tc.z, tc.y) };
        dspn[4] = sprite_pt{ glm::vec2(pos.x + dim.x, pos.y        ), glm::vec2(tc.z, tc.w) };
        dspn[5] = sprite_pt{ glm::vec2(pos.x        , pos.y        ), glm::vec2(tc.x, tc.w) };
        m_pt_offset += vertices_per;

        auto spn = m_vto.writeable<glm::u8vec4, vertices_per>(1, m_color_offset);
        for(size_t n = 0; n != vertices_per; ++n) {
            spn[n] = color;
        }
        m_color_offset += vertices_per;
    }

    void sprite_batcher_2d::push(const glm::vec4& pos, const glm::vec4& tc, const glm::u8vec4& color)
    {
        push(pos, tc);

        auto spn = m_vto.writeable<glm::u8vec4, vertices_per>(1, m_color_offset);
        for(size_t n = 0; n != vertices_per; ++n) {
            spn[n] = color;
        }
        m_color_offset += vertices_per;
    }

    void sprite_batcher_2d::push(const std::array<glm::vec4, 4>& color)
    {
        push(color.data());
    }

    void sprite_batcher_2d::push(const glm::u8vec4& color)
    {
        auto spn = m_vto.writeable<glm::u8vec4, vertices_per>(1, m_color_offset);
        for(size_t n = 0; n != vertices_per; ++n) {
            spn[n] = color;
        }
        m_color_offset += vertices_per;
    }

    void sprite_batcher_2d::push(const glm::vec4* color)
    {
        auto spn = m_vto.writeable<glm::u8vec4, vertices_per>(1, m_color_offset);
        for(size_t n = 0; n != vertices_per; ++n) {
            spn[n] = color[n];
        }
        m_color_offset += vertices_per;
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
        auto dspn = m_vto.writeable<sprite_pt, vertices_per>(0, m_pt_offset);
        dspn[0] = sprite_pt{ glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w) };
        dspn[1] = sprite_pt{ glm::vec2(pos.x, pos.w), glm::vec2(tc.x, tc.y) };
        dspn[2] = sprite_pt{ glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y) };
        dspn[3] = sprite_pt{ glm::vec2(pos.z, pos.w), glm::vec2(tc.z, tc.y) };
        dspn[4] = sprite_pt{ glm::vec2(pos.z, pos.y), glm::vec2(tc.z, tc.w) };
        dspn[5] = sprite_pt{ glm::vec2(pos.x, pos.y), glm::vec2(tc.x, tc.w) };
        m_pt_offset += vertices_per;
    }

}
