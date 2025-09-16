#pragma once

#include <string>
#include <vector>

#include "widget.h"

namespace UI {
    
    struct text_widget_desc
    {
        float m_font_size;
        glm::u8vec4 m_font_color;
    };

    class text_widget : public widget
    {
    public:
        text_widget(const tr::rect& rect, std::any param);
        ~text_widget() override;
        void update() override;
        bool render(SkCanvas* canvas) const override;
        bool handle_event(SDL_Event& evt, bool mouse_in_bounds) override;
        void message(std::any) override;
        void clear() override;
    private:
        std::vector<std::string> m_text;
        float m_font_size{ 48.0f };
        glm::u8vec4 m_font_color{ 0xe6, 0xd4, 0xb7, 255 }; // #e6d4b7;
        // cached line height fudge
        float m_line_height{ 0.0f };
        // cached font height fudge
        float m_x_height{ 0.0f };
        int m_scroll_pos{ 0 };
        SkFont m_font;
    };
}
