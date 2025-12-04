#pragma once

#include <deque>
#include <string>
#include <vector>

#include "widget.h"

namespace ui {

    class grid_widget : public widget
    {
    public:
        grid_widget(css::element_configuration&& p, size_t cols);
        ~grid_widget() override;
        void onUpdate(double delta) override;
        bool onRender(SkCanvas* canvas) const override;
        bool onEvent(const SDL_Event& evt, bool mouse_in_bounds) override;
    private:
        size_t m_cols{ 0 };
    };

}
