#include <any>
#include <map>

#include "css_property.h"

using namespace magic_enum::bitwise_operators;

namespace css {

    property& property::set_border_color(side s, const css_color& c)
    {
        if((s & side::top) == side::top) {
            m_border_color[magic_enum::enum_integer(side_index::top)] = c;
        }
        if((s & side::left) == side::left) {
            m_border_color[magic_enum::enum_integer(side_index::left)] = c;
        }
        if((s & side::right) == side::right) {
            m_border_color[magic_enum::enum_integer(side_index::right)] = c;
        }
        if((s & side::bottom) == side::bottom) {
            m_border_color[magic_enum::enum_integer(side_index::bottom)] = c;
        }
        return *this;
    }
    
    property& property::set_border_width(side s, const css_length& lw) 
    { 
        if((s & side::top) == side::top) {
            m_border_line_width[magic_enum::enum_integer(side_index::top)] = lw;
        }
        if((s & side::left) == side::left) {
            m_border_line_width[magic_enum::enum_integer(side_index::left)] = lw;
        }
        if((s & side::right) == side::right) {
            m_border_line_width[magic_enum::enum_integer(side_index::right)] = lw;
        }
        if((s & side::bottom) == side::bottom) {
            m_border_line_width[magic_enum::enum_integer(side_index::bottom)] = lw;
        }
        return *this;
    }

    property& property::set_border_style(side s, css_line_style ls) 
    { 
        if((s & side::top) == side::top) {
            m_border_line_style[magic_enum::enum_integer(side_index::top)] = ls;
        }
        if((s & side::left) == side::left) {
            m_border_line_style[magic_enum::enum_integer(side_index::left)] = ls;
        }
        if((s & side::right) == side::right) {
            m_border_line_style[magic_enum::enum_integer(side_index::right)] = ls;
        }
        if((s & side::bottom) == side::bottom) {
            m_border_line_style[magic_enum::enum_integer(side_index::bottom)] = ls;
        }
        return *this;
    }

    property& property::set_border_radius(corner s, const css_length& horiz, const css_length& vert)
    {
        if((s & corner::top_left) == corner::top_left) {
            m_border_radius_h[magic_enum::enum_integer(corner_index::top_left)] = horiz;
            m_border_radius_v[magic_enum::enum_integer(corner_index::top_left)] = vert;
        }
        if((s & corner::top_right) == corner::top_right) {
            m_border_radius_h[magic_enum::enum_integer(corner_index::top_right)] = horiz;
            m_border_radius_v[magic_enum::enum_integer(corner_index::top_right)] = vert;
        }
        if((s & corner::bottom_right) == corner::bottom_right) {
            m_border_radius_h[magic_enum::enum_integer(corner_index::bottom_right)] = horiz;
            m_border_radius_v[magic_enum::enum_integer(corner_index::bottom_right)] = vert;
        }
        if((s & corner::bottom_left) == corner::bottom_left) {
            m_border_radius_h[magic_enum::enum_integer(corner_index::bottom_left)] = horiz;
            m_border_radius_v[magic_enum::enum_integer(corner_index::bottom_left)] = vert;
        }
        return *this;
    }

    property& property::add_bg_layer(const bg_layer& layer)
    {
        m_bg_layers.emplace_back(layer);
        return *this;
    }

    void property::merge(const property& p)
    {
        for(size_t n = 0; n != 4; ++n) {
            m_border_color[n] = p.m_border_color[n];
            m_border_line_width[n] = p.m_border_line_width[n];
            m_border_line_style[n] = p.m_border_line_style[n];
            m_border_radius_h[n] = p.m_border_radius_h[n];
            m_border_radius_v[n] = p.m_border_radius_v[n];
        }
        m_bg_layers = p.m_bg_layers;
    }

    void property::compute_properties(computed_properties& p, float top, float left, float width, float height) const
    {
        (void) top;
        (void) left;
        
        for(size_t n = 0; n != 4; ++n) {
            p.m_border_color[n] = m_border_color[n].as_rgba_uint32();
            p.m_border_line_style[n] = m_border_line_style[n];
            p.m_border_radius_h[n] = m_border_radius_h[n].calculate(width);
            p.m_border_radius_v[n] = m_border_radius_v[n].calculate(height);
        }
        p.m_border_line_width[0] = m_border_line_width[0].calculate(height);
        p.m_border_line_width[1] = m_border_line_width[1].calculate(width);
        p.m_border_line_width[2] = m_border_line_width[2].calculate(height);
        p.m_border_line_width[3] = m_border_line_width[3].calculate(width);
    }
}
