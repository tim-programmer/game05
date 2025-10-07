#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#pragma clang diagnostic ignored "-Wgnu-zero-variadic-macro-arguments" 
#  include "include/core/SkData.h"
#  include "include/core/SkImage.h"
#  include "include/core/SkStream.h"
#  include "include/core/SkSurface.h"
#  include "include/core/SkPaint.h"
#  include "include/core/SkPath.h"
#  include "include/core/SkCanvas.h"
#pragma clang diagnostic pop

#include "widget.h"

namespace ui {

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

    widget::widget(css::element_configuration&& p) 
        : m_properties(std::move(p))
    {
        calculateBounds();
        // SkPoint stop_points[2];
        // calculate_gradient_points(135.f, bounding_rect, stop_points[0], stop_points[1]);
        
        // std::vector<SkScalar> positions{ 0, 0.7f };
        // std::vector<SkColor> colorstops{ SkColorSetARGB(128, m_color.r, m_color.g, m_color.b), SK_ColorTRANSPARENT };
        // m_fill = SkGradientShader::MakeLinear(stop_points, colorstops.data(), positions.data(), colorstops.size(), SkTileMode::kMirror);
    }

    widget::~widget() 
    {
    }

    void widget::calculateBounds()
    {
        const float t = m_properties.m_y + m_properties.m_margin[0] + m_properties.m_border[0] + m_properties.m_padding[0];
        const float r = m_properties.m_x + m_properties.m_width - m_properties.m_margin[1] - m_properties.m_border[1] - m_properties.m_padding[1];
        const float b = m_properties.m_y + m_properties.m_height - m_properties.m_margin[2] - m_properties.m_border[2] - m_properties.m_padding[2];
        const float l = m_properties.m_x + m_properties.m_margin[3] + m_properties.m_border[3] + m_properties.m_padding[3];
        m_bounds = SkRect::MakeLTRB(l, t, r, b);
    }

    bool widget::onEvent(const SDL_Event& evt, bool mouse_in_bounds) 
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

    void widget::onResize(int, int)
    {
        // XXX
    }

    bool widget::onRender(SkCanvas* canvas) const
    {
        if(m_changed) {
            const float top    = m_properties.m_y + m_properties.m_margin[0] + m_properties.m_border[0] / 2.0f;
            const float right  = m_properties.m_x + m_properties.m_width - (m_properties.m_margin[1] + m_properties.m_border[1] / 2.0f);
            const float bottom = m_properties.m_y + m_properties.m_height - (m_properties.m_margin[2] + m_properties.m_border[2] / 2.0f);
            const float left   = m_properties.m_x + m_properties.m_margin[3] + m_properties.m_border[3] / 2.0f;
            SkRect area{ SkRect::MakeLTRB(left, top, right, bottom) };

            SkPath path;
            SkPaint paint;
            paint.setAntiAlias(true);

            if(m_properties.m_draw_bkgnd) {
                // Draw background
                paint.setAntiAlias(true);
                paint.setColor(m_properties.m_background_color);
                paint.setStyle(SkPaint::kFill_Style);
                path.addRect(area);
                canvas->drawPath(path, paint);
            }

            path.reset();
            paint.reset();

            if(m_properties.m_draw_border) {
                paint.setColor(m_properties.m_border_color[0]);
                paint.setStyle(SkPaint::kStroke_Style);
                paint.setStrokeWidth(m_properties.m_border[0]);
                path.addRoundRect(area,
                    m_properties.m_border_radius_h[0], 
                    m_properties.m_border_radius_h[1]
                );
                canvas->drawPath(path, paint);
            }

            m_changed = false;
            return true;
        }
        return false;
    }
    
}

            // XXX Need to optimise the co-ordinates, then we can do the following in a loop.

            // SkPath path_fill;
            // path_fill.moveTo(SkPoint(bounds().x1<float>(), bounds().y1<float>()));
            // SkPaint paint;
            // paint.setAntiAlias(true);

            // paint.setColor(properties().m_border_color[0]);
            // paint.setStyle(SkPaint::kStroke_Style);
            // paint.setStrokeWidth(properties().m_border_line_width[0]);
            // path_fill.lineTo(SkPoint(bounds().x2<float>(), bounds().y1<float>()));
            // canvas->drawPath(path_fill, paint);
            
            // paint.setColor(properties().m_border_color[1]);
            // paint.setStyle(SkPaint::kStroke_Style);
            // paint.setStrokeWidth(properties().m_border_line_width[1]);
            // path_fill.lineTo(SkPoint(bounds().x2<float>(), bounds().y2<float>()));
            // canvas->drawPath(path_fill, paint);

            // paint.setColor(properties().m_border_color[2]);
            // paint.setStyle(SkPaint::kStroke_Style);
            // paint.setStrokeWidth(properties().m_border_line_width[2]);
            // path_fill.lineTo(SkPoint(bounds().x1<float>(), bounds().y2<float>()));
            // canvas->drawPath(path_fill, paint);

            // paint.setColor(properties().m_border_color[3]);
            // paint.setStyle(SkPaint::kStroke_Style);
            // paint.setStrokeWidth(properties().m_border_line_width[3]);
            // path_fill.lineTo(SkPoint(bounds().x1<float>(), bounds().y1<float>()));
            // canvas->drawPath(path_fill, paint);
