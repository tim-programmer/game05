#pragma once

#include "rl_map.h"
#include "tr_font.h"
#include "tr_render.h"

class map_render
{
public:
    map_render(const rl::dungeon_map& map, const tr::font& font);
    ~map_render();    
    void draw(tr::sprite_batcher_2d& renderer, float size);
private:
    const rl::dungeon_map& m_map;
    const tr::font& m_font;
    float m_tile_w{ 0 };
    float m_tile_h{ 0 };
    bool m_update{ true };
};
