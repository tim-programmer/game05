#include <spdlog/spdlog.h>

#include "user_interface.h"
#include "border_widget.h"

namespace UI {

    border_widget::border_widget(const tr::rect& rect, std::any param) 
        : widget(rect)
    {
        if(param.has_value()) {
            if(param.type() == typeid(border_widget_desc)) {
                border_widget_desc desc = std::any_cast<border_widget_desc>(param);
                m_color = desc.m_color;
                m_thickness = desc.m_thickness;
            } else {
                spdlog::critical("border_widget parameter expected type of border_widget_desc");
                std::exit(1);
            }
        }

        const float half_thickness = m_thickness * 0.5f;
        SkPoint start_end[2]{ { bounds().x1<float>() + half_thickness, bounds().y1<float>() + half_thickness },  { bounds().x2<float>() - half_thickness, bounds().y2<float>() - half_thickness } };
        std::vector<SkColor> colorstops{ SK_ColorWHITE, SK_ColorBLUE, SK_ColorRED };
        m_fill = SkGradientShader::MakeLinear(start_end, colorstops.data(), nullptr, colorstops.size(), SkTileMode::kClamp);

        // Mark as changed to force initial render.
        mark_changed();
    }

    border_widget::~border_widget()
    {

    }

    void border_widget::update()
    {
        // mark_changed();
    }

    bool border_widget::render(SkCanvas* canvas) const
    {
        //if(is_changed()) {
            const float half_thickness = m_thickness * 0.5f;
            
            SkPaint paint;
            paint.setAntiAlias(true);
            
            SkPath path;
            path.addRect(SkRect{
                bounds().x1<float>() + half_thickness, 
                bounds().y1<float>() + half_thickness, 
                bounds().x2<float>() - half_thickness, 
                bounds().y2<float>() - half_thickness, 
            });
            
            paint.setStyle(SkPaint::kStrokeAndFill_Style);
            paint.setColor(SkColor(m_color.a << 24) + (m_color.r << 16) + (m_color.g << 8) + (m_color.b << 0));
            paint.setStrokeWidth(m_thickness);

            paint.setShader(m_fill);

            canvas->drawPath(path, paint);

            mark_changed(false);

            return true;
        //}
        //return false;
    }

    bool border_widget::handle_event(SDL_Event& evt, bool mouse_in_bounds)
    {
        (void) evt;
        (void) mouse_in_bounds;
        // handle resize event?
        return false;
    }

}
