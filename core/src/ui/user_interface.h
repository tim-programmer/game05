#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "geometry.h"

#include "skia_instance.h"
#include "widget.h"

#include "css/css.h"

namespace ui {

    struct border_widget_desc
    {
        glm::u8vec4 m_color;
        float m_thickness;
        float m_border_radius;
    };

    class user_interface
    {
    public:
        user_interface(std::string_view config, int width, int height);
        ~user_interface();

        bool onEvent(const SDL_Event& evt);
        void onUpdate(double delta);
        bool onRender(SkCanvas* canvas);
        void onDestroy();
        void onResize(int width, int height);

        void setStylesheet(std::optional<css::stylesheet> ss) { m_stylesheet = ss; }

        // Factory function to create widgets.
        widget_ptr createWidget(std::string_view name, const tr::rect& rect, std::string_view type, std::string_view value);
        widget_ptr createWidget(std::string_view name, css::element_configuration&& properties);

        /// @brief Manually add a widget to the user interface.
        /// @param w Shared pointer to the widget to add.
        /// Widgets are sorted by z-index after being added.
        /// Widgets not added this way will not be managed by the UI.
        constexpr void addWidget(widget_ptr w) { 
            // Add the widget to the list ...
            m_widgets.emplace_back(w); 
            // ... then sort the list based on z-order.
        std::stable_sort(m_widgets.begin(), m_widgets.end(), std::less<widget_ptr>{ } );
        }
    private:
        std::vector<widget_ptr> m_widgets;
        int m_width{ 0 };
        int m_height{ 0 };

        std::optional<css::stylesheet> m_stylesheet;
    };

}