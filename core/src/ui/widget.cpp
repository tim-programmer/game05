#include "widget.h"

namespace ui {

    widget::widget(const tr::rect& rect, const css::property& p) 
        : m_rect(rect)
    {
        (void) p;
        // p.compute_properties(m_properties, rect.top<float>(), rect.left<float>(), rect.width<float>(), rect.height<float>());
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
    
}
