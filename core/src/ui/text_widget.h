#pragma once

#include <deque>
#include <string>
#include <vector>

#include "widget.h"

class SkFont;

namespace ui {

    
    class text_widget : public widget
    {
    public:
        text_widget(css::element_configuration&& p);
        ~text_widget() override;
        void onUpdate(double delta) override;
        bool onRender(SkCanvas* canvas) const override;
        bool onEvent(const SDL_Event& evt, bool mouse_in_bounds) override;
        void message(std::any) override;
        void clear() override;
        void setMaxLines(size_t max) { m_max_lines = max; }
    private:
        /// Maximum number of lines to keep in the log.
        /// Zero means unlimited.
        size_t m_max_lines{ 0 };
        std::deque<std::string> m_text;
        float m_font_size{ 48.0f };
        glm::u8vec4 m_font_color{ 0xe6, 0xd4, 0xb7, 255 }; // #e6d4b7;
        // cached line height fudge
        float m_line_height{ 0.0f };
        float m_descent{ 0.0f };
        size_t m_scroll_pos{ 0 };
        std::unique_ptr<SkFont> m_font;
    };

}
