#pragma once

#include <any>
#include <memory>

#include <SDL3/SDL.h>

#include "include/gpu/gl/GrGLInterface.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/core/SkTextBlob.h"
#include "include/core/SkTypeface.h"
#include "include/core/SkFontMgr.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#  include "include/core/SkPaint.h"
#  include "include/core/SkPath.h"
#  include "include/core/SkCanvas.h"
#  include "include/effects/SkGradientShader.h"
#pragma clang diagnostic pop

#include "css/css_property.h"
#include "geometry.h"
#include "box.h"

namespace ui {

    class widget;
    typedef std::shared_ptr<widget> widget_ptr;
    
    class widget : public box
    {
    public:
        widget(const tr::rect& rect, const css::property& p);
        virtual ~widget();
        virtual void update() = 0;
        virtual bool render(SkCanvas* canvas) const = 0;
        virtual bool handle_event(SDL_Event& evt, bool mouse_in_bounds) = 0;
        virtual void message(std::any) {}
        virtual void clear() {}

        virtual void resize(int width, int height);
        virtual const tr::rect& bounds() const { return m_rect; }
        bool is_changed() const noexcept { return m_changed; }
        int zorder() const noexcept { return m_zorder; }
        void set_zorder(int zorder) { m_zorder = zorder; m_changed = true; }
        auto operator<=>(const widget& other) const { return m_zorder <=> other.m_zorder; };
        auto operator<=>(widget_ptr other) const { return widget::operator<=>(*other); }
        // const css::computed_properties& properties() const { return m_properties; }
    protected:
        void mark_changed(bool changed = true) const { m_changed = changed; }
    private:
        // Bounding rectangle of the widget
        tr::rect m_rect;
        // css::computed_properties m_properties;
        int m_zorder{ 0 };
        mutable bool m_changed{ false };
    };

    static inline bool operator<(const widget& lhs, const widget& rhs)
    {
        return lhs.operator<=>(rhs) < 0;
    }

    static inline bool operator<(widget_ptr lhs, widget_ptr rhs)
    {
        return lhs->operator<=>(rhs) < 0;
    }

}
