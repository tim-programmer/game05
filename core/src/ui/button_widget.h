#pragma once

#include "widget.h"

namespace ui {

    class button_widget : public widget
    {
    public:
        explicit button_widget(css::element_configuration&& p, std::function<void()> on_click = nullptr);
        ~button_widget() override;
        void onUpdate(double delta) override;
        bool onRender(SkCanvas* canvas) const override;
        void onResize(int width, int height) override;
        bool onEvent(const SDL_Event& evt, bool mouse_in_bounds) override;
    private:
        std::function<void()> m_clicked;
        bool m_hover{ false };
        bool m_active{ false };
    };

}
