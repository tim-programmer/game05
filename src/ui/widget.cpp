#include "widget.h"

namespace UI {
    widget::widget(const tr::rect& rect) 
        : m_rect(rect)
    {

    }

    widget::~widget() 
    {
    }

    bool widget::handle_event(SDL_Event& evt, bool mouse_in_bounds) 
    {
        (void) mouse_in_bounds;
        switch(evt.type) {
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                break;

            default:
                // do nothing
                break;
        }
        return false;
    }

    void widget::resize(int, int)
    {
    }

    auto widget::operator<=>(const widget& other) const
    {
        return m_zorder <=> other.m_zorder;
    }

    auto widget::operator<=>(widget_ptr other) const
    {
        return widget::operator<=>(*other);
    }
}
