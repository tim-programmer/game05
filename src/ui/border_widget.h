#pragma once

#include "widget.h"

namespace UI {

    class border_widget : public widget
    {
    public:
        border_widget(const tr::rect& rect, std::any param);
        ~border_widget() override;
        void update() override;
        bool render(SkCanvas* canvas) const override;
        bool handle_event(SDL_Event& evt, bool mouse_in_bounds) override;
    private:
        glm::u8vec4 m_color;
        float m_thickness;
        sk_sp<SkShader> m_fill;
    };

}