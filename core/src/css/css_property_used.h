#pragma once

#include "css_styles.h"

namespace css {

    /**
     * @brief Concrete/used versions of properties in device dependent units.
     */
    struct element_configuration 
    {
        /// @brief The realized X value of the top-left corner.
        float m_x{ 0 };
        /// @brief The realized Y value of the top-left corner.
        float m_y{ 0 };
        /// @brief Realized width of the element.
        float m_width{ 0 };
        /// @brief Realized height of the element.
        float m_height{ 0 };

        bool m_draw_bkgnd{ false };
        // 0xaarrggbb format
        uint32_t m_background_color{ 0 };
        /// @brief Clip origin for the element.
        css_box_edge m_background_clip{ css_box_edge::border_box };
        /// @brief Background origin for the element.
        css_box_edge m_background_origin{ css_box_edge::padding_box };
        
        /// @brief Size of margin, in pixels. t, r, b, l
        std::array<float, 4> m_margin{ 0, 0, 0, 0 };
        /// @brief Size of internal padding around content, in pixels. t, r, b, l
        std::array<float, 4> m_padding{ 0, 0, 0, 0 };
        /// @brief Size of border, in pixels. t, r, b, l
        std::array<float, 4> m_border{ 0, 0, 0, 0 };

        bool m_draw_border{ false };
        // 0xaarrggbb format
        std::array<uint32_t, 4> m_border_color{ 0, 0, 0, 0 };
        std::array<css_line_style, 4> m_border_line_style{ 
            css_line_style::none, 
            css_line_style::none, 
            css_line_style::none, 
            css_line_style::none
        };
        // top-left, top-right, bottom-right, bottom-left
        std::array<float, 4> m_border_radius_h{ 0, 0, 0, 0 };
        std::array<float, 4> m_border_radius_v{ 0, 0, 0, 0 };
        
        // font style
        float m_line_height{ 0 };

        /// @brief Z-ordering.
        int m_zindex{ 0 };
    };

}
