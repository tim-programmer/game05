#pragma once

#include <any>
#include <memory>

#include <SDL3/SDL.h>

#include "skia_instance.h"
#include "css/css_property.h"
#include "geometry.h"

class SkShader;

namespace ui {

    class widget;
    typedef std::shared_ptr<widget> widget_ptr;
    
    class widget
    {
    public:
        explicit widget(css::element_configuration&& p);
        virtual ~widget();
        virtual void onUpdate(double delta) = 0;
        virtual bool onRender(SkCanvas* canvas) const;
        virtual bool onEvent(const SDL_Event& evt, bool mouse_in_bounds) = 0;
        virtual void message(std::any) {}
        virtual void clear() {}

        virtual void onResize(int width, int height);
        /// @brief Content bounds, taking into account margin/padding/border.
        const SkRect& bounds() const { return m_bounds; } 
        bool is_changed() const noexcept { return m_changed; }
        auto operator<=>(const widget& other) const { return m_properties.m_zindex <=> other.m_properties.m_zindex; };
        auto operator<=>(widget_ptr other) const { return widget::operator<=>(*other); }
        const css::element_configuration& properties() const { return m_properties; }
    protected:
        void mark_changed(bool changed = true) const { m_changed = changed; }
        void calculateBounds();
        void drawBorder(SkCanvas* canvas, const SkRect& area) const;
    private:
        // Bounding rectangle of the widget
        css::element_configuration m_properties;
        /// @brief Cached bounds of content region, to avoid recalculating it every frame.
        SkRect m_bounds;
        // Mark as true to force initial render.
        mutable bool m_changed{ true };
        sk_sp<SkShader> m_border_fill;
        sk_sp<SkShader> m_bkgnd_fill;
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
