#include <complex>

#include <spdlog/spdlog.h>

#include "user_interface.h"
#include "border_widget.h"

namespace UI {

    // SkPoint rotate_point_by_point(const SkPoint& P, const SkPoint& Q, float theta) 
    // {
    //     const std::complex<float> p{ P.fX, P.fY };
    //     const std::complex<float> q{ Q.fX, Q.fY };
    //     // we need to convert angle. 0 is towards bottom of screen, 90 is left. angle goes clockwise.
    //     // std::polar goes from left is 0, ccw
    //     auto result{ (p - q) * std::polar(1.0f, theta - SK_ScalarPI) + q }; 
    //     return SkPoint(result.real(), result.imag());
    // }

    void calculate_gradient_points(float angle, const SkRect& bounds, SkPoint& start_point, SkPoint& end_point)
    {
        // Convert angle to radians and adjust for CSS coordinate system
        // CSS angles: 0° = up, 90° = right, 180° = down, 270° = left
        angle = SkDegreesToRadians(90.0f - angle);
        
        // Calculate center of the bounds
        const float centerX = bounds.centerX();
        const float centerY = bounds.centerY();
        
        // Calculate the gradient line length
        const float width = bounds.width();
        const float height = bounds.height();
        
        // The gradient line extends from the center at the given angle
        // We need to find where it intersects the box edges
        const float dx = cos(angle);
        const float dy = sin(angle);
        
        // Calculate the maximum distance the line can extend in both directions
        const float max_distance = sqrt(width * width + height * height) / 2.0f;
        
        // Calculate start and end points
        start_point = SkPoint::Make(centerX - dx * max_distance, centerY - dy * max_distance);
        end_point = SkPoint::Make(centerX + dx * max_distance, centerY + dy * max_distance);
    }

    border_widget::border_widget(const tr::rect& rect, std::any param) 
        : widget(rect)
    {
        if(param.has_value()) {
            if(param.type() == typeid(border_widget_desc)) {
                border_widget_desc desc = std::any_cast<border_widget_desc>(param);
                m_color = desc.m_color;
                m_thickness = desc.m_thickness;
                m_border_radius = desc.m_border_radius;
            } else {
                spdlog::critical("border_widget parameter expected type of border_widget_desc");
                throw std::runtime_error("");
            }
        }

        const float half_thickness = m_thickness * 0.5f;

        SkRect bounding_rect{ SkRect::MakeLTRB(
            bounds().x1<float>() + half_thickness,
            bounds().y1<float>() + half_thickness,
            bounds().x2<float>() - half_thickness,
            bounds().y2<float>() - half_thickness
        )};
        
        SkPoint stop_points[2];
        calculate_gradient_points(135.f, bounding_rect, stop_points[0], stop_points[1]);
        
        std::vector<SkScalar> positions{ 0, 0.7f };
        std::vector<SkColor> colorstops{ SkColorSetARGB(128, m_color.r, m_color.g, m_color.b), SK_ColorTRANSPARENT };
        m_fill = SkGradientShader::MakeLinear(stop_points, colorstops.data(), positions.data(), colorstops.size(), SkTileMode::kMirror);

        // Mark as changed to force initial render.
        mark_changed();
    }

    border_widget::~border_widget()
    {

    }

    void border_widget::update()
    {
        mark_changed();
    }

    void border_widget::resize(int, int)
    {
        
    }

    bool border_widget::render(SkCanvas* canvas) const
    {
        if(is_changed()) {
            spdlog::debug("Render border widget");
            const float half_thickness = m_thickness * 0.5f;
            
            SkRect area{
                bounds().x1<float>() + half_thickness, 
                bounds().y1<float>() + half_thickness, 
                bounds().x2<float>() - half_thickness, 
                bounds().y2<float>() - half_thickness, 
            };

            SkPath path_fill;
            path_fill.addRect(area);

            SkPaint pb2;
            pb2.setStyle(SkPaint::kFill_Style);
            pb2.setARGB(179, 0, 0, 0);
            canvas->drawPath(path_fill, pb2);

            SkPaint pb;
            pb.setAntiAlias(true);
            pb.setStyle(SkPaint::kFill_Style);
            pb.setShader(m_fill);
            canvas->drawPath(path_fill, pb);

            SkPaint ps;
            ps.setAntiAlias(true);
            ps.setStyle(SkPaint::kStroke_Style);
            ps.setColor(SkColorSetARGB(m_color.a, m_color.r, m_color.g, m_color.b));
            ps.setStrokeWidth(m_thickness);
            
            SkPath path_stroke;
            path_stroke.addRoundRect(area, m_border_radius, m_border_radius);
            canvas->drawPath(path_stroke, ps);

            mark_changed(false);

            return true;
        }
        return false;
    }

    bool border_widget::handle_event(SDL_Event& evt, bool mouse_in_bounds)
    {
        (void) evt;
        (void) mouse_in_bounds;
        // handle resize event?
        return false;
    }

}
