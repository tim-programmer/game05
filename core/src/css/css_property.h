#pragma once

#include <array>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "css_tokenizer.h"

#include "css_property_image.h"
#include "css_property_line_style.h"
#include "css_property_gradient.h"

namespace css {

    enum class property_index {
        margin_top, margin_right, margin_bottom, margin_left,
        color,
        border_top_left_radius, border_top_right_radius, border_bottom_right_radius, border_bottom_left_radius, 
        border_top_width, border_right_width, border_bottom_width, border_left_width, 
        border_top_style, border_right_style, border_bottom_style, border_left_style, 
        border_top_color, border_right_color, border_bottom_color, border_left_color, 
        bkgnd_color, bkgnd_image, bkgnd_repeat, bckgnd_attachment, bkgnd_position, bkgnd_clip, bkgnd_origin, bkgnd_size,
        box_shadow,
    };

    enum class css_box_edge { content_box, padding_box, border_box, margin_box, fill_box, stroke_box, view_box };

    // /**
    //  * @brief Concrete/computed versions of properties in device dependent units.
    //  */
    // struct computed_properties {
    //     // 0xaabbggrr format
    //     std::array<uint32_t, 4> m_border_color;
    //     // value in pixels, t, r, b, l
    //     std::array<float, 4> m_border_line_width;
    //     std::array<css_line_style, 4> m_border_line_style;
    //     // top-left, top-right, bottom-right, bottom-left
    //     std::array<float, 4> m_border_radius_h;
    //     std::array<float, 4> m_border_radius_v;
    // };
    
    // struct bg_layer {
    //     std::array<side, 2> m_position_anchor;
    //     std::array<css_length, 2> m_position_offset;
    //     css_image m_image;
    // };

    class property
    {
    public:
        property() = default; // @@@ temporary
        explicit property(property_index index) : m_index(index) {}
        property(property&& rhs) noexcept = default;
        property(const property& rhs) noexcept = default;
        property& operator=(property&& rhs) noexcept = default;
        property& operator=(const property& rhs) noexcept = default;
    //     enum class side_index { top, right, bottom, left };
    //     enum class corner : unsigned { top_left = 1, top_right = 2, bottom_left = 4, bottom_right = 8 };
    //     property() = default;
    //     explicit property(std::string_view name) : m_name(name) {}
        virtual ~property() = default;

    //     property& set_border_color(side s, const css_color& c);
    //     property& set_border_width(side s, const css_length& lw);
    //     property& set_border_style(side s, css_line_style ls);
    //     property& set_border_radius(corner s, const css_length& horiz, const css_length& vert);
    //     property& add_bg_layer(const bg_layer& layer);

        void merge(const property& p);

    //     void compute_properties(computed_properties& p, float top, float left, float width, float height) const;

        constexpr property_index index() const noexcept { return m_index; }

        static std::expected<property_index, std::string> from_string(std::string_view name);
    private:
        property_index m_index;
    //     std::array<css_color, 4> m_border_color;
    //     std::array<css_length, 4> m_border_line_width;
    //     std::array<css_line_style, 4> m_border_line_style;
    //     // Pairing is top-left 0,4; top-right 1,5; bottom-right 2;6; bottom-left 3;7
    //     // with horizontal first and vertical second
    //     enum class corner_index{ top_left, top_right, bottom_left, bottom_right };
    //     std::array<css_length, 4> m_border_radius_h;
    //     std::array<css_length, 4> m_border_radius_v;
    //     std::vector<bg_layer> m_bg_layers;
    };

    using property_ptr = std::unique_ptr<property>;

}