#include <spdlog/spdlog.h>
#include "map_render.h"
#include "core_util.h"

map_render::map_render(rl::dungeon_map& map, const tr::font& font)
    : m_map(map)
    , m_font(font)
{
    m_tile_h = m_tile_w = m_font.pixel_scale();
    m_update = true;
}

map_render::~map_render()
{
}

void map_render::update_map(rl::dungeon_map& map)
{
    m_map = map;
    m_update = true;
}

void map_render::draw(tr::sprite_batcher_2d& renderer, float size)
{
    static float last_size = -1;

    if(core::are_equal(last_size, size)) {
        m_update = true;
        last_size = size;
    }

    //if(m_update) 
    {
        m_update = false;

        const float tile_w = m_tile_w * size;
        const float tile_h = m_tile_h * size;

        glm::u8vec4 color{ 255, 255, 255, 255 };
        for(auto [tile_x, tile_y, tile] : m_map) {
            const float x{ tile_x * tile_w };
            const float y{ tile_y * tile_h };
            // spdlog::info("{} {} {}", x, y, tile);
            if(tile == 0) { // rl::tile_type::floor
                // should cache .# -- but meh right now.
                std::optional<tr::glyph> og = m_font.get_glyph('.');
                if(!og.has_value()) {
                    spdlog::critical("no glyph for '.'");
                    throw std::runtime_error("");
                }
                const tr::glyph& g = og.value();
                glm::vec4 baseline{ x, y, x, y };
                renderer.push(baseline + g.m_position * size, g.m_tex_coords, color);
            } else if(tile == 1) { // rl::tile_type::wall
                std::optional<tr::glyph> og = m_font.get_glyph('#');
                if(!og.has_value()) {
                    spdlog::critical("no glyph for '#'");
                    throw std::runtime_error("");
                }
                const tr::glyph& g = og.value();
                glm::vec4 baseline{ x, y, x, y };
                renderer.push(baseline + g.m_position * size, g.m_tex_coords, color);
            } else if(tile == -1) {
                // skip. do nothing.
            }
        }
    }

}
