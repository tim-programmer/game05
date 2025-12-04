#include <complex>

#include <spdlog/spdlog.h>

#include "user_interface.h"
#include "button_widget.h"

namespace ui {

    button_widget::button_widget(css::element_configuration&& up, std::function<void()> on_click) 
        : widget(std::move(up))
        , m_clicked(on_click)
    {
    }

    button_widget::~button_widget()
    {

    }

    void button_widget::onUpdate(double)
    {
    }

    void button_widget::onResize(int, int)
    {
        
    }

    bool button_widget::onRender(SkCanvas* canvas) const
    {
        const bool changed = widget::onRender(canvas);
        spdlog::debug("onRender button_widget");
        return changed;
    }

    bool button_widget::onEvent(const SDL_Event& evt, bool mouse_in_bounds)
    {
        if(mouse_in_bounds) {
            m_hover = true;
            if(evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                m_active = true;
                if(m_clicked) {
                    m_clicked();
                    return true;
                }
            }
        } else {
            m_hover = false;
            m_active = false;
        }
        return false;
    }

}
