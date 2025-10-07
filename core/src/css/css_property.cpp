#include <any>
#include <map>

#include "css_property.h"

using namespace magic_enum::bitwise_operators;

namespace css {

    using index_map = std::map<std::string, property_index>;

    static const index_map& get_property_index_map()
    {
        static index_map result{ 
            { "margin-top", property_index::margin_top },
            { "margin-right", property_index::margin_right },
            { "margin-bottom", property_index::margin_bottom },
            { "margin-left", property_index::margin_left },
            { "color", property_index::color },
            { "border-top-left-radius", property_index::border_top_left_radius }, 
            { "border-top-right-radius", property_index::border_top_right_radius }, 
            { "border-bottom-right-radius", property_index::border_bottom_right_radius }, 
            { "border-bottom-left-radius", property_index::border_bottom_left_radius }, 
            { "border-top-width", property_index::border_top_width }, 
            { "border-right-width", property_index::border_right_width }, 
            { "border-bottom-width", property_index::border_bottom_width }, 
            { "border-left-width", property_index::border_left_width }, 
            { "border-top-style", property_index::border_top_style }, 
            { "border-right-style", property_index::border_right_style }, 
            { "border-bottom-style", property_index::border_bottom_style }, 
            { "border-left-style", property_index::border_left_style }, 
            { "border-top-color", property_index::border_top_color }, 
            { "border-right-color", property_index::border_right_color }, 
            { "border-bottom-color", property_index::border_bottom_color }, 
            { "border-left-color", property_index::border_left_color }, 
            { "background-color", property_index::bkgnd_color }, 
            { "background-image", property_index::bkgnd_image }, 
            { "background-repeat", property_index::bkgnd_repeat }, 
            { "background-attachment", property_index::bckgnd_attachment }, 
            { "background-position", property_index::bkgnd_position }, 
            { "background-clip", property_index::bkgnd_clip }, 
            { "background-origin", property_index::bkgnd_origin }, 
            { "background-size", property_index::bkgnd_size },
            { "box-shadow", property_index::box_shadow },
        };
        return result;
    }

    std::expected<property_index, std::string> property::from_string(std::string_view name)
    {
        const auto& imap = get_property_index_map();
        auto it = imap.find(std::string{ name });
        if(it != imap.cend()) {
            return it->second;
        }
        return std::unexpected(std::format("Unsupported property '{}'", name));
    }

    void property::merge(const property& p)
    {
        (void) p;
    //     for(size_t n = 0; n != 4; ++n) {
    //         m_border_color[n] = p.m_border_color[n];
    //         m_border_line_width[n] = p.m_border_line_width[n];
    //         m_border_line_style[n] = p.m_border_line_style[n];
    //         m_border_radius_h[n] = p.m_border_radius_h[n];
    //         m_border_radius_v[n] = p.m_border_radius_v[n];
    //     }
    //     m_bg_layers = p.m_bg_layers;
    }

    // void property::compute_properties(computed_properties& p, float top, float left, float width, float height) const
    // {
    //     (void) top;
    //     (void) left;
        
    //     for(size_t n = 0; n != 4; ++n) {
    //         p.m_border_color[n] = m_border_color[n].as_rgba_uint32();
    //         p.m_border_line_style[n] = m_border_line_style[n];
    //         p.m_border_radius_h[n] = m_border_radius_h[n].calculate(width);
    //         p.m_border_radius_v[n] = m_border_radius_v[n].calculate(height);
    //     }
    //     p.m_border_line_width[0] = m_border_line_width[0].calculate(height);
    //     p.m_border_line_width[1] = m_border_line_width[1].calculate(width);
    //     p.m_border_line_width[2] = m_border_line_width[2].calculate(height);
    //     p.m_border_line_width[3] = m_border_line_width[3].calculate(width);
    // }

    void property_list::usedValue(const property_context& ctx, element_configuration& used) const noexcept
    {
        for(const auto& [ndx, prop] : m_properties) {
            prop->usedValue(ctx, used);
        }
    }

    void property_list::computedValue(const property_context& ctx) const noexcept
    {
        for(const auto& [ndx, prop] : m_properties) {
            prop->computedValue(ctx);
        }
    }
}
