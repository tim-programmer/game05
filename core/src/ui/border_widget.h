#pragma once

#include "widget.h"

namespace ui {

    class border_widget : public widget
    {
    public:
        border_widget(css::element_configuration&& p);
        ~border_widget() override;
        void onUpdate(double delta) override;
        bool onRender(SkCanvas* canvas) const override;
        void onResize(int width, int height) override;
        bool onEvent(const SDL_Event& evt, bool mouse_in_bounds) override;
    private:
    };

}