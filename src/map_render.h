#pragma once

#include "rl_map.h"

class map_render
{
public:
    map_render(const rl::dungeon_map& map, size_t visible_width, size_t visible_height);
    ~map_render();    
    void update();
    void render();

    void set_center(size_t logical_center_x, size_t logical_center_y);
private:
};
