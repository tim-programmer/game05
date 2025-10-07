#include <complex>

#include <spdlog/spdlog.h>

#include "user_interface.h"
#include "border_widget.h"

namespace ui {

    // SkPoint rotate_point_by_point(const SkPoint& P, const SkPoint& Q, float theta) 
    // {
    //     const std::complex<float> p{ P.fX, P.fY };
    //     const std::complex<float> q{ Q.fX, Q.fY };
    //     // we need to convert angle. 0 is towards bottom of screen, 90 is left. angle goes clockwise.
    //     // std::polar goes from left is 0, ccw
    //     auto result{ (p - q) * std::polar(1.0f, theta - SK_ScalarPI) + q }; 
    //     return SkPoint(result.real(), result.imag());
    // }

    border_widget::border_widget(css::element_configuration&& up) 
        : widget(std::move(up))
    {
    }

    border_widget::~border_widget()
    {

    }

    void border_widget::onUpdate(double)
    {
    }

    void border_widget::onResize(int, int)
    {
        
    }

    bool border_widget::onRender(SkCanvas* canvas) const
    {
        const bool changed = widget::onRender(canvas);
        spdlog::debug("onRender border widget");
        return changed;
    }

    bool border_widget::onEvent(const SDL_Event& evt, bool mouse_in_bounds)
    {
        (void) evt;
        (void) mouse_in_bounds;
        // handle resize event?
        return false;
    }

}
