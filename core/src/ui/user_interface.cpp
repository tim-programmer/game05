#include <algorithm>

#include <spdlog/spdlog.h>

#include "resource.h"

#include "user_interface.h"
#include "border_widget.h"
#include "text_widget.h"

namespace ui {

    user_interface::user_interface(std::string_view config, int width, int height)
        : m_width(width)
        , m_height(height)
    {
        nlohmann::json ui_config = tr::resource::load_json(config);
        (void) ui_config;
    }

    user_interface::~user_interface()
    {
    }

    bool user_interface::onEvent(const SDL_Event& evt)
    {
        bool handled = false;
        // XXX
        for(auto& w : m_widgets) {
            // Test if mouse position is in bounds and pass that state to the widget.
            float x = 0;
            float y = 0;
            (void) SDL_GetMouseState(&x, &y);
            const bool in_bounds = x >= w->bounds().left() && x <= w->bounds().right() && y >= w->bounds().top() && y <= w->bounds().bottom();
            handled |= w->onEvent(evt, in_bounds);
        }
        return handled;
    }

    void user_interface::onUpdate(double delta)
    {
        for(auto& w : m_widgets) {
            w->onUpdate(delta);
        }
    }

    bool user_interface::onRender(SkCanvas* canvas)
    {
        bool needs_canvas_update{ false };

        // check for widgets that might have changed.
        for(auto w : m_widgets) {
            if(w->is_changed()) {
                needs_canvas_update = true;
            }
        }

         if(needs_canvas_update) {
            for(auto w : m_widgets) {
                w->onRender(canvas);
            }
            return true;
        }
        
        return false;
    }

    void user_interface::onResize(int width, int height)
    {
        m_width = width;
        m_height = height;
        
        for(auto w : m_widgets) {
            w->onResize(width, height);
        }
    }

    void user_interface::onDestroy()
    {
    }

    widget_ptr user_interface::createWidget(std::string_view name, css::element_configuration&& properties)
    {
        widget_ptr widgetp{ nullptr };
        if(name == "border") {
            widgetp = std::shared_ptr<widget>(new border_widget{ std::move(properties) });
        } else if(name == "text") {
            widgetp = std::shared_ptr<widget>(new text_widget{ std::move(properties) });
        }

        if(!widgetp) {
            spdlog::critical("Unknown widget requested: {}", name);
            throw std::runtime_error("");
        }

        // Add the widget to the list ...
        m_widgets.emplace_back(widgetp);
        // ... then sort the list based on z-order.
        std::stable_sort(m_widgets.begin(), m_widgets.end(), std::less<widget_ptr>{ } );

        return widgetp;
    }

    // Factory function to create widgets.
    widget_ptr user_interface::createWidget(std::string_view name, const tr::rect& rect, std::string_view type, std::string_view value)
    {
        css::property_context ctx;
        css::element_configuration properties;

        if(m_stylesheet.has_value()) {
            css::selector_type stype{ css::selector_type::sNone };
            if(type == "class") {
                stype = css::selector_type::sClass;
            } else if(type == "id") {
                stype = css::selector_type::sId;
            } else if(type == "tag") {
                stype = css::selector_type::sTag;
            } else {
                log_throw("Unknown selector type '{}'", type);
            }

            auto rulep = m_stylesheet.value().match_by(stype, value);
            if(rulep) {
                rulep->getProperties().usedValue(ctx, properties);
            }
        }
        properties.m_x = rect.x1<float>();
        properties.m_y = rect.y1<float>();
        properties.m_width = rect.width<float>();
        properties.m_height = rect.height<float>();
        return createWidget(name, std::move(properties));
    }
}
