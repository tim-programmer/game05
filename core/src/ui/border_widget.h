#pragma once

#include "widget.h"

namespace ui {

    class border_widget : public widget
    {
    public:
        border_widget(const tr::rect& rect, const css::property& p);
        ~border_widget() override;
        void update() override;
        bool render(SkCanvas* canvas) const override;
        void resize(int width, int height) override;
        bool handle_event(SDL_Event& evt, bool mouse_in_bounds) override;
    private:
        glm::u8vec4 m_color;
        float m_thickness{ 0 };
        float m_border_radius{ 0 };
        sk_sp<SkShader> m_fill;
    };

}