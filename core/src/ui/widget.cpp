// #pragma clang diagnostic push
// #pragma clang diagnostic ignored "-Wnested-anon-types"
// #pragma clang diagnostic ignored "-Wgnu-zero-variadic-macro-arguments" 
// # include "include/core/SkData.h"
// # include "include/core/SkImage.h"
// # include "include/core/SkStream.h"
// # include "include/core/SkSurface.h"
// # include "include/core/SkPaint.h"
// # include "include/core/SkPath.h"
// # include "include/pathops/SkPathOps.h"
// # include "include/core/SkCanvas.h"
// # include "include/effects/SkGradientShader.h"
// #pragma clang diagnostic pop

#include "widget.h"
#include "core_util.h"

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

    void DrawCorner(SkCanvas* canvas, 
        int corner, 
        const SkRect& rect, 
        float width_tb, 
        float width_lr, 
        float radius_h, 
        float radius_v,
        const SkColor colors[2]
    )
    {
        SkPaint paint;
        paint.setAntiAlias(true);
        paint.setStyle(SkPaint::kFill_Style);
        paint.setColor(SK_ColorGRAY);

        // Center of the ellipse for the corner.
        SkPoint center;
        // Co-ordinates of the ellipse bounding box.
        SkRect bounds;
        // Exact corner point.
        SkPoint corner_center;
        switch(corner) {
            case 0: // top-left
                center = SkPoint::Make(
                    rect.fLeft + radius_h,
                    rect.fTop + radius_v
                );
                bounds = SkRect::MakeLTRB(
                    rect.fLeft - width_lr / 2,
                    rect.fTop - width_tb / 2,
                    rect.fLeft + width_lr / 2,
                    rect.fTop + width_tb / 2
                );
                corner_center = SkPoint::Make(rect.fLeft, rect.fTop);
                break;
            case 1: // top-right
                center = SkPoint::Make(
                    rect.fRight - radius_h,
                    rect.fTop + radius_v
                );
                bounds = SkRect::MakeLTRB(
                    rect.fRight + width_lr / 2,
                    rect.fTop - width_tb / 2,
                    rect.fRight - width_lr / 2,
                    rect.fTop + width_tb / 2
                );
                corner_center = SkPoint::Make(rect.fRight, rect.fTop);
                break;
            case 2: // bottom-right
                center = SkPoint::Make(
                    rect.fRight - radius_h,
                    rect.fBottom - radius_v
                );
                bounds = SkRect::MakeLTRB(
                    rect.fRight + width_lr / 2,
                    rect.fBottom + width_tb / 2,
                    rect.fRight - width_lr / 2,
                    rect.fBottom - width_tb / 2
                );
                corner_center = SkPoint::Make(rect.fRight, rect.fBottom);
                break;
            case 3: // bottom-left
                center = SkPoint::Make(
                    rect.fLeft + radius_h,
                    rect.fBottom - radius_v
                );
                bounds = SkRect::MakeLTRB(
                    rect.fLeft - width_lr / 2,
                    rect.fBottom + width_tb / 2,
                    rect.fLeft + width_lr / 2,
                    rect.fBottom - width_tb / 2
                );
                corner_center = SkPoint::Make(rect.fLeft, rect.fBottom);
                break;
            default:
                // Invalid corner index
                spdlog::debug("Invalid corner index: {}", corner);
                return;
        }

        SkPath path;
        path.moveTo(bounds.fLeft, center.fY)
            .conicTo(bounds.fLeft, bounds.fTop, center.fX, bounds.fTop, 0.5f)
            .lineTo(center.fX, bounds.fBottom)
            // A line here on the inner radius looks better than a curve.
            .lineTo(bounds.fRight, center.fY)
            .lineTo(bounds.fLeft, center.fY)
            .close()
        ;

        {
            SkPoint gradPoints[2] = {
                { bounds.fRight, center.fY },
                { center.fX, bounds.fBottom }
            };
            SkScalar positions[2] = { 0, 1 };
            paint.setShader(SkGradientShader::MakeLinear(gradPoints, colors, positions, 2, SkTileMode::kClamp));
        }

        canvas->drawPath(path, paint);
    }

    bool widths_equal(const std::array<float, 4>& widths)
    {
        return core::are_equal(widths[0], widths[1]) 
            && core::are_equal(widths[1], widths[2]) 
            && core::are_equal(widths[2], widths[3]);
    }

    bool widths_zero(const std::array<float, 4>& widths)
    {
        return core::are_equal(widths[0], 0.0f)
            && core::are_equal(widths[1], 0.0f)
            && core::are_equal(widths[2], 0.0f)
            && core::are_equal(widths[3], 0.0f);
    }

    bool colors_equal(const std::array<uint32_t, 4>& colors)
    {
        return (colors[0] == colors[1]) && (colors[1] == colors[2]) && (colors[2] == colors[3]);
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

    void widget::drawBorder(SkCanvas* canvas, const SkRect& rect) const
    {
        // Check if we can simplify the drawing by using uniform border widths, radii and colors.
        if(widths_equal(m_properties.m_border)) {

            if(colors_equal(m_properties.m_border_color) 
                && widths_equal(m_properties.m_border_radius_h) 
                && widths_equal(m_properties.m_border_radius_v) ) {

                if(!widths_zero(m_properties.m_border_radius_h) && !widths_zero(m_properties.m_border_radius_v)) {
                    // spdlog::debug("Simple rounded rect");
                    SkPaint paint;
                    paint.setAntiAlias(true);
                    paint.setStyle(SkPaint::kStroke_Style);
                    paint.setColor(m_properties.m_border_color[0]);
                    paint.setStrokeWidth(m_properties.m_border[0]);
                    canvas->drawRoundRect(rect, m_properties.m_border_radius_h[0], m_properties.m_border_radius_v[0], paint);
                    return;
                } else {
                    // spdlog::debug("Simple rectangle");
                    SkPaint paint;
                    paint.setAntiAlias(true);
                    paint.setStyle(SkPaint::kStroke_Style);
                    paint.setColor(m_properties.m_border_color[0]);
                    paint.setStrokeWidth(m_properties.m_border[0]);
                    canvas->drawRect(rect, paint);
                    return;
                }
            }
        }

        // Create paints for each side
        SkPaint topPaint;
        topPaint.setColor(m_properties.m_border_color[0]);
        topPaint.setStrokeWidth(m_properties.m_border[0]);
        topPaint.setStyle(SkPaint::kStroke_Style);
        topPaint.setStrokeCap(SkPaint::kButt_Cap);

        SkPaint rightPaint;
        rightPaint.setColor(m_properties.m_border_color[1]);
        rightPaint.setStrokeWidth(m_properties.m_border[1]);
        rightPaint.setStyle(SkPaint::kStroke_Style);
        rightPaint.setStrokeCap(SkPaint::kButt_Cap);

        SkPaint bottomPaint;
        bottomPaint.setColor(m_properties.m_border_color[2]);
        bottomPaint.setStrokeWidth(m_properties.m_border[2]);
        bottomPaint.setStyle(SkPaint::kStroke_Style);
        bottomPaint.setStrokeCap(SkPaint::kButt_Cap);

        SkPaint leftPaint;
        leftPaint.setColor(m_properties.m_border_color[3]);
        leftPaint.setStrokeWidth(m_properties.m_border[3]);
        leftPaint.setStyle(SkPaint::kStroke_Style);
        leftPaint.setStrokeCap(SkPaint::kButt_Cap);

        // Corner paint

        std::array<SkPaint, 4> corner_paints;
        for(size_t n = 0; n != 4; ++n) {
            auto& pnt = corner_paints[n];
            pnt.setColor(SK_ColorGRAY);
            pnt.setAntiAlias(true);
            pnt.setStyle(SkPaint::kFill_Style);
            pnt.setStrokeWidth(m_properties.m_border[n]);
        }

        // Draw top side
        canvas->drawLine(rect.fLeft + m_properties.m_border_radius_h[0], rect.fTop, rect.fRight - m_properties.m_border_radius_h[1], rect.fTop, topPaint);
        // Draw right side
        canvas->drawLine(rect.fRight, rect.fTop + m_properties.m_border_radius_v[1], rect.fRight, rect.fBottom - m_properties.m_border_radius_v[2], rightPaint);
        // Draw bottom side
        canvas->drawLine(rect.fLeft + m_properties.m_border_radius_h[3], rect.fBottom, rect.fRight - m_properties.m_border_radius_h[2], rect.fBottom, bottomPaint);
        // Draw left side
        canvas->drawLine(rect.fLeft, rect.fTop + m_properties.m_border_radius_v[0], rect.fLeft, rect.fBottom - m_properties.m_border_radius_v[3], leftPaint);

        if(!widths_zero(m_properties.m_border_radius_h) && !widths_zero(m_properties.m_border_radius_v)) {
            // spdlog::debug("Super complex rounded rect");
            // Draw corners
            const size_t corner_table_lr[4] = { 3, 1, 1, 3 };
            const size_t corner_table_tb[4] = { 0, 0, 2, 2 };
            for(size_t n = 0; n != 4; ++n) {
                SkColor corner_colors[2]{ 
                    m_properties.m_border_color[corner_table_lr[n]], 
                    m_properties.m_border_color[corner_table_tb[n]]
                };
                DrawCorner(canvas, 
                    n, 
                    rect, 
                    m_properties.m_border[corner_table_tb[n]], 
                    m_properties.m_border[corner_table_lr[n]], 
                    m_properties.m_border_radius_h[n], 
                    m_properties.m_border_radius_v[n],
                    corner_colors
                );
            }
        } else {
            // spdlog::debug("4 line rectangle");
        }
    }

    bool widget::onRender(SkCanvas* canvas) const
    {
        const float top    = m_properties.m_y + m_properties.m_margin[0] + m_properties.m_border[0] / 2.0f;
        const float right  = m_properties.m_x + m_properties.m_width - (m_properties.m_margin[1] + m_properties.m_border[1] / 2.0f);
        const float bottom = m_properties.m_y + m_properties.m_height - (m_properties.m_margin[2] + m_properties.m_border[2] / 2.0f);
        const float left   = m_properties.m_x + m_properties.m_margin[3] + m_properties.m_border[3] / 2.0f;
        SkRect area{ SkRect::MakeLTRB(left, top, right, bottom) };

        if(m_properties.m_draw_bkgnd) {
            SkPath path;
            SkPaint paint;
            // Draw background
            paint.setAntiAlias(true);
            
            paint.setColor(m_properties.m_background_color);
            paint.setStyle(SkPaint::kFill_Style);
            path.addRect(area);
            canvas->drawPath(path, paint);
        }

        if(m_properties.m_draw_border && !widths_zero(m_properties.m_border)) {
            drawBorder(canvas, area);
        }

        m_changed = false;
        return true;
    }
    
}
